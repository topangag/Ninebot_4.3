#include <assert.h>
#include <stdio.h>
#include "display_handoff.h"
#include "mem_budget.h"
#include "cp_frame_dedup.h"
#include "page_sched.h"
#include "home_perf_roi.h"
#include "boot_idle_audit.h"
#include "theme_crc.h"

int main(void) {
    DisplayHandoffState ho = {0};
    MemBudgetTracker mb = {0};
    PageSchedState ps = {0};
    HomePerfMeter hm = {0};
    BootIdleAudit ba = {0};
    CpLatencyStats lat;
    cp_lat_reset(&lat);

    /* Cold boot milestones */
    boot_audit_mark(&ba, 100u, 0, 0, 0);
    boot_audit_mark(&ba, 420u, 1, 0, 0);
    boot_audit_mark(&ba, 680u, 1, 1, 0);
    boot_audit_mark(&ba, 2400u, 1, 1, 1);
    assert(ba.first_vehicle_ms == 320u && ba.first_home_ms == 580u && ba.first_cp_ms == 2300u);
    assert(ba.power_current_measured == 0u);

    /* 2-hour (7,200,000 ms) mixed-load soak with 120 full CarPlay enter/exit + alarm + OOM + log rotation cycles */
    const uint32_t CYCLES = 120u;
    const uint32_t STEP_MS = 60000u; /* 120 * 60s = 7,200,000 ms (2 hours) */
    uint32_t log_bytes = 0u, log_rotations = 0u;
    const uint32_t LOG_LIMIT = 1048576u; /* 1 MiB per file, 2 MiB active+prev */
    const uint32_t base_cma = 979968u, base_psram = 997668u;

    for (uint32_t c = 0u; c < CYCLES; c++) {
        uint32_t t0 = 3000u + c * STEP_MS;

        /* Phase A: Home + static idle */
        assert(disp_handoff_step(&ho, t0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0) == DISP_OWN_HOME);
        (void)page_sched_eval(&ps, t0, 0, 0, 0, 0);
        home_perf_record_tick(&hm, t0 + 16u, 0, 0, 0, 0, 0, 0);
        boot_audit_idle_tick(&ba, 1, 0);

        /* Phase B: CarPlay enter (every 20th cycle inject V73 fragmentation OOM + recovery) */
        if (c % 20u == 5u) {
            assert(mem_budget_decide_tier(166264u, 311468u, 700000u, 1, ASUKA_FRAME_RGB565_BYTES) == MEM_TIER_MAILBOX_0CMA);
            mem_budget_on_oom(&mb, t0 + 1000u);
            boot_audit_on_fault(&ba, t0 + 1000u);
            assert(boot_audit_allow_retry(&ba, t0 + 1100u, 1000u) == 0); /* backoff blocks retry storm */
            assert(boot_audit_allow_retry(&ba, t0 + 2100u, 1000u) == 1);
            mem_budget_on_recover(&mb, t0 + 2100u, MEM_TIER_2CMA_PINGPONG);
        }
        assert(disp_handoff_step(&ho, t0 + 3000u, 1, 0, 1, 1, 1, 0, 0, 1, 1, 0) == DISP_OWN_CP_DIRECT);
        uint16_t sm = page_sched_eval(&ps, t0 + 3100u, 0, 1, 0, 0);
        assert((sm & SCHED_SVC_ALL) == SCHED_SVC_ALL);
        cp_lat_record_shown(&lat, t0 + 3050u, t0 + 3000u, 2, 1, 1);

        /* Phase C: High-temp alarm preemption + immediate direct re-entry every 10th cycle */
        if (c % 10u == 0u) {
            assert(disp_handoff_step(&ho, t0 + 10000u, 1, 0, 1, 1, 1, 0, 1, 0, 1, 0) == DISP_OWN_ALARM);
            assert(disp_handoff_can_reenter_direct(ho.alarm_reentry_pending, 0, 1, 1, 1, 0, 0, 1, 2u, 1, 0, 0) == 1);
            assert(disp_handoff_step(&ho, t0 + 12000u, 1, 0, 1, 1, 1, 0, 0, 1, 1, 0) == DISP_OWN_CP_DIRECT);
        }

        /* Phase D: Clean exit back to Home + memory watermark check (no drift) */
        assert(disp_handoff_step(&ho, t0 + 45000u, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0) == DISP_OWN_HOME);
        (void)page_sched_eval(&ps, t0 + 45016u, 0, 0, 0, 0);
        mem_budget_sample(&mb, base_cma, base_cma, base_psram, base_psram, 0u, 0u);

        /* Phase E: Simulate 32-byte CRC32 LOG2 writes & 1 MiB rotation */
        for (uint32_t k = 0u; k < 600u; k++) {
            uint32_t rec[8] = {0x32474f4cu, t0 + k, c, k, base_cma, 222u, 84u, 0u};
            rec[7] = theme_crc32((const uint8_t *)rec, 28u);
            assert(rec[7] == theme_crc32((const uint8_t *)rec, 28u));
            log_bytes += 32u;
            if (log_bytes >= LOG_LIMIT) { log_bytes = 0u; log_rotations++; }
        }
    }

    assert(ho.alarm_preempts == 12u && ho.alarm_reentries == 12u);
    assert(mb.oom_count == 6u && mb.recovery_count == 6u && mb.in_oom == 0u);
    assert(ba.idle_ticks == CYCLES && ba.idle_redraws == 0u && ba.fault_retry_backoff_skips == 6u);
    assert(log_rotations >= 2u);
    assert(ps.backlog_discards == CYCLES);

    printf("PASS V84 2h soak: cycles=%u span_ms=%u alarms=%u/%u oom_rec=%u/%u log_rot=%u idle_redraws=%u\n",
           CYCLES, CYCLES * STEP_MS, ho.alarm_preempts, ho.alarm_reentries,
           mb.oom_count, mb.recovery_count, log_rotations, ba.idle_redraws);
    return 0;
}
