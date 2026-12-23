/* Host unit test for OS3.9 M1 Routing, Left Sidebar, Key Remap, and Contention Guards */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "router.h"

static void setup_ring(void) {
    reset_all();
    clear_phone_state();
    was_live = 0;
    open_page(0);
    profile.opt[OPT_WALLPAPER] = 3;
    ring_bar_active = 1;
    g_os39_feat.new_ring_ui = 1;
    g_os39_feat.trip_cards = 1;
    g_os39_feat.meta_cards = 1;
    g_os39_feat.cover_art = 1;
}

static void test_ring_default_interactions(void) {
    setup_ring();
    assert(page == 0 && ring_sub == 0 && ring_menu_open == 0);

    /* MID short expands left sidebar from current row (0 = Home) */
    input(2, 0);
    assert(page == 0 && ring_menu_open == 1 && ring_menu_cursor == 0);

    /* UP wraps 0 -> 4 (Settings), DOWN wraps 4 -> 0 -> 1 (CarPlay) */
    input(0, 0);
    assert(ring_menu_cursor == 4);
    input(1, 0);
    assert(ring_menu_cursor == 0);
    input(1, 0);
    assert(ring_menu_cursor == 1);

    /* Other customizable keys (3..8) must be ignored while sidebar is open */
    uint32_t gen_before = input_gen;
    for (int k = 3; k < OS2_KEYS; k++) {
        input(k, 0);
        assert(page == 0 && ring_menu_open == 1 && ring_menu_cursor == 1 && input_gen == gen_before);
    }

    /* Double-click or long-press cancels sidebar back to prior sub-screen */
    input(OS2_KEY_MENU, 0);
    assert(page == 0 && ring_menu_open == 0 && ring_sub == 0);

    /* Default MID double-click toggles Home <-> This Ride */
    input(OS2_KEY_MENU, 0);
    assert(page == 0 && ring_sub == 1 && ring_menu_open == 0);
    assert(logical_page() == 3);

    /* MID short from This Ride expands sidebar focused on row 3 */
    input(2, 0);
    assert(page == 0 && ring_menu_open == 1 && ring_menu_cursor == 3);

    /* Long-press cancels sidebar, stays on This Ride (ring_sub == 1) */
    input(OS2_KEY_BACK, 0);
    assert(page == 0 && ring_menu_open == 0 && ring_sub == 1);

    /* Long-press from This Ride returns to Ring Home */
    input(OS2_KEY_BACK, 0);
    assert(page == 0 && ring_sub == 0);
}

static void test_remapped_mid_and_cycle(void) {
    setup_ring();
    /* Remap MID short on Home to disabled (10) */
    profile.map[0][2] = 10;
    input(2, 0);
    assert(page == 0 && ring_menu_open == 0);

    /* MID double-click must open left sidebar focused on This Ride (3) */
    input(OS2_KEY_MENU, 0);
    assert(page == 0 && ring_menu_open == 1 && ring_menu_cursor == 3);

    /* Press DOWN once -> Settings (4), MID confirms -> Page 4 */
    input(1, 0);
    assert(ring_menu_cursor == 4);
    input(2, 0);
    assert(page == 4 && ring_menu_open == 0);

    /* Back from Settings returns to Home */
    input(OS2_KEY_BACK, 0);
    assert(page == 0 && ring_sub == 0);

    /* Logical page cycle: 0 -> 1 -> 2 -> 3 (Ring This Ride) -> 0 */
    setup_ring();
    input(1, 0); assert(page == 1);
    input(1, 0); assert(page == 2);
    input(1, 0); assert(page == 0 && ring_sub == 1 && logical_page() == 3);
    input(1, 0); assert(page == 0 && ring_sub == 0 && logical_page() == 0);

    /* Reverse cycle: 0 -> 3 (Ring This Ride) -> 2 -> 1 -> 0 */
    input(0, 0); assert(page == 0 && ring_sub == 1);
    input(0, 0); assert(page == 2);
    input(0, 0); assert(page == 1);
    input(0, 0); assert(page == 0 && ring_sub == 0);
}

