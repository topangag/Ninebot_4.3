/*
 * Asuka OS4.1 (V139): Decorative Page Cache Bonus Headroom Policy & Telemetry
 *
 * Independent compile-time feature switches (all default 0 = exact V138 behavior):
 *   - V139_DECOR_BONUS_MODE:
 *       0 (A): V138 legacy full mr_cache_bonus() (control / rollback)
 *       1 (B): Cap decorative bonus at 50% of mr_cache_bonus()
 *       2 (C): Reserve 64 KiB headroom -> max(0, bonus - 64 KiB)
 *       3 (D): Reserve 128 KiB headroom -> max(0, bonus - 128 KiB)
 *       4 (E): Base budget only, 0 bonus (offline extreme control)
 *   - V139_P2_OPT:
 *       0: Off (default; enabled only after P2-A evidence + P2-B verification)
 *
 * Safety invariants:
 *   - Projection display (CarPlay) ALWAYS keeps ASUKA_CACHE_BUDGET_LOW (64 KiB).
 *   - Never alters decoder_pool.h banks, MR_RESERVE, MR_LARGEST, or MR_LOAN_CAP.
 *   - Never alters cma_cache_gov.h reclaim cadence, 1ms soft budget, or floors.
 *   - Pure integer math with unsigned underflow & overflow guards.
 *   - Zero DEAD_BSS overhead: V139MemDiag lives inside AsukaCacheGovState on RT heap.
 */
#ifndef ASUKA_OS3_V139_MEM_OPT_H
#define ASUKA_OS3_V139_MEM_OPT_H

#include <stdint.h>

#ifndef V139_DECOR_BONUS_MODE
#define V139_DECOR_BONUS_MODE 0u
#endif

#ifndef V139_P2_OPT
#define V139_P2_OPT 0u
#endif

#define V139_BONUS_MODE_LEGACY_A   0u
#define V139_BONUS_MODE_HALF_B     1u
#define V139_BONUS_MODE_RES64K_C   2u
#define V139_BONUS_MODE_RES128K_D  3u
#define V139_BONUS_MODE_BASEONLY_E 4u

#define V139_RESERVE_64K_BYTES     (64u * 1024u)
#define V139_RESERVE_128K_BYTES    (128u * 1024u)

typedef struct {
    uint32_t raw_bonus_last;
    uint32_t eff_bonus_last;
    uint32_t base_budget_last;
    uint32_t limit_last;
    uint32_t sys_free_now;
    uint32_t sys_contig_now;
    uint32_t sys_free_min;
    uint32_t sys_contig_min;
    uint32_t cache_used_peak;
    uint32_t p2_saved_bytes;
    uint8_t  sys_sampled;
    uint8_t  bonus_mode;
    uint8_t  p2_flags;
    uint8_t  pad;
} V139MemDiag;

static inline uint32_t v139_decor_effective_bonus(uint32_t raw_bonus, uint8_t mode) {
    switch (mode) {
    case V139_BONUS_MODE_HALF_B:
        return raw_bonus >> 1;
    case V139_BONUS_MODE_RES64K_C:
        return (raw_bonus > V139_RESERVE_64K_BYTES) ? (raw_bonus - V139_RESERVE_64K_BYTES) : 0u;
    case V139_BONUS_MODE_RES128K_D:
        return (raw_bonus > V139_RESERVE_128K_BYTES) ? (raw_bonus - V139_RESERVE_128K_BYTES) : 0u;
    case V139_BONUS_MODE_BASEONLY_E:
        return 0u;
    case V139_BONUS_MODE_LEGACY_A:
    default:
        return raw_bonus;
    }
}

static inline uint32_t v139_decor_page_budget(uint32_t base_budget, uint32_t raw_bonus,
                                              int is_projection, uint8_t mode,
                                              uint32_t low_budget) {
    if (is_projection) return low_budget;
    uint32_t eff = v139_decor_effective_bonus(raw_bonus, mode);
    if ((0xFFFFFFFFu - base_budget) < eff) return 0xFFFFFFFFu;
    return base_budget + eff;
}

static inline void v139_diag_record_budget(V139MemDiag *d, uint32_t base_budget,
                                           uint32_t raw_bonus, uint32_t eff_bonus,
                                           uint32_t limit, uint8_t mode) {
    if (!d) return;
    d->base_budget_last = base_budget;
    d->raw_bonus_last = raw_bonus;
    d->eff_bonus_last = eff_bonus;
    d->limit_last = limit;
    d->bonus_mode = mode;
    d->p2_flags = (uint8_t)(V139_P2_OPT & 0xFFu);
}

static inline void v139_diag_sample(V139MemDiag *d, int sys_ok,
                                    uint32_t sys_free, uint32_t sys_contig,
                                    uint32_t cache_used) {
    if (!d) return;
    if (cache_used > d->cache_used_peak) d->cache_used_peak = cache_used;
    d->bonus_mode = (uint8_t)(V139_DECOR_BONUS_MODE & 0xFFu);
    d->p2_flags = (uint8_t)(V139_P2_OPT & 0xFFu);
    if (!sys_ok) return;
    d->sys_free_now = sys_free;
    d->sys_contig_now = sys_contig;
    if (!d->sys_sampled || sys_free < d->sys_free_min) d->sys_free_min = sys_free;
    if (!d->sys_sampled || sys_contig < d->sys_contig_min) d->sys_contig_min = sys_contig;
    d->sys_sampled = 1u;
}

#endif /* ASUKA_OS3_V139_MEM_OPT_H */
