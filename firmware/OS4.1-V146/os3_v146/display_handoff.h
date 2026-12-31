/* V79 (OS3.9.47): Explicit display ownership state machine & anti-black-flash handoff guard.
 * Tracks who owns the physical scanout plane across Home, CarPlay wait/LVGL/direct VI,
 * urgent alarm preemption + immediate re-entry, cancel-during-connect, and teardown. */
#ifndef ASUKA_OS3_DISPLAY_HANDOFF_H
#define ASUKA_OS3_DISPLAY_HANDOFF_H

#include <stdint.h>

typedef enum {
    DISP_OWN_OFF       = 0,
    DISP_OWN_OTA_PWD   = 1,
    DISP_OWN_HOME      = 2,
    DISP_OWN_CP_WAIT   = 3,
    DISP_OWN_CP_LVGL   = 4,
    DISP_OWN_CP_DIRECT = 5,
    DISP_OWN_ALARM     = 6,
    DISP_OWN_RETIRING  = 7
} DispOwner;

typedef enum {
    HANDOFF_INIT           = 0,
    HANDOFF_FIRST_FRAME    = 1,
    HANDOFF_DIRECT_ENGAGE  = 2,
    HANDOFF_ALARM_PREEMPT  = 3,
    HANDOFF_ALARM_REENTRY  = 4,
    HANDOFF_SIGNAL_LOSS    = 5,
    HANDOFF_DECODE_FAIL    = 6,
    HANDOFF_EXIT_HOME      = 7,
    HANDOFF_OTA_PWD        = 8,
    HANDOFF_CANCEL_CONNECT = 9,
    HANDOFF_FAULT_FALLBACK = 10
} DispReason;

typedef enum {
    BLANK_NONE            = 0,
    BLANK_LEGIT_DARK      = 1,
    BLANK_LOCAL_BAND      = 2,
    BLANK_UNEXPECTED_ZERO = 3,
    BLANK_STALE_HOLD      = 4
} DispBlankKind;

typedef struct {
    uint8_t  owner;
    uint8_t  prev_owner;
    uint8_t  last_reason;
    uint8_t  alarm_reentry_pending;
    uint32_t transitions;
    uint32_t alarm_preempts;
    uint32_t alarm_reentries;
    uint32_t fault_fallbacks;
    uint32_t cancel_connects;
    uint32_t late_cb_ignores;
    uint32_t stale_exits;
    uint32_t last_transition_ms;
} DisplayHandoffState;

#ifdef ASUKA_RT_HEAP
#define g_handoff_p ((DisplayHandoffState *)g_rt[RT_handoff])
#define g_handoff (*g_handoff_p)
#else
static DisplayHandoffState g_handoff;
#endif

static inline int disp_handoff_can_reenter_direct(
    int alarm_reentry_pending, int critical_hot, int proj_live, int page,
    int g_was_proj, int de_retiring, int vi_active, int cp_valid,
    uint8_t pp_mode, int opt_in, int disabled_by_fault, int cp_active) {
    return alarm_reentry_pending && !critical_hot && proj_live && page == 1 &&
           g_was_proj && !de_retiring && !vi_active && cp_valid && !cp_active &&
           pp_mode >= 2u && opt_in && !disabled_by_fault;
}

static inline DispBlankKind disp_handoff_classify_frame(
    int all_zero, int has_local_band, int band_confirmed,
    int link_alive, uint32_t stale_ms, uint32_t stale_limit_ms) {
    if (!link_alive && stale_ms >= stale_limit_ms) return BLANK_STALE_HOLD;
    if (has_local_band && !band_confirmed) return BLANK_LOCAL_BAND;
    if (all_zero) return link_alive ? BLANK_LEGIT_DARK : BLANK_UNEXPECTED_ZERO;
    return BLANK_NONE;
}

static inline DispOwner disp_handoff_resolve(
    int powered, int ota_or_pwd, int page, int proj_live, int was_proj,
    int de_retiring, int critical_hot, int vi_active, int cp_valid) {
    if (!powered) return DISP_OWN_OFF;
    if (ota_or_pwd) return DISP_OWN_OTA_PWD;
    if (de_retiring) return DISP_OWN_RETIRING;
    if (proj_live && page == 1) {
        if (critical_hot) return DISP_OWN_ALARM;
        if (vi_active) return DISP_OWN_CP_DIRECT;
        if (cp_valid) return DISP_OWN_CP_LVGL;
        return DISP_OWN_CP_WAIT;
    }
    if (page == 1 && !was_proj) return DISP_OWN_CP_WAIT;
    return DISP_OWN_HOME;
}

static __attribute__((unused, noinline)) DispOwner disp_handoff_step(
    DisplayHandoffState *st, uint32_t now_ms,
    int powered, int ota_or_pwd, int page, int proj_live, int was_proj,
    int de_retiring, int critical_hot, int vi_active, int cp_valid,
    int disabled_by_fault) {
    DispOwner next = disp_handoff_resolve(
        powered, ota_or_pwd, page, proj_live, was_proj,
        de_retiring, critical_hot, vi_active, cp_valid);
    DispOwner cur = (DispOwner)st->owner;
    if (next == cur) return next;

    DispReason reason = HANDOFF_INIT;
    if (next == DISP_OWN_OTA_PWD) {
        reason = HANDOFF_OTA_PWD;
    } else if (next == DISP_OWN_ALARM) {
        reason = HANDOFF_ALARM_PREEMPT;
        st->alarm_preempts++;
        if (cur == DISP_OWN_CP_DIRECT) st->alarm_reentry_pending = 1u;
    } else if ((cur == DISP_OWN_ALARM || st->alarm_reentry_pending) && next == DISP_OWN_CP_DIRECT) {
        reason = HANDOFF_ALARM_REENTRY;
        st->alarm_reentries++;
        st->alarm_reentry_pending = 0u;
    } else if (cur == DISP_OWN_CP_WAIT && next == DISP_OWN_HOME) {
        reason = HANDOFF_CANCEL_CONNECT;
        st->cancel_connects++;
        st->alarm_reentry_pending = 0u;
    } else if (cur == DISP_OWN_CP_DIRECT && next == DISP_OWN_CP_LVGL && disabled_by_fault) {
        reason = HANDOFF_FAULT_FALLBACK;
        st->fault_fallbacks++;
    } else if (next == DISP_OWN_CP_DIRECT) {
        reason = HANDOFF_DIRECT_ENGAGE;
    } else if (cur == DISP_OWN_CP_WAIT && next == DISP_OWN_CP_LVGL) {
        reason = HANDOFF_FIRST_FRAME;
    } else if (next == DISP_OWN_HOME || next == DISP_OWN_OFF) {
        reason = HANDOFF_EXIT_HOME;
        st->alarm_reentry_pending = 0u;
    } else if (next == DISP_OWN_RETIRING) {
        reason = HANDOFF_SIGNAL_LOSS;
        st->alarm_reentry_pending = 0u;
    }

    st->prev_owner = (uint8_t)cur;
    st->owner = (uint8_t)next;
    st->last_reason = (uint8_t)reason;
    st->transitions++;
    st->last_transition_ms = now_ms;
    return next;
}

static inline int disp_handoff_accept_late_cb(DisplayHandoffState *st, int proj_live, int page, int de_retiring) {
    if (!proj_live || page != 1 || de_retiring || st->owner == DISP_OWN_HOME || st->owner == DISP_OWN_OFF || st->owner == DISP_OWN_OTA_PWD) {
        st->late_cb_ignores++;
        return 0;
    }
    return 1;
}

#endif /* ASUKA_OS3_DISPLAY_HANDOFF_H */
