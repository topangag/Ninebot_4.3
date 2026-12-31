/* V138 Host Unit & 4-Way Ablation Test Suite
 * Covers:
 *   1. MR_LARGEST exact boundary (232,447 / 232,448 / 232,449 B), 512 KiB reserve,
 *      204 KiB cap, post-check rollback, and release.
 *   2. Riding + background RTP periodic reclaim (500ms / 100ms / next-frame),
 *      projection display pause & immediate resume, no-progress backoff (no spin),
 *      and 1ms soft budget enforcement.
 *   3. 261,120 B contiguous block replay alternating small images & 261,184 B full-frame.
 *   4. 100-cycle menu transition stress test (P95/max/first_vis_ms, zero leak).
 *   5. 4-way ablation via -DV138_LOAN_227K={0,1} -DV138_RIDE_RECLAIM={0,1}.
 */
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>

#define MR_TEST 1
#define MR_SKIN  0x40462d60u
#define MR_ANIM  0x40429a20u
#define MR_TFTPL 0x40480920u
#define MR_UIBSS 0x403b0000u
#define MR_RELOC 0x40660000u

static uint32_t skin[24576/4], anim[47072/4], tftpl[71616/4], uibss[81920/4], reloc[130816/4];
static volatile uint32_t *mr_test_words(uint32_t a) {
    if (a >= MR_RELOC && a < MR_RELOC + 130816u) return reloc + ((a - MR_RELOC) / 4u);
    if (a >= MR_TFTPL && a < MR_TFTPL + 71616u)  return tftpl + ((a - MR_TFTPL) / 4u);
    if (a >= MR_SKIN  && a < MR_SKIN  + 24576u)  return skin  + ((a - MR_SKIN ) / 4u);
    if (a >= MR_ANIM  && a < MR_ANIM  + 47072u)  return anim  + ((a - MR_ANIM ) / 4u);
    if (a >= MR_UIBSS && a < MR_UIBSS + 81920u)  return uibss + ((a - MR_UIBSS) / 4u);
    assert(0 && "unexpected bank address");
    return NULL;
}
#define MR_WORDS(a) mr_test_words(a)

static uint8_t mrp_mode = 1, g_ota_visible = 0, g_offchg_active = 0, g_was_proj = 0;
static uint32_t sim_sys_free = 800000u, sim_sys_max = 261120u;
static uint32_t sim_cma_free = 120000u, sim_cma_max = 100000u;
static uint32_t sim_clock_ms = 0u, sim_evict_cost_ms = 0u;
static uint32_t sim_cma_gain = 0u, sim_sys_gain = 0u;
static int sim_post_drop_max = 0, sim_pinned = 0;
static uint32_t sim_loan_ptrs[32], sim_loan_sz[32], sim_loan_n = 0;

static int pp_info(int kind, uint32_t *q) {
    q[0] = kind ? 1572864u : 1784532u;
    q[1] = 0u;
    if (kind == 0) {
        q[2] = sim_sys_free;
        q[3] = sim_sys_max;
    } else {
        q[2] = sim_cma_free;
        q[3] = sim_cma_max;
    }
    return 1;
}

static uint32_t mock_malloc(uint32_t n) {
    if (sim_loan_n >= 32u || sim_sys_free < n) return 0u;
    uint32_t ptr = 0x40500004u + sim_loan_n * 0x1000u;
    sim_loan_ptrs[sim_loan_n] = ptr;
    sim_loan_sz[sim_loan_n] = n;
    sim_loan_n++;
    sim_sys_free -= n;
    if (sim_post_drop_max) sim_sys_max = 200000u;
    else if (sim_sys_max >= n) sim_sys_max -= n;
    return ptr;
}
static void mock_free(uint32_t ptr) {
    for (uint32_t i = 0; i < sim_loan_n; i++) {
        if (sim_loan_ptrs[i] == ptr) {
            uint32_t n = sim_loan_sz[i];
            sim_sys_free += n;
            sim_sys_max += n;
            sim_loan_ptrs[i] = sim_loan_ptrs[sim_loan_n - 1];
            sim_loan_sz[i] = sim_loan_sz[sim_loan_n - 1];
            sim_loan_n--;
            return;
        }
    }
    assert(0 && "double or invalid free");
}

#define PP_MALLOC(n) mock_malloc(n)
#define PP_FREE(a)   mock_free(a)
#define MR_STOCK(n)  0x40700000u
#define MR_STOCK_FREE(a) ((void)(a))

