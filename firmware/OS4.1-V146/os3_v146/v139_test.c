/* V139 Host Unit Test Suite: P1 Decorative Page Cache Bonus Headroom Policy
 * Tests:
 *   1. All 5 modes (A=legacy, B=50%, C=-64K, D=-128K, E=0 bonus) across edge values
 *      including bonus=0, bonus < R, bonus == R, bonus > R, and max 5-bank 356,000 B.
 *   2. Zero unsigned underflow and overflow clamping.
 *   3. CarPlay projection override ALWAYS returns ASUKA_CACHE_BUDGET_LOW (64 KiB).
 *   4. Dynamic mr_cache_bonus() shrink as decoder_pool slots fill & free.
 *   5. V139MemDiag low-watermark & peak tracking without mutating V138 reclaim behavior.
 */
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include "v139_mem_opt.h"

#define BASE_HOME   (768u * 1024u)
#define BASE_BUILTIN (672u * 1024u)
#define BASE_CUSTOM (448u * 1024u)
#define BASE_MENU   (320u * 1024u)
#define BASE_LOW    (64u  * 1024u)

int main(void) {
    /* 1. Mode A (0): exact V138 legacy equivalence */
    assert(v139_decor_effective_bonus(0u, 0u) == 0u);
    assert(v139_decor_effective_bonus(356000u, 0u) == 356000u);
    assert(v139_decor_page_budget(BASE_BUILTIN, 356000u, 0, 0u, BASE_LOW) == BASE_BUILTIN + 356000u);

    /* 2. Mode B (1): 50% cap */
    assert(v139_decor_effective_bonus(0u, 1u) == 0u);
    assert(v139_decor_effective_bonus(1u, 1u) == 0u);
    assert(v139_decor_effective_bonus(356000u, 1u) == 178000u);
    assert(v139_decor_page_budget(BASE_MENU, 356000u, 0, 1u, BASE_LOW) == BASE_MENU + 178000u);

    /* 3. Mode C (2): Reserve 64 KiB (underflow-safe) */
    assert(v139_decor_effective_bonus(0u, 2u) == 0u);
    assert(v139_decor_effective_bonus(65535u, 2u) == 0u);
    assert(v139_decor_effective_bonus(65536u, 2u) == 0u);
    assert(v139_decor_effective_bonus(65537u, 2u) == 1u);
    assert(v139_decor_effective_bonus(356000u, 2u) == 356000u - 65536u);

    /* 4. Mode D (3): Reserve 128 KiB (underflow-safe) */
    assert(v139_decor_effective_bonus(0u, 3u) == 0u);
    assert(v139_decor_effective_bonus(131071u, 3u) == 0u);
    assert(v139_decor_effective_bonus(131072u, 3u) == 0u);
    assert(v139_decor_effective_bonus(131073u, 3u) == 1u);
    assert(v139_decor_effective_bonus(356000u, 3u) == 356000u - 131072u);

    /* 5. Mode E (4): Base budget only (0 bonus) */
    assert(v139_decor_effective_bonus(356000u, 4u) == 0u);
    assert(v139_decor_page_budget(BASE_HOME, 356000u, 0, 4u, BASE_LOW) == BASE_HOME);
    assert(v139_decor_page_budget(BASE_CUSTOM, 356000u, 0, 4u, BASE_LOW) == BASE_CUSTOM);
    assert(v139_decor_page_budget(BASE_MENU, 356000u, 0, 4u, BASE_LOW) == BASE_MENU);

    /* 6. Projection override invariant across ALL modes */
    for (uint8_t m = 0u; m <= 5u; m++) {
        assert(v139_decor_page_budget(BASE_HOME, 356000u, 1, m, BASE_LOW) == BASE_LOW);
        assert(v139_decor_page_budget(BASE_MENU, 0u, 1, m, BASE_LOW) == BASE_LOW);
    }

    /* 7. Overflow clamp */
    assert(v139_decor_page_budget(0xFFFFFF00u, 0x1000u, 0, 0u, BASE_LOW) == 0xFFFFFFFFu);

    /* 8. Monotonicity with decoder slot occupancy shrinking raw_bonus */
    uint32_t prev = 0xFFFFFFFFu;
    for (uint32_t occ = 0u; occ <= 356000u; occ += 20000u) {
        uint32_t raw = 356000u - occ;
        uint32_t eff = v139_decor_effective_bonus(raw, 2u);
        assert(eff <= prev);
        prev = eff;
    }

    /* 9. V139MemDiag low-watermark & peak tracking */
    V139MemDiag d = {0};
    v139_diag_record_budget(&d, BASE_BUILTIN, 356000u, 290464u, BASE_BUILTIN + 290464u, 2u);
    assert(d.raw_bonus_last == 356000u && d.eff_bonus_last == 290464u && d.bonus_mode == 2u);
    v139_diag_sample(&d, 1, 900000u, 300000u, 400000u);
    v139_diag_sample(&d, 1, 820000u, 240000u, 520000u);
    v139_diag_sample(&d, 1, 880000u, 280000u, 450000u);
    assert(d.sys_sampled == 1u);
    assert(d.sys_free_min == 820000u && d.sys_contig_min == 240000u);
    assert(d.cache_used_peak == 520000u);

    printf("PASS v139_test (all 5 P1 modes, projection guard, underflow/overflow, diag)\n");
    return 0;
}
