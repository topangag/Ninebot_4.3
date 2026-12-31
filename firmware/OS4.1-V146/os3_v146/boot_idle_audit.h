/* V84 (OS3.9.52): Cold-boot milestone & static-idle wakeup audit + fault retry-storm guard.
 * Never claims power-saving percentages without real ammeter measurements on identical hardware. */
#ifndef ASUKA_OS3_BOOT_IDLE_AUDIT_H
#define ASUKA_OS3_BOOT_IDLE_AUDIT_H

#include <stdint.h>

typedef struct {
    uint32_t boot_t0_ms;
    uint32_t first_vehicle_ms;
    uint32_t first_home_ms;
    uint32_t first_cp_ms;
    uint32_t idle_ticks;
    uint32_t idle_redraws;
    uint32_t fault_retry_backoff_skips;
    uint32_t last_fault_ms;
    uint16_t max_page_switch_ms;
    uint8_t  power_current_measured; /* 0 offline; ammeter required on vehicle */
    uint8_t  fault_backoff_active, marks;
#ifdef ASUKA_RT_HEAP
    uint32_t diag_boot[8];
#endif
} BootIdleAudit;

#ifdef ASUKA_RT_HEAP
#define g_boot_audit_p ((BootIdleAudit *)g_rt[RT_boot_audit])
#define g_boot_audit (*g_boot_audit_p)
#else
static BootIdleAudit g_boot_audit;
#endif

static inline void boot_audit_mark(BootIdleAudit *a, uint32_t now_ms, int veh_valid, int home_ready, int cp_live) {
    if (!(a->marks & 1)) { a->boot_t0_ms=now_ms; a->marks|=1; }
    uint32_t dt=now_ms-a->boot_t0_ms;
    if (veh_valid && !(a->marks&2)) { a->first_vehicle_ms=dt; a->marks|=2; }
    if (home_ready && !(a->marks&4)) { a->first_home_ms=dt; a->marks|=4; }
    if (cp_live && !(a->marks&8)) { a->first_cp_ms=dt; a->marks|=8; }
}

static inline void boot_audit_idle_tick(BootIdleAudit *a, int is_static_idle, int did_redraw) {
    if (!is_static_idle) return;
    a->idle_ticks++;
    if (did_redraw) a->idle_redraws++;
}

/* Prevents continuous retry storms or repeated re-init after consecutive faults. */
static inline int boot_audit_allow_retry(BootIdleAudit *a, uint32_t now_ms, uint32_t min_backoff_ms) {
    if (a->fault_backoff_active && (now_ms - a->last_fault_ms) < min_backoff_ms) {
        a->fault_retry_backoff_skips++;
        return 0;
    }
    a->fault_backoff_active = 0u;
    return 1;
}

static inline void boot_audit_on_fault(BootIdleAudit *a, uint32_t now_ms) {
    a->last_fault_ms = now_ms;
    a->fault_backoff_active = 1u;
}

#endif /* ASUKA_OS3_BOOT_IDLE_AUDIT_H */
