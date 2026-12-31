/* V55 (OS3.9.23): Two-stage CMA self-test (8.2 KiB scout -> 510 KiB bench), zero-leak alloc/free audit,
 * official ArtInChip hal_ge_reg.h bit verification, clock-off rejection, and Stage 3 hard-off check. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define GE2D_HOST_TEST                1
#define ASUKA_GE2D_HOST_MMIO_PROVIDED 1
/* Keep ASUKA_GE2D_STAGE3_COMPILE_ENABLE at production default (0) and STAGE2_SELFTEST_ENABLE at 1! */

static uint32_t g_mmio[0x240u >> 2];
static uint32_t g_now_ms = 5000u;
static int g_clk_en = 1;
static int g_mode = 0; /* 0=ok, 1=timeout_on_scout */
static int g_hw_starts = 0;

static uint8_t g_cma_small[16384] __attribute__((aligned(64)));
static uint8_t g_cma_big[600000]  __attribute__((aligned(64)));

static inline void *phy_to_ptr(uint32_t phy32) {
    uintptr_t s = (uintptr_t)g_cma_small;
    uintptr_t b = (uintptr_t)g_cma_big;
    uintptr_t cand_s = (s & ~(uintptr_t)0xFFFFFFFFu) | (uintptr_t)phy32;
    if (cand_s >= s && cand_s < s + sizeof(g_cma_small)) return (void *)cand_s;
    uintptr_t cand_b = (b & ~(uintptr_t)0xFFFFFFFFu) | (uintptr_t)phy32;
    if (cand_b < b || cand_b >= b + sizeof(g_cma_big)) cand_b += ((uintptr_t)1u << 32);
    assert(cand_b >= b && cand_b < b + sizeof(g_cma_big));
    return (void *)cand_b;
}

static uint16_t argb_to_565(uint32_t c) {
    return (uint16_t)((((c >> 19) & 0x1Fu) << 11) | (((c >> 10) & 0x3Fu) << 5) | ((c >> 3) & 0x1Fu));
}

static inline volatile uint32_t *asuka_ge2d_mmio_base(void) { return g_mmio; }
static inline uint32_t asuka_ge2d_now_ms(void) { if (g_mode == 1) g_now_ms += 4u; return g_now_ms; }
static inline int32_t asuka_ge_mutex_take(void *m, uint32_t t) { (void)m; (void)t; return 0; }
static inline int32_t asuka_ge_mutex_give(void *m) { (void)m; return 0; }
static inline void asuka_ge_dcache_clean_inv(void *a, int32_t sz) {
    assert((((uintptr_t)a) & 31u) == 0u && sz > 0 && (sz & 31) == 0);
}
static inline int32_t asuka_ge_clk_is_enabled(uint32_t id) { assert(id == 28u); return g_clk_en; }

static const void *g_ge_ptr = 0;
static inline const void *ge_raw(void) { return g_ge_ptr; }
#define asuka_ge2d_stock_ge_ptr() ((const AsukaGeData *)ge_raw())

static void mock_ge_run(volatile uint32_t *m) {
    g_hw_starts++;
    assert(m[0x000u >> 2] == 0u);
    assert(m[0x008u >> 2] == 5u); /* GE_SW_RESET | GE_START_EN */
    if (g_mode == 1) { m[0x004u >> 2] = 0x31u; return; }
    uint32_t sc = m[0x010u >> 2], sz = m[0x104u >> 2], os = m[0x108u >> 2], oa = m[0x110u >> 2];
    assert((sc & 1u) == 1u && m[0x014u >> 2] == sz);
    uint16_t w = (uint16_t)(sz & 0x1FFFu), h = (uint16_t)((sz >> 16) & 0x1FFFu);
    uint16_t *dst = (uint16_t *)phy_to_ptr(oa);
    uint32_t dp = os >> 1;
    if (((sc >> 2) & 3u) == 1u) {
        assert(((sc >> 8) & 0x7Fu) == 0u && m[0x020u >> 2] != 0u && m[0x018u >> 2] != 0u);
        uint16_t col = argb_to_565(m[0x01Cu >> 2]);
        for (uint16_t y = 0; y < h; y++) for (uint16_t x = 0; x < w; x++) dst[(uint32_t)y * dp + x] = col;
    } else {
        assert(((sc >> 2) & 3u) == 0u);
        const uint16_t *src = (const uint16_t *)phy_to_ptr(m[0x020u >> 2]);
        uint32_t sp = m[0x018u >> 2] >> 1;
        for (uint16_t y = 0; y < h; y++) for (uint16_t x = 0; x < w; x++) dst[(uint32_t)y * dp + x] = src[(uint32_t)y * sp + x];
    }
    g_now_ms += 1u;
    m[0x004u >> 2] = g_mode==2 ? 0x31u : 1u;
}
#define GE_TEST_ACK(m) do{if(g_mode==2) (m)[1]=0x10u;}while(0)
#define asuka_ge2d_on_start_hook(m) mock_ge_run(m)

#include "ge2d_accel.h"
#include "ge2d_selftest.h"