static void test_fallback_old_menu_for_custom_empty(void) {
    setup_ring();
    /* Custom A selected (4), even if visually falling back to ring, ring_bar_active MUST be 0 */
    profile.opt[OPT_WALLPAPER] = 4;
    ring_bar_active = 0;
    input(OS2_KEY_MENU, 0);
    assert(page == 5 && cursor == 0);
    /* UP once -> Settings (4), MID confirm -> Page 4 */
    input(0, 0);
    assert(cursor == 4);
    input(2, 0);
    assert(page == 4);
}

static void test_same_tick_frame_and_sidebar_candidate(void) {
    setup_ring();
    /* Local MID click happens BEFORE link_change(1) on same tick */
    input(2, 0);
    assert(page == 0 && ring_menu_open == 1 && pending_cp_ctrl == 0);
    link_change(1);
    /* Sidebar stays open, candidate recorded, no reverse-control emitted */
    assert(page == 0 && ring_menu_open == 1 && cp_auto_cand == 1 && pending_cp_ctrl == 0);

    /* Cancel sidebar back to Home while stream still live -> enters CarPlay */
    input(OS2_KEY_BACK, 0);
    assert(page == 1 && auto_live == 1 && cp_auto_cand == 0);

    /* Open old menu from auto CarPlay, then cancel -> auto_live MUST be preserved! */
    input(OS2_KEY_MENU, 0);
    assert(page == 5 && prev_page == 1 && prev_auto_live == 1);
    input(OS2_KEY_BACK, 0);
    assert(page == 1 && auto_live == 1);
    /* Stream drops -> auto_exit returns to Home */
    link_change(0);
    assert(page == 0 && manual_exit == 0);

    /* Candidate cancelled if user picks a local page (Radar) from sidebar */
    setup_ring();
    input(2, 0);
    link_change(1);
    assert(cp_auto_cand == 1);
    input(1, 0); /* cursor 1 = CarPlay */
    input(1, 0); /* cursor 2 = Radar */
    input(2, 0); /* confirm Radar */
    assert(page == 2 && cp_auto_cand == 0);
}

static void test_urgent_preemption_and_rollback(void) {
    setup_ring();
    /* Enter This Ride, open sidebar, then urgent alert hits */
    input(OS2_KEY_MENU, 0);
    assert(page == 0 && ring_sub == 1);
    input(2, 0);
    assert(ring_menu_open == 1);
    router_on_urgent();
    /* Sidebar closes, ring_sub stays 1, does not reopen */
    assert(page == 0 && ring_menu_open == 0 && ring_sub == 1);

    /* Rollback trip_cards=0 routes dest 3 to classic Page 3 */
    g_os39_feat.trip_cards = 0;
    open_dest(3);
    assert(page == 3 && ring_sub == 0);

    /* Reachability matrix: all 7 wallpapers x all 11 MID-short mappings -> Settings reachable */
    for (int wp = 0; wp < 7; wp++) {
        for (int act = 0; act < OS2_ACTIONS; act++) {
            reset_all();
            clear_phone_state();
            was_live = 0;
            open_page(0);
            profile.opt[OPT_WALLPAPER] = (uint8_t)wp;
            ring_bar_active = (wp == 3) ? 1 : 0;
            profile.map[0][2] = (uint8_t)act;
            if (wp == 3) {
                if (act == 2) {
                    input(2, 0); /* open sidebar at 0 */
                    input(0, 0); /* wrap to 4 (Settings) */
                    input(2, 0); /* confirm */
                } else {
                    input(OS2_KEY_MENU, 0); /* open sidebar at 3 */
                    input(1, 0);            /* move to 4 (Settings) */
                    input(2, 0);            /* confirm */
                }
            } else {
                input(OS2_KEY_MENU, 0); /* open old menu at 0 */
                input(0, 0);            /* wrap to 4 (Settings) */
                input(2, 0);            /* confirm */
            }
            assert(page == 4);
        }
    }
}

int main(void) {
    test_ring_default_interactions();
    test_remapped_mid_and_cycle();
    test_fallback_old_menu_for_custom_empty();
    test_same_tick_frame_and_sidebar_candidate();
    test_urgent_preemption_and_rollback();
    printf("OS39_ROUTER_TESTS_PASS (77 reachability + contention + sidebar)\n");
    return 0;
}