#include "decoder_pool.h"
#define MR_GOV 1
#define ASUKA_CGOV_HOST_TEST 1
#define ASUKA_CGOV_NOW_MS(fallback_ms) (sim_clock_ms ? sim_clock_ms : (fallback_ms))
static int asuka_lv_mutex_lock(void *m) { (void)m; return 0; }
static int asuka_lv_mutex_unlock(void *m) { (void)m; return 0; }
#include "cma_cache_gov.h"

static AsukaLvCacheHead cache;
static uint32_t cached_loans[16], cached_n = 0;
static AsukaLvCacheHead *asuka_cgov_cache_ptr(void) { return &cache; }
static uint8_t asuka_lv_cache_evict_one(void *c, void *ud) {
    (void)c; (void)ud;
    if (sim_pinned) return 0;
    if (sim_evict_cost_ms) sim_clock_ms += sim_evict_cost_ms;
    if (cached_n > 0) {
        uint32_t p = cached_loans[--cached_n];
        mr_release(&p);
        if (cache.size >= 8192u) cache.size -= 8192u;
        else cache.size = 0u;
        sim_sys_max += sim_sys_gain;
        sim_cma_free += sim_cma_gain;
        sim_cma_max += sim_cma_gain;
        return 1;
    }
    if (cache.size <= 65536u) return 0;
    cache.size -= 32768u;
    sim_cma_free += sim_cma_gain;
    sim_cma_max += sim_cma_gain;
    return 1;
}

static uint32_t get(uint32_t n) { return (uint32_t)mr_alloc(n); }

