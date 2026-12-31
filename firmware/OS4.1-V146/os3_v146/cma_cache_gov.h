/*
 * Asuka OS4.1 (V138): LVGL Image Cache Budget Governor & CMA Pressure Guard
 *
 * V138 P0 improvements:
 *   - Decouples background RTP service (CGOV_F_RTP_BG) from actual projection
 *     display occupancy (CGOV_F_PROJ_DISP / CGOV_F_DE_RETIRING), OTA, and
 *     off-charge so periodic CMA/heap_sys reclaim runs during riding and
 *     background RTP without touching active projection/OTA/power flows.
 *   - Dynamic cadence: 500 ms normal, 100 ms when CMA contig < 160 KiB (<=2),
 *     next available frame when < 64 KiB (<=4), with short backoff on no
 *     measurable progress so critical state never spins every frame.
 *   - 1 ms soft budget per frame shared between mr_trim_due and CMA eviction.
 *   - Independent rollback switch: V138_RIDE_RECLAIM (default 1).
 *
 * GUI-thread only. Zero raw MMIO/CmdQ mutation. Safe no-op if ABI check fails.
 */
#ifndef ASUKA_OS3_CMA_CACHE_GOV_H
#define ASUKA_OS3_CMA_CACHE_GOV_H

#include <stdint.h>
#include "v138_menu_diag.h"
#include "v139_mem_opt.h"

#ifndef V138_RIDE_RECLAIM
#define V138_RIDE_RECLAIM 1
#endif

#define ASUKA_CACHE_BUDGET_HOME     (768u * 1024u)
#define ASUKA_CACHE_BUDGET_CUSTOM   (448u * 1024u)
#define ASUKA_CACHE_BUDGET_MENU     (320u * 1024u)
#define ASUKA_CACHE_BUDGET_LOW      (64u  * 1024u)
#define ASUKA_CMA_PRESSURE_CONTIG   (160u * 1024u)
#define ASUKA_CMA_CRITICAL_CONTIG   (64u  * 1024u)

/* Separated state flags for asuka_cache_tick_pressure().
 * Bit 0 (1) preserves backward compatibility with legacy boolean busy=1 callers. */
#define CGOV_F_PROJ_DISP   (1u << 0)
#define CGOV_F_DE_RETIRING (1u << 1)
#define CGOV_F_OTA         (1u << 2)
#define CGOV_F_OFFCHG      (1u << 3)
#define CGOV_F_RTP_BG      (1u << 4)
#define CGOV_F_MOVING      (1u << 5)
#define CGOV_F_SPD_VALID   (1u << 6)

#if V138_RIDE_RECLAIM
#define CGOV_BLOCK_MASK (CGOV_F_PROJ_DISP | CGOV_F_DE_RETIRING | CGOV_F_OTA | CGOV_F_OFFCHG)
#else
#define CGOV_BLOCK_MASK (CGOV_F_PROJ_DISP | CGOV_F_DE_RETIRING | CGOV_F_OTA | CGOV_F_OFFCHG | CGOV_F_RTP_BG)
#endif

enum {
    CGOV_SKIP_NONE = 0u,
    CGOV_SKIP_PROJ_DISP = 1u,
    CGOV_SKIP_DE_RETIRING = 2u,
    CGOV_SKIP_OTA = 3u,
    CGOV_SKIP_OFFCHG = 4u,
    CGOV_SKIP_RTP_LEGACY = 5u,
    CGOV_SKIP_FLOOR_OR_NO_CACHE = 6u,
    CGOV_SKIP_QUERY_FAIL = 7u,
    CGOV_SKIP_BACKOFF = 8u,
    CGOV_SKIP_NO_EVICTABLE = 9u,
    CGOV_SKIP_BUDGET_1MS = 10u
};

typedef struct {
    uint32_t clz;
    uint32_t node_size;
    uint32_t max_size;
    uint32_t size;
    uint32_t ops[3];
    uint32_t mutex_head;
} AsukaLvCacheHead;

typedef struct {
    uint32_t cur_budget;
    uint32_t cache_size_now;
    uint32_t cache_max_now;
    uint32_t cma_free_now;
    uint32_t cma_contig_now;
    uint32_t cma_free_min;
    uint32_t cma_contig_min;
    uint32_t evict_cnt;
    uint32_t pressure_cnt;
    uint32_t last_check_ms;
    uint8_t  sampled, abi_ok;
    uint8_t  scene; /* 0=init, 1=home, 2=menu, 3=low */
    uint8_t  pause_ticks; /* Use prior padding, preserve ABI. */
    /* V138 telemetry (allocated on RT heap inside BootHeapBlock; 0 B DEAD_BSS). */
    uint32_t before_cma_contig;
    uint32_t after_cma_contig;
    uint16_t reclaim_runs;
    uint16_t reclaim_evicts;
    uint8_t  last_flags;
    uint8_t  skip_reason;
    uint8_t  last_evicted;
    uint8_t  last_dur_ms;
    uint8_t  budget_overruns;
    uint8_t  cadence_tier; /* 0=500ms, 1=100ms, 2=next-frame */
    uint8_t  v138_pad[2];
    V138MenuDiag menu;
    V139MemDiag  v139;
} AsukaCacheGovState;

