#include <assert.h>
#include <stdio.h>
#include "mem_budget.h"

int main(void) {
    MemBudgetTracker mb = {0};

    /* 1. V73 real-car fragmentation scenario: 311,468 B free, 166,264 B max contiguous (< 261,120 B) */
    MemAllocTier t_v73 = mem_budget_decide_tier(166264u, 311468u, 700000u, 1, ASUKA_FRAME_RGB565_BYTES);
    assert(t_v73 == MEM_TIER_MAILBOX_0CMA);
    mem_budget_sample(&mb, 311468u, 166264u, 700000u, 650000u, 0u, 0u);
    assert(mb.degrade_level == 2u && mb.cma_contig_min == 166264u);
    mem_budget_on_oom(&mb, 1000u);
    assert(mb.oom_count == 1u && mb.in_oom == 1u);

    /* 2. Exact 1-frame boundary checks: 261,119 vs 261,120 vs 2x + 32 KiB */
    assert(mem_budget_decide_tier(261119u, 400000u, 700000u, 1, 261120u) == MEM_TIER_MAILBOX_0CMA);
    assert(mem_budget_decide_tier(262144u, 300000u, 700000u, 1, 261120u) == MEM_TIER_1CMA_FB_IDLE);
    assert(mem_budget_decide_tier(262144u, 300000u, 400000u, 1, 261120u) == MEM_TIER_1CMA_SINGLE);
    assert(mem_budget_decide_tier(262144u, 555008u, 700000u, 1, 261120u) == MEM_TIER_2CMA_PINGPONG);

    /* 3. Recovery after fragmentation clears */
    mem_budget_on_recover(&mb, 1180u, MEM_TIER_1CMA_FB_IDLE);
    assert(mb.in_oom == 0u && mb.recovery_count == 1u && mb.recovery_max_ms == 180u && mb.degrade_level == 0u);

    /* 4. Consecutive GE2D timeouts: quarantined bytes are strictly monotonic until reboot */
    mem_budget_sample(&mb, 600000u, 400000u, 900000u, 850000u, 1u, 261120u);
    mem_budget_sample(&mb, 600000u, 400000u, 900000u, 850000u, 2u, 522240u);
    mem_budget_sample(&mb, 600000u, 400000u, 900000u, 850000u, 0u, 0u); /* must NOT shrink quarantine! */
    assert(mb.quarantine_blocks == 2u && mb.quarantine_bytes == 522240u);

    /* 5. 500 warmup + enter/exit cycles: zero downward drift */
    uint32_t base_cma = 979968u, base_psram = 997668u;
    for (uint32_t i = 0; i < 500u; i++) {
        assert(mem_budget_decide_tier(base_cma, base_cma, base_psram, 1, 261120u) == MEM_TIER_2CMA_PINGPONG);
        mem_budget_sample(&mb, base_cma, base_cma, base_psram, base_psram, 2u, 522240u);
    }
    assert(mb.cma_free_min == 311468u && mb.quarantine_bytes == 522240u);

    printf("PASS V80 mem budget: v73_frag=fallback boundary=262144 oom=%u rec_ms=%u quar=%uB\n",
           mb.oom_count, mb.recovery_max_ms, mb.quarantine_bytes);
    return 0;
}
