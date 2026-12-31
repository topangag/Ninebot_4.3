/* V82 (OS3.9.50): Visibility-driven CPU scheduling & background page suspension matrix.
 * Extends home_parked across all 5 operational states while guaranteeing mandatory vehicle,
 * handlebar key, radar, temperature, trip, and OTA services are NEVER suspended. */
#ifndef ASUKA_OS3_PAGE_SCHED_H
#define ASUKA_OS3_PAGE_SCHED_H

#include <stdint.h>

typedef enum {
    SCHED_HOME_VIS        = 0,
    SCHED_CONNECTING      = 1,
    SCHED_CP_STEADY       = 2,
    SCHED_URGENT_TAKEOVER = 3,
    SCHED_EXIT_OR_LOSS    = 4
} PageSchedMode;

/* Optional UI work bits (suspended when invisible) */
#define SCHED_UI_HOME_BG      (1u << 0)
#define SCHED_UI_SIDEBAR      (1u << 1)
#define SCHED_UI_MENU_PANEL   (1u << 2)
#define SCHED_UI_META_CARD    (1u << 3)
#define SCHED_UI_VOLTAGE_CARD (1u << 4)
#define SCHED_UI_THEME_NET    (1u << 5)

/* Mandatory service bits (ALWAYS enabled in every state; never frozen) */
#define SCHED_SVC_VEHICLE     (1u << 8)
#define SCHED_SVC_KEYS        (1u << 9)
#define SCHED_SVC_RADAR       (1u << 10)
#define SCHED_SVC_TEMP        (1u << 11)
#define SCHED_SVC_TRIP        (1u << 12)
#define SCHED_SVC_ALL         (SCHED_SVC_VEHICLE | SCHED_SVC_KEYS | SCHED_SVC_RADAR | SCHED_SVC_TEMP | SCHED_SVC_TRIP)

typedef struct {
    uint8_t  mode;
    uint8_t  prev_mode;
    uint16_t active_mask;
    uint32_t transitions;
    uint32_t parked_skips;
    uint32_t meta_skips;
    uint32_t backlog_discards;
    uint32_t last_enter_ms;
    uint32_t max_resume_ms;
} PageSchedState;

#ifdef ASUKA_RT_HEAP
#define g_psched_p ((PageSchedState *)g_rt[RT_psched])
#define g_psched (*g_psched_p)
#else
static PageSchedState g_psched;
#endif

static inline uint16_t page_sched_mask_for(PageSchedMode m) {
    switch (m) {
        case SCHED_HOME_VIS:
            return (uint16_t)(SCHED_SVC_ALL | SCHED_UI_HOME_BG | SCHED_UI_SIDEBAR |
                              SCHED_UI_META_CARD | SCHED_UI_VOLTAGE_CARD | SCHED_UI_THEME_NET);
        case SCHED_CONNECTING:
            return (uint16_t)(SCHED_SVC_ALL | SCHED_UI_MENU_PANEL);
        case SCHED_CP_STEADY:
            return (uint16_t)(SCHED_SVC_ALL); /* all hidden UI work paused */
        case SCHED_URGENT_TAKEOVER:
            return (uint16_t)(SCHED_SVC_ALL); /* safety/OTA/pwd/charge owns screen */
        case SCHED_EXIT_OR_LOSS:
        default:
            return (uint16_t)(SCHED_SVC_ALL | SCHED_UI_HOME_BG | SCHED_UI_VOLTAGE_CARD);
    }
}

static __attribute__((unused, noinline)) uint16_t page_sched_eval(
    PageSchedState *ps, uint32_t now_ms,
    int urgent_takeover, int parked, int connecting, int exiting_or_loss) {
    PageSchedMode next = SCHED_HOME_VIS;
    if (urgent_takeover) next = SCHED_URGENT_TAKEOVER;
    else if (exiting_or_loss) next = SCHED_EXIT_OR_LOSS;
    else if (parked) next = SCHED_CP_STEADY;
    else if (connecting) next = SCHED_CONNECTING;

    uint16_t mask = page_sched_mask_for(next);
    if ((uint8_t)next != ps->mode) {
        if (ps->mode == SCHED_CP_STEADY && next == SCHED_HOME_VIS) {
            ps->backlog_discards++;
            if (ps->last_enter_ms && now_ms >= ps->last_enter_ms) {
                uint32_t dt = now_ms - ps->last_enter_ms;
                if (dt > ps->max_resume_ms && dt < 1000u) ps->max_resume_ms = dt;
            }
        }
        ps->prev_mode = ps->mode;
        ps->mode = (uint8_t)next;
        ps->transitions++;
        ps->last_enter_ms = now_ms;
    }
    ps->active_mask = mask;
    if (next == SCHED_CP_STEADY) {
        ps->parked_skips++;
        ps->meta_skips++;
    }
    return mask;
}

#endif /* ASUKA_OS3_PAGE_SCHED_H */