/* Host mirror of two-stage run_once alloc/free lifecycle (64-bit pointer safe) */
static int g_allocs, g_frees, g_small_allocs, g_big_allocs;
static int host_two_stage_run(uint32_t now_ms) {
    g_allocs++; g_small_allocs++;
    int t0_ok = asuka_ge2d_stage2_run_tier0_with_buf(g_cma_small, now_ms);
    uintptr_t sb = ((uintptr_t)g_cma_small + 31u) & ~(uintptr_t)31u;
    uint32_t s_src = (uint32_t)(sb + ASUKA_GE2D_S2_CANARY_BYTES);
    uint32_t s_dst = (uint32_t)(sb + ASUKA_GE2D_S2_CANARY_BYTES * 2u + ASUKA_GE2D_S2_SMALL_PLANE_BYTES);
    if (!asuka_ge2d_is_quarantined(s_src) && !asuka_ge2d_is_quarantined(s_dst)) g_frees++;
    if (!t0_ok) return 0;

    g_allocs++; g_big_allocs++;
    int ok = asuka_ge2d_stage2_run_with_buf(g_cma_big, now_ms);
    uintptr_t bb = ((uintptr_t)g_cma_big + 31u) & ~(uintptr_t)31u;
    uint32_t b_src = (uint32_t)(bb + ASUKA_GE2D_S2_CANARY_BYTES);
    uint32_t b_dst = (uint32_t)(bb + ASUKA_GE2D_S2_CANARY_BYTES * 2u + ASUKA_GE2D_S2_PLANE_BYTES);
    if (!asuka_ge2d_is_quarantined(b_src) && !asuka_ge2d_is_quarantined(b_dst)) g_frees++;
    return ok;
}

static void reset_state(AsukaGeData *ge, int *lk, int *ev) {
    memset(&g_ge2d, 0, sizeof(g_ge2d));
    memset(g_mmio, 0, sizeof(g_mmio));
    memset(ge, 0, sizeof(*ge));
    ge->lock = lk; ge->wait_event = ev; ge->ge_mode = 1u;
    ge->cmd_phys = 0x40710000u; ge->base_phys = 0x40710000u; ge->dither_phys = 0x40720000u;
    ge->total_size = 1920u; ge->empty_size = 1920;
    g_ge_ptr = ge;
    g_ge2d.stage1.queue_abi_ok = 1u;
    g_ge2d.stage1.clk_ok = 1u;
    assert(asuka_ge2d_stage1_probe_from(ge, 0x00010000u, ASUKA_D13X_SID_VER_EXPECT, 100u) == 1);
    g_allocs = g_frees = g_small_allocs = g_big_allocs = g_hw_starts = 0;
    g_clk_en = 1; g_mode = 0; ge_requested = 1;
}

int main(void) {
    AsukaGeData ge; int lk = 1, ev = 1;

    /* 1. Production Stage 3 must stay compiled out even after Stage 2 passes! */
    assert(ASUKA_GE2D_STAGE2_SELFTEST_ENABLE == 1);
    assert(ASUKA_GE2D_STAGE3_COMPILE_ENABLE == 0);
    assert(ASUKA_GE2D_S2_SMALL_TOTAL_BYTES == 8416u);
    reset_state(&ge, &lk, &ev);
    assert(host_two_stage_run(1000u) == 1);
    assert(g_ge2d.stage2.passed == 1u && g_ge2d.hw_ready == 0u && asuka_ge2d_stage3_ready() == 0);
    assert(g_small_allocs == 1 && g_big_allocs == 1 && g_allocs == 2 && g_frees == 2); /* ZERO leak */
    assert(g_ge2d.req_seq == g_ge2d.done_seq && g_ge2d.req_seq >= 13u);

    reset_state(&ge,&lk,&ev);
    g_mode=2;
    assert(host_two_stage_run(1500u)==1 && g_ge2d.poll_exit==7 && g_ge2d.last_hw_status==0x10);
    assert(g_ge2d.req_seq==g_ge2d.done_seq && !g_ge2d.timeout_count && !asuka_ge2d_stage3_ready());
    /* 2. Scout timeout: ONLY 8.2 KiB scout allocated, NEVER touches 510 KiB big CMA, pauses immediately */
    reset_state(&ge, &lk, &ev);
    g_mode = 1;
    assert(host_two_stage_run(2000u) == 0);
    assert(g_small_allocs == 1 && g_big_allocs == 0 && g_allocs == 1 && g_frees == 0);
    assert(g_ge2d.start_status==0x31 && g_ge2d.last_hw_status==0x31 && g_ge2d.poll_exit==5);
    assert(g_ge2d.first_finish_ms!=0xffffffffu && g_ge2d.last_w==64 && g_ge2d.last_h==32);
    assert(g_ge2d.ownership_paused == 1u && g_ge2d.timeout_count == 1u && g_ge2d.stage2.quarantined_count == 1u);
    assert(g_ge2d.req_seq == 1u && g_ge2d.done_seq == 0u);

    /* 3. Clock disabled: 0 HW starts, 0 CMA leaks */
    reset_state(&ge, &lk, &ev);
    g_clk_en = 0;
    assert(host_two_stage_run(3000u) == 0);
    assert(g_hw_starts == 0 && g_small_allocs == 1 && g_big_allocs == 0 && g_frees == 1); /* ZERO leak */
    assert(g_ge2d.ownership_paused == 1u && g_ge2d.stage1.clk_ok == 0u && g_ge2d.first_err_stage == 19u);

    puts("PASS V55 two-stage 8.2KiB scout, zero-leak CMA, official GE reg bits, clk gate, Stage 3 hard-off");
    return 0;
}