#ifdef ASUKA_RT_HEAP
#define g_cgov_p ((AsukaCacheGovState *)g_rt[RT_cgov])
#define g_cgov (*g_cgov_p)
#else
static AsukaCacheGovState g_cgov;
#endif

#ifndef ASUKA_CGOV_HOST_TEST
#define ASUKA_LV_IMG_CACHE_SLOT  (*(volatile uint32_t *)0x404A6E70u)
#define asuka_lv_cache_evict_one ((uint8_t (*)(void *, void *))0x401C7A2Au)
#define asuka_lv_mutex_lock      ((int (*)(void *))0x401CBB5Eu)
#define asuka_lv_mutex_unlock    ((int (*)(void *))0x401CBB9Cu)
#ifndef ASUKA_CGOV_NOW_MS
#define ASUKA_CGOV_NOW_MS(fallback_ms) N3_RT_TICK_MS
#endif

static AsukaLvCacheHead *asuka_cgov_cache_ptr(void) {
    uint32_t raw = ASUKA_LV_IMG_CACHE_SLOT;
    if ((raw & 3u) || raw < 0x404AC52Cu || raw > (0x40660000u - 0x40u)) return NULL;
    AsukaLvCacheHead *c = (AsukaLvCacheHead *)(uintptr_t)raw;
    if (c->node_size != 0x18u) return NULL;
    if ((c->clz & 3u) || c->clz < 0x40200000u || c->clz > 0x4036CD00u) return NULL;
    return c;
}
#else
static AsukaLvCacheHead *asuka_cgov_cache_ptr(void);
static uint8_t asuka_lv_cache_evict_one(void *c, void *ud);
#ifndef ASUKA_CGOV_NOW_MS
#define ASUKA_CGOV_NOW_MS(fallback_ms) (fallback_ms)
#endif
#endif

static void asuka_cgov_evict_to(AsukaLvCacheHead *c, uint32_t target_bytes, uint32_t max_steps) {
    AsukaCacheGovState *cg = &g_cgov;
    for (uint32_t i = 0u; i < max_steps; i++) {
        if (c->size <= target_bytes) break;
        if (!asuka_lv_cache_evict_one((void *)c, NULL)) break;
        cg->evict_cnt++;
    }
    cg->cache_size_now = c->size;
    cg->cache_max_now  = c->max_size;
}

static uint8_t asuka_cgov_block_reason(unsigned f) {
    if (f & CGOV_F_PROJ_DISP)   return CGOV_SKIP_PROJ_DISP;
    if (f & CGOV_F_DE_RETIRING) return CGOV_SKIP_DE_RETIRING;
    if (f & CGOV_F_OTA)         return CGOV_SKIP_OTA;
    if (f & CGOV_F_OFFCHG)      return CGOV_SKIP_OFFCHG;
#if !V138_RIDE_RECLAIM
    if (f & CGOV_F_RTP_BG)      return CGOV_SKIP_RTP_LEGACY;
#endif
    return CGOV_SKIP_NONE;
}

static __attribute__((noinline)) int asuka_cache_set_budget(uint32_t max_bytes, uint8_t scene) {
    AsukaCacheGovState *cg = &g_cgov;
    AsukaLvCacheHead *c = asuka_cgov_cache_ptr();
    if (!c) {
        cg->abi_ok = 0u;
        return 0;
    }
    cg->abi_ok = 1u;
    cg->scene = scene;
    if (cg->cur_budget == max_bytes && c->max_size == max_bytes) {
        cg->cache_size_now = c->size;
        cg->cache_max_now  = c->max_size;
        return 1;
    }
    void *mtx = (void *)&c->mutex_head;
    (void)asuka_lv_mutex_lock(mtx);
    c->max_size = max_bytes;
    (void)asuka_lv_mutex_unlock(mtx);
    cg->cur_budget = max_bytes;
    if (c->size > max_bytes) asuka_cgov_evict_to(c, max_bytes, 32u);
    else {
        cg->cache_size_now = c->size;
        cg->cache_max_now  = c->max_size;
    }
    return 1;
}