int main(void) {
    /* Force banks quarantined so we directly test heap_sys loan boundaries */
    memset(skin, 1, sizeof(skin)); memset(anim, 1, sizeof(anim));
    memset(tftpl, 1, sizeof(tftpl)); memset(uibss, 1, sizeof(uibss));
    mrp_mode = 1; mr_enable();
    /* Also quarantine reloc for pure heap_sys boundary test */
    g_ext_inited = 0;

    /* 1. Exact MR_LARGEST boundary: 232,447 / 232,448 / 232,449 B */
    sim_sys_free = 800000u;
    sim_sys_max = 232447u;
    uint32_t p = get(4096u);
    assert(p == 0x40700000u && md[FRAG] == 1u); /* < 227 KiB always rejected */

    sim_sys_max = 232448u;
    sim_post_drop_max = 0;
    /* Keep sim_sys_max >= 232448 after 4128B alloc: set 232448+4128 for post-check pass,
     * and exact 232448 to verify pre-check passes and post-check rolls back cleanly! */
    p = get(4096u);
#if V138_LOAN_227K
    assert(p == 0x40700000u && md[POST] == 1u && sim_loan_n == 0u); /* pre passed, post rolled back */
    sim_sys_max = 232448u + 4128u;
    p = get(4096u);
    assert(p != 0x40700000u && mr_borrow == 4096u);
    mr_release(&p);
    assert(mr_borrow == 0u && sim_loan_n == 0u);
    sim_sys_max = 232449u + 4128u;
    p = get(4096u);
    assert(p != 0x40700000u && mr_borrow == 4096u);
    mr_release(&p);
#else
    assert(p == 0x40700000u && md[FRAG] == 2u); /* V137 256 KiB rejects 232,448 */
#endif

    /* 512 KiB reserve boundary & 204 KiB cap */
    sim_sys_free = 524288u + 4096u + 127u;
    sim_sys_max = 300000u;
    p = get(4096u);
    assert(p == 0x40700000u && md[LOW] >= 1u);

    sim_sys_free = 900000u; sim_sys_max = 400000u;
    p = get(MR_LOAN_CAP + 32u);
    assert(p == 0x40700000u && md[SKIP] >= 1u);

    /* 2. 261,120 B contiguous block replay (V132 real-car scenario) */
    sim_sys_free = 700000u; sim_sys_max = 261120u;
    uint32_t small_hits = 0u;
    for (int i = 0; i < 4; i++) {
        uint32_t s = get(4096u);
        if (s != 0x40700000u) {
            small_hits++;
            cached_loans[cached_n++] = s;
            cache.size += 8192u;
        }
    }
#if V138_LOAN_227K
    assert(small_hits == 4u && mr_borrow == 16384u && sim_sys_max < 261120u);
    /* Genuine >227 KiB full-frame request trims idle loans and restores >= 261,120 B */
    sim_sys_gain = 0u; /* mock_free already restores sim_sys_max */
    cache.size = 128u * 1024u;
    asuka_cache_prepare_fullframe(261120u, 0, &mr_borrow, MR_LARGEST);
    assert(mr_borrow == 0u && sim_sys_max >= 261120u);
#else
    assert(small_hits == 0u);
#endif

    /* 3. Riding + background RTP periodic reclaim & 1ms budget & backoff */
    memset(&g_cgov, 0, sizeof(g_cgov));
    g_ext_inited = 0x1Fu; /* enable mr_adaptive() */
    cache.size = 512u * 1024u;
    sim_cma_free = 90000u; sim_cma_max = 50000u; /* critical < 64 KiB */
    sim_cma_gain = 32768u; sim_evict_cost_ms = 0u; sim_clock_ms = 0u;
    int ride_rtp_flags = (int)(CGOV_F_MOVING | CGOV_F_SPD_VALID | CGOV_F_RTP_BG);
    asuka_cache_tick_pressure(1000u, ride_rtp_flags);
#if V138_RIDE_RECLAIM
    assert(g_cgov.evict_cnt == 4u); /* critical allows up to 4 evicts while riding + RTP bg */
    assert(g_cgov.cma_contig_now >= 160u * 1024u);
    /* Projection display active pauses reclaim; clearing resumes immediately without stopping RTP */
    sim_cma_free = 40000u; sim_cma_max = 40000u;
    uint32_t before_proj = g_cgov.evict_cnt;
    asuka_cache_tick_pressure(1500u, ride_rtp_flags | (int)CGOV_F_PROJ_DISP);
    assert(g_cgov.evict_cnt == before_proj && g_cgov.skip_reason == CGOV_SKIP_PROJ_DISP);
    /* Next frame (1516ms, only 16ms later!) after projection clears: critical resumes immediately */
    asuka_cache_tick_pressure(1516u, ride_rtp_flags);
    assert(g_cgov.evict_cnt > before_proj);
    /* No-progress backoff prevents spinning every frame even in critical state */
    sim_cma_free = 30000u; sim_cma_max = 30000u; sim_cma_gain = 0u;
    cache.size = 512u * 1024u;
    uint32_t before_np = g_cgov.evict_cnt;
    asuka_cache_tick_pressure(2100u, ride_rtp_flags);
    assert(g_cgov.evict_cnt == before_np + 1u && g_cgov.pause_ticks == 2u);
    asuka_cache_tick_pressure(2116u, ride_rtp_flags); /* 16ms later: blocked by 100ms backoff interval */
    assert(g_cgov.evict_cnt == before_np + 1u);
    /* 1ms soft budget cap */
    sim_cma_free = 30000u; sim_cma_max = 30000u; sim_cma_gain = 16384u;
    g_cgov.pause_ticks = 0u; sim_clock_ms = 3000u; sim_evict_cost_ms = 1u;
    uint32_t before_b = g_cgov.evict_cnt;
    asuka_cache_tick_pressure(3000u, ride_rtp_flags);
    assert(g_cgov.evict_cnt == before_b + 1u && g_cgov.budget_overruns >= 1u && g_cgov.skip_reason == CGOV_SKIP_BUDGET_1MS);
#else
    assert(g_cgov.evict_cnt == 0u && g_cgov.skip_reason == CGOV_SKIP_RTP_LEGACY);
#endif

    /* 4. 100-cycle menu transition stress test */
    V138MenuDiag md_st;
    memset(&md_st, 0, sizeof(md_st));
    uint32_t t = 5000u, flushes = 10u;
    for (int i = 0; i < 100; i++) {
        v138_menu_on_change(&md_st, t, (uint8_t)(i % 2 ? 4 : 8), (uint8_t)(i % 2 ? 8 : 4), flushes, 0u, 0u, 0u, 0u);
        for (int f = 0; f < 10; f++) {
            t += 16u;
            if (f == 0) flushes++;
            v138_menu_on_tick(&md_st, t, flushes, 0u, 0u, 200000u, 0u, f < 7, (uint8_t)(f & 1), (uint8_t)(f & 1));
        }
        assert(!md_st.active && md_st.pending_log && md_st.first_vis_ms == 16u && md_st.dt_p95_ms == 16u && md_st.dt_gt50 == 0u);
        md_st.pending_log = 0u;
    }
    assert(md_st.trans_seq == 100u && !mr_used && !mr_borrow && !sim_loan_n);

    printf("PASS V138 suite (LOAN_227K=%d RIDE_RECLAIM=%d): small_hits=%u evicts=%u cma_max=%u menu_seq=%u\n",
           V138_LOAN_227K, V138_RIDE_RECLAIM, small_hits, g_cgov.evict_cnt, g_cgov.cma_contig_now, md_st.trans_seq);
    return 0;
}
