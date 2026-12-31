#include <assert.h>
#include <stdio.h>
#include "display_handoff.h"

int main(void) {
    DisplayHandoffState st = {0};

    /* 1. Boot -> Home */
    assert(disp_handoff_step(&st, 100, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0) == DISP_OWN_HOME);

    /* 2. Enter CarPlay wait, then cancel during connect -> Home */
    assert(disp_handoff_step(&st, 200, 1, 0, 1, 0, 0, 0, 0, 0, 0, 0) == DISP_OWN_CP_WAIT);
    assert(disp_handoff_step(&st, 250, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0) == DISP_OWN_HOME);
    assert(st.cancel_connects == 1u && st.last_reason == HANDOFF_CANCEL_CONNECT);

    /* 3. Late callback arriving while on Home must be rejected */
    assert(disp_handoff_accept_late_cb(&st, 0, 0, 0) == 0);
    assert(st.late_cb_ignores == 1u);

    /* 4. Wait -> First valid frame (LVGL) -> Direct VI */
    assert(disp_handoff_step(&st, 300, 1, 0, 1, 1, 1, 0, 0, 0, 0, 0) == DISP_OWN_CP_WAIT);
    assert(disp_handoff_step(&st, 320, 1, 0, 1, 1, 1, 0, 0, 0, 1, 0) == DISP_OWN_CP_LVGL);
    assert(st.last_reason == HANDOFF_FIRST_FRAME);
    assert(disp_handoff_step(&st, 340, 1, 0, 1, 1, 1, 0, 0, 1, 1, 0) == DISP_OWN_CP_DIRECT);
    assert(st.last_reason == HANDOFF_DIRECT_ENGAGE);

    /* 5. High-temp alarm preempts Direct VI -> sets alarm_reentry_pending */
    assert(disp_handoff_step(&st, 400, 1, 0, 1, 1, 1, 0, 1, 0, 1, 0) == DISP_OWN_ALARM);
    assert(st.alarm_preempts == 1u && st.alarm_reentry_pending == 1u);

    /* 6. Alarm clears -> can immediately re-enter Direct VI */
    assert(disp_handoff_can_reenter_direct(st.alarm_reentry_pending, 0, 1, 1, 1, 0, 0, 1, 2u, 1, 0, 0) == 1);
    assert(disp_handoff_step(&st, 450, 1, 0, 1, 1, 1, 0, 0, 1, 1, 0) == DISP_OWN_CP_DIRECT);
    assert(st.alarm_reentries == 1u && st.alarm_reentry_pending == 0u && st.last_reason == HANDOFF_ALARM_REENTRY);

    /* 7. Fault fallback -> CP_LVGL */
    assert(disp_handoff_step(&st, 500, 1, 0, 1, 1, 1, 0, 0, 0, 1, 1) == DISP_OWN_CP_LVGL);
    assert(st.fault_fallbacks == 1u && st.last_reason == HANDOFF_FAULT_FALLBACK);

    /* 8. Rapid 100 enter/exit cycles */
    for (uint32_t i = 0; i < 100u; i++) {
        assert(disp_handoff_step(&st, 600 + i * 20, 1, 0, 1, 1, 1, 0, 0, 1, 1, 0) == DISP_OWN_CP_DIRECT);
        assert(disp_handoff_step(&st, 610 + i * 20, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0) == DISP_OWN_HOME);
    }

    /* 9. Blank/dark/band/stale classification */
    assert(disp_handoff_classify_frame(0, 0, 0, 1, 0, 5000) == BLANK_NONE);
    assert(disp_handoff_classify_frame(1, 0, 0, 1, 0, 5000) == BLANK_LEGIT_DARK);
    assert(disp_handoff_classify_frame(0, 1, 0, 1, 0, 5000) == BLANK_LOCAL_BAND);
    assert(disp_handoff_classify_frame(0, 1, 1, 1, 0, 5000) == BLANK_NONE);
    assert(disp_handoff_classify_frame(1, 0, 0, 0, 100, 5000) == BLANK_UNEXPECTED_ZERO);
    assert(disp_handoff_classify_frame(0, 0, 0, 0, 5000, 5000) == BLANK_STALE_HOLD);

    printf("PASS V79 display handoff: transitions=%u preempts=%u reentries=%u cancels=%u late_cb=%u\n",
           st.transitions, st.alarm_preempts, st.alarm_reentries, st.cancel_connects, st.late_cb_ignores);
    return 0;
}