/* On-demand bounded CMA reclaim before VE stalls or CarPlay tier drops (GUI thread only). */
static __attribute__((noinline)) int asuka_cache_reclaim_cma(uint32_t need_contig, uint32_t q[4]) {
    AsukaCacheGovState *cg = &g_cgov;
    AsukaLvCacheHead *c = asuka_cgov_cache_ptr();
    if (q[3]>=need_contig) return 1;
    if (!c || c->size <= 65536u) return 0;
    uint32_t before = cg->evict_cnt;
    for (uint32_t i = 0u; i < 8u && c->size > 65536u; i++) {
        if (!asuka_lv_cache_evict_one((void *)c, NULL)) break;
        cg->evict_cnt++;
#ifdef PP_OK
        if (PP_OK(1, 0u, need_contig)) {
#else
        if (pp_info(1, q) && q[3] >= need_contig) {
#endif
            cg->cache_size_now = c->size;
            cg->pressure_cnt++;
            return 1;
        }
    }
    cg->cache_size_now = c->size;
    if (cg->evict_cnt != before) {
        cg->pressure_cnt++;
#ifdef PP_OK
        return PP_OK(1, 0u, need_contig);
#else
        return pp_info(1, q) && q[3] >= need_contig;
#endif
    }
    return 0;
}

/* V138: Before a genuine >mr_largest full-frame allocation on heap_sys, release
 * up to 4 idle unlocked cache entries if borrowed decoder slots are blocking it. */
static __attribute__((noinline)) void asuka_cache_prepare_fullframe(
    uint32_t need_bytes, int state_flags, const uint32_t *borrow_ptr, uint32_t largest_floor) {
    if (asuka_cgov_block_reason((unsigned)state_flags) != CGOV_SKIP_NONE) return;
    if (!borrow_ptr || !*borrow_ptr || need_bytes <= largest_floor) return;
#ifndef PP_OK
    uint32_t q[4] = {0u, 0u, 0u, 0u};
#endif
#ifdef PP_OK
    if (PP_OK(0, 0u, need_bytes)) return;
#else
    if (!pp_info(0, q) || q[3] >= need_bytes) return;
#endif
    AsukaLvCacheHead *c = asuka_cgov_cache_ptr();
    if (!c || c->size <= 65536u) return;
    uint32_t t0 = ASUKA_CGOV_NOW_MS(0u);
    for (unsigned i = 0u; i < 4u && c->size > 65536u && *borrow_ptr; i++) {
        uint32_t prev_ev = g_cgov.evict_cnt;
        asuka_cgov_evict_to(c, 65536u, 1u);
        if (g_cgov.evict_cnt == prev_ev) break;
#ifdef PP_OK
        if (PP_OK(0, 0u, need_bytes)) break;
#else
        if (!pp_info(0, q) || q[3] >= need_bytes) break;
#endif
        if ((ASUKA_CGOV_NOW_MS(0u) - t0) >= 1u) {
            if (g_cgov.budget_overruns < 255u) g_cgov.budget_overruns++;
            break;
        }
    }
}

/* Periodic CMA pressure & heap_sys loan trim watchdog (GUI thread only).
 * V138 cadence: 500ms normal, 100ms when CMA contig < 160 KiB, next-frame when < 64 KiB
 * (with backoff on no progress), 1ms soft budget shared with mr_trim_due. */
static void asuka_cache_tick_pressure(uint32_t now_ms, int state_flags) {
    AsukaCacheGovState *cg = &g_cgov;
    unsigned f = (unsigned)state_flags;
    uint32_t interval = 500u;
    uint8_t tier = 0u;
#if V138_RIDE_RECLAIM
    if (cg->sampled && cg->cma_contig_now < ASUKA_CMA_CRITICAL_CONTIG) {
        tier = 2u;
        interval = cg->pause_ticks ? 100u : 0u;
    } else if (cg->sampled && cg->cma_contig_now < ASUKA_CMA_PRESSURE_CONTIG) {
        tier = 1u;
        interval = cg->pause_ticks ? 500u : 100u;
    }
#endif
    if (cg->last_check_ms && interval && (now_ms - cg->last_check_ms) < interval) return;
    cg->last_check_ms = now_ms;
    cg->last_flags = (uint8_t)(f & 0xFFu);
    cg->cadence_tier = tier;
    cg->last_evicted = 0u;
    cg->last_dur_ms = 0u;

    uint8_t block_why = asuka_cgov_block_reason(f);
    int blocked = (block_why != CGOV_SKIP_NONE);

    AsukaLvCacheHead *c = asuka_cgov_cache_ptr();
    if (c) {
        cg->abi_ok = 1u;
        cg->cache_size_now = c->size;
        cg->cache_max_now  = c->max_size;
    }
    { uint32_t sq[4] = {0u, 0u, 0u, 0u}; int sok = pp_info(0, sq);
      v139_diag_sample(&cg->v139, sok, sq[2], sq[3], c ? c->size : 0u); }

    uint32_t t0 = ASUKA_CGOV_NOW_MS(now_ms);
    uint32_t ev_start = cg->evict_cnt;
    uint32_t q[4] = {0u, 0u, 0u, 0u};
    int over_budget = 0;

#ifdef MR_GOV
    if (c && c->size && mr_trim_due(blocked)) {
        asuka_cgov_evict_to(c, 0u, 1u);
        mr_trim_done();
        if ((ASUKA_CGOV_NOW_MS(now_ms) - t0) >= 1u) {
            over_budget = 1;
            if (cg->budget_overruns < 255u) cg->budget_overruns++;
        }
    }
#endif
    if (!pp_info(1, q)) {
        cg->skip_reason = CGOV_SKIP_QUERY_FAIL;
        return;
    }
    cg->cma_free_now   = q[2];
    cg->cma_contig_now = q[3];
    if (!cg->sampled || q[2] < cg->cma_free_min)   cg->cma_free_min   = q[2];
    if (!cg->sampled || q[3] < cg->cma_contig_min) cg->cma_contig_min = q[3];
    cg->sampled = 1u;
    cg->before_cma_contig = q[3];
    cg->after_cma_contig  = q[3];

#ifdef MR_GOV
    /* V144: Always use progressive, 1ms-budgeted, backoff-guarded CMA reclaim when
     * MR_GOV is compiled in (even with memory expansion off) so background RTP never
     * falls into the legacy 100ms 50%-eviction thrashing loop. */
    {
        if (q[3] >= ASUKA_CMA_PRESSURE_CONTIG) {
            cg->pause_ticks = 0u;
            cg->skip_reason = CGOV_SKIP_NONE;
            goto finish_tick;
        }
        if (blocked) {
            cg->skip_reason = block_why;
            goto finish_tick;
        }
        if (!c || c->size <= 65536u) {
            cg->skip_reason = CGOV_SKIP_FLOOR_OR_NO_CACHE;
            goto finish_tick;
        }
        if (over_budget) {
            cg->skip_reason = CGOV_SKIP_BUDGET_1MS;
            goto finish_tick;
        }
        if (cg->pause_ticks) {
            cg->pause_ticks--;
            cg->skip_reason = CGOV_SKIP_BACKOFF;
            goto finish_tick;
        }
        cg->pressure_cnt++;
        cg->reclaim_runs++;
        cg->skip_reason = CGOV_SKIP_NONE;
        unsigned limit = (q[3] < ASUKA_CMA_CRITICAL_CONTIG) ? 4u : 2u;
        for (unsigned i = 0u; i < limit && c->size > 65536u; i++) {
            uint32_t old = q[3], free_before = q[2], count = cg->evict_cnt;
            asuka_cgov_evict_to(c, 65536u, 1u);
            if (count == cg->evict_cnt) {
                cg->pause_ticks = 2u;
                cg->skip_reason = CGOV_SKIP_NO_EVICTABLE;
                break;
            }
            if (!pp_info(1, q)) {
                cg->pause_ticks = 2u;
                cg->skip_reason = CGOV_SKIP_QUERY_FAIL;
                break;
            }
            cg->cma_free_now   = q[2];
            cg->cma_contig_now = q[3];
            cg->after_cma_contig = q[3];
            if (q[3] >= ASUKA_CMA_PRESSURE_CONTIG) break;
            if (q[3] <= old && q[2] <= free_before) {
                cg->pause_ticks = 2u;
                cg->skip_reason = CGOV_SKIP_BACKOFF;
                break;
            }
            if ((ASUKA_CGOV_NOW_MS(now_ms) - t0) >= 1u) {
                if (cg->budget_overruns < 255u) cg->budget_overruns++;
                cg->skip_reason = CGOV_SKIP_BUDGET_1MS;
                break;
            }
        }
        goto finish_tick;
    }
#endif
    if (blocked) {
        cg->skip_reason = block_why;
    } else if (c && q[3] < ASUKA_CMA_PRESSURE_CONTIG && c->size > 65536u) {
        cg->pressure_cnt++;
        cg->reclaim_runs++;
        cg->skip_reason = CGOV_SKIP_NONE;
        asuka_cgov_evict_to(c, c->size / 2u, 8u);
        if (pp_info(1, q)) {
            cg->cma_free_now = q[2];
            cg->cma_contig_now = q[3];
            cg->after_cma_contig = q[3];
        }
    } else {
        cg->skip_reason = CGOV_SKIP_NONE;
    }

finish_tick:
    {
        uint32_t ev_d = cg->evict_cnt - ev_start;
        cg->last_evicted = (uint8_t)(ev_d > 255u ? 255u : ev_d);
        cg->reclaim_evicts = (uint16_t)(cg->reclaim_evicts + ev_d);
        uint32_t dur = ASUKA_CGOV_NOW_MS(now_ms) - t0;
        cg->last_dur_ms = (uint8_t)(dur > 255u ? 255u : dur);
    }
}

#endif /* ASUKA_OS3_CMA_CACHE_GOV_H */
