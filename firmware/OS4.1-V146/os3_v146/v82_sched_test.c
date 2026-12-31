#include <assert.h>
#include <stdio.h>
#include "page_sched.h"

int main(void) {
    PageSchedState ps = {0};

    /* 1. Home visible: home UI & services active, hidden menu panel off */
    uint16_t m = page_sched_eval(&ps, 100, 0, 0, 0, 0);
    assert((m & SCHED_SVC_ALL) == SCHED_SVC_ALL);
    assert((m & SCHED_UI_HOME_BG) && (m & SCHED_UI_META_CARD) && !(m & SCHED_UI_MENU_PANEL));

    /* 2. Connecting: low-priority home/theme preload paused, panel & services active */
    m = page_sched_eval(&ps, 200, 0, 0, 1, 0);
    assert(ps.mode == SCHED_CONNECTING && (m & SCHED_SVC_ALL) == SCHED_SVC_ALL);
    assert(!(m & SCHED_UI_HOME_BG) && !(m & SCHED_UI_THEME_NET));

    /* 3. Steady CarPlay: ALL hidden UI paused, ALL mandatory vehicle/key/radar/temp/trip services alive */
    for (uint32_t i = 0; i < 50u; i++) {
        m = page_sched_eval(&ps, 300 + i * 10, 0, 1, 0, 0);
        assert(ps.mode == SCHED_CP_STEADY);
        assert((m & SCHED_SVC_ALL) == SCHED_SVC_ALL);
        assert((m & (SCHED_UI_HOME_BG | SCHED_UI_SIDEBAR | SCHED_UI_MENU_PANEL |
                     SCHED_UI_META_CARD | SCHED_UI_VOLTAGE_CARD | SCHED_UI_THEME_NET)) == 0u);
    }
    assert(ps.parked_skips == 50u && ps.meta_skips == 50u);

    /* 4. Urgent takeover (alarm/OTA/pwd/charge): mandatory services still active */
    m = page_sched_eval(&ps, 900, 1, 1, 0, 0);
    assert(ps.mode == SCHED_URGENT_TAKEOVER && (m & SCHED_SVC_ALL) == SCHED_SVC_ALL);

    /* 5. Rapid enter/exit & half-connect cancel: backlog discard fires cleanly on resume */
    for (uint32_t i = 0; i < 30u; i++) {
        (void)page_sched_eval(&ps, 1000 + i * 40, 0, 1, 0, 0);
        m = page_sched_eval(&ps, 1015 + i * 40, 0, 0, 0, 0);
        assert(ps.mode == SCHED_HOME_VIS && (m & SCHED_UI_HOME_BG));
    }
    assert(ps.backlog_discards == 30u);

    /* 6. Exit/loss state */
    m = page_sched_eval(&ps, 3000, 0, 0, 0, 1);
    assert(ps.mode == SCHED_EXIT_OR_LOSS && (m & SCHED_SVC_ALL) == SCHED_SVC_ALL);

    printf("PASS V82 page_sched: transitions=%u parked_skips=%u backlog_discards=%u\n",
           ps.transitions, ps.parked_skips, ps.backlog_discards);
    return 0;
}
