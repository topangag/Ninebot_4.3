/* Host unit test for OS3.9.78 (V110) Routing, 4/5-slot Left Sidebar, Home-only This Ride toggle, Key Remap, and Contention Guards */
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
    assert(nav_count() == 4);
    assert(nav_dest_at(0) == 1 && nav_dest_at(1) == 0 && nav_dest_at(2) == 5 && nav_dest_at(3) == 4);

    /* MID short expands left sidebar from current row (1 = Home) */
    input(2, 0);
    assert(page == 0 && ring_menu_open == 1 && ring_menu_cursor == 1);

    /* UP selects CarPlay (0), then wraps to Settings (3). */
    input(0, 0); assert(ring_menu_cursor == 0 && nav_dest_at(0) == 1);
    input(0, 0); assert(ring_menu_cursor == 3 && nav_dest_at(3) == 4);
    input(1, 0); assert(ring_menu_cursor == 0);
    input(1, 0); assert(ring_menu_cursor == 1);

    /* Other customizable keys (3..8) must be ignored while sidebar is open */
    uint32_t gen_before = input_gen;
    for (int k = 3; k < OS2_KEYS; k++) {
        input(k, 0);
        assert(page == 0 && ring_menu_open == 1 && ring_menu_cursor == 1 && input_gen == gen_before);
    }

    /* Double-click or long-press cancels sidebar back to prior Home state */
    input(OS2_KEY_MENU, 0);
    assert(page == 0 && ring_menu_open == 0 && ring_sub == 0);

    /* Default MID double-click on Home toggles Home widgets <-> This Ride widgets (NOT a standalone page!) */
    input(OS2_KEY_MENU, 0);
    assert(page == 0 && ring_sub == 1 && ring_menu_open == 0);
    assert(logical_page() == 0);

    /* MID short while This Ride widgets are shown expands sidebar focused on Home (row 1) */
    input(2, 0);
    assert(page == 0 && ring_menu_open == 1 && ring_menu_cursor == 1);

    /* Long-press cancels sidebar, stays on Home with This Ride widgets (ring_sub == 1) */
    input(OS2_KEY_BACK, 0);
    assert(page == 0 && ring_menu_open == 0 && ring_sub == 1);

    /* Double-click MID on Home again toggles This Ride widgets back off */
    input(OS2_KEY_MENU, 0);
    assert(page == 0 && ring_sub == 0 && ring_menu_open == 0);

    /* Double-click back on, then long-press BACK returns to normal Home widgets */
    input(OS2_KEY_MENU, 0);
    assert(page == 0 && ring_sub == 1);
    input(OS2_KEY_BACK, 0);
    assert(page == 0 && ring_sub == 0);

    /* Double-click MID on Now Playing (ring_sub == 2) MUST NOT toggle This Ride; opens sidebar on Music */
    input(1, 0);
    assert(page == 0 && ring_sub == 2 && logical_page() == 5);
    input(OS2_KEY_MENU, 0);
    assert(page == 0 && ring_sub == 2 && ring_menu_open == 1 && nav_dest_at(ring_menu_cursor) == 5);
    input(OS2_KEY_BACK, 0);
    assert(page == 0 && ring_sub == 2 && ring_menu_open == 0);

    /* open_dest(3) must NEVER enter standalone page 3 or ring_sub == 1 */
    open_dest(3);
    assert(page == 0 && ring_sub == 0 && logical_page() == 0);
}

static void test_remapped_mid_and_cycle(void) {
    setup_ring();
    /* Remap MID short on Home to disabled (10) */
    profile.map[0][2] = 10;
    input(2, 0);
    assert(page == 0 && ring_menu_open == 0);

    /* MID double-click opens left sidebar focused on Home (1) when MID short is remapped */
    input(OS2_KEY_MENU, 0);
    assert(page == 0 && ring_menu_open == 1 && ring_menu_cursor == 1);

    /* Press DOWN twice -> Music (2) -> Settings (3), MID confirms -> Page 4 */
    input(1, 0);
    assert(ring_menu_cursor == 2 && nav_dest_at(2) == 5);
    input(1, 0);
    assert(ring_menu_cursor == 3 && nav_dest_at(3) == 4);
    input(2, 0);
    assert(page == 4 && ring_menu_open == 0);

    /* Back from Settings returns to Home */
    input(OS2_KEY_BACK, 0);
    assert(page == 0 && ring_sub == 0);

    setup_ring();
    assert(!radar_ui_enabled());
    for (int radar = 0; radar < 2; ++radar) {
        option_set(ITEM_RADAR_UI, radar);
        const int expected[] = {2, 1, 0, 5, 4};
        int n = 4 + radar;
        assert(nav_count() == n);
        for (int i = 0; i < n; i++) assert(nav_dest_at(i) == expected[i + (!radar)]);
        for (int key = 0; key < 2; key++) {
            int slot = nav_slot_of(0);
            for (int i = 0; i < n - 1; i++) {
                int prev_dest = nav_dest_at(slot);
                slot = (slot + n - 1 + (key ? 1 : -1)) % (n - 1);
                input(key, 0);
                if (key && prev_dest == 5) {
                    /* Down from Music (5) previews Settings (n-1) in sidebar */
                    assert(ring_menu_open && ring_menu_cursor == n - 1 && logical_page() == 5);
                    input(OS2_KEY_BACK, 0);
                    assert(!ring_menu_open && logical_page() == 5);
                    input(1, 0); input(2, 0);
                    assert(page == 4 && depth == 0 && !ring_menu_open && g_settings_from_sb);
                    input(OS2_KEY_BACK, 0);
                    assert(logical_page() == 0);
                    break;
                }
                assert(logical_page() == nav_dest_at(slot));
                assert(page != 3 && ring_sub != 1);
            }
        }
        input(2, 0); input(0, 0); input(2, 0);
        assert(page == 1 && !ring_menu_open);
        input(1, 0); assert(logical_page() == 0);
    }
    option_set(ITEM_RADAR_UI, 0);
}

static void test_fallback_old_menu_for_custom_empty(void) {
    setup_ring();
    /* Custom A selected (4), even if visually falling back to ring, ring_bar_active MUST be 0 */
    profile.opt[OPT_WALLPAPER] = 4;
    ring_bar_active = 0;
    input(OS2_KEY_MENU, 0);
    assert(page == 5 && cursor == 1);
    /* UP twice -> CarPlay (0) -> Settings (3), MID confirm -> Page 4 */
    input(0, 0);
    assert(cursor == 0);
    input(0, 0);
    assert(cursor == 3 && nav_dest_at(3) == 4);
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

    /* Candidate cancelled if user picks a local page (Music by default; Radar when enabled) from sidebar */
    setup_ring();
    input(2, 0);
    link_change(1);
    assert(cp_auto_cand == 1);
    input(1, 0); /* cursor 2 = Music (dest 5) */
    input(2, 0); /* confirm Music */
    assert(page == 0 && ring_sub == 2 && logical_page() == 5 && cp_auto_cand == 0);

    /* Same check with Radar UI enabled: cursor 0 = Radar (dest 2) */
    setup_ring();
    option_set(ITEM_RADAR_UI, 1);
    input(2, 0);
    link_change(1);
    assert(cp_auto_cand == 1);
    input(0, 0); input(0, 0);
    input(2, 0);
    assert(page == 2 && cp_auto_cand == 0);
}

static void test_urgent_preemption_and_reachability(void) {
    setup_ring();
    /* Toggle This Ride widgets on Home, open sidebar, then urgent alert hits */
    input(OS2_KEY_MENU, 0);
    assert(page == 0 && ring_sub == 1);
    input(2, 0);
    assert(ring_menu_open == 1 && ring_menu_cursor == 1);
    router_on_urgent();
    /* Sidebar closes, ring_sub stays 1, does not reopen */
    assert(page == 0 && ring_menu_open == 0 && ring_sub == 1);

    /* Even with trip_cards=0, dest 3 never opens classic Page 3 */
    g_os39_feat.trip_cards = 0;
    open_dest(3);
    assert(page == 0 && ring_sub == 0);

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
                    input(2, 0); /* open sidebar at 1 */
                    input(0, 0); /* 0 (CarPlay) */
                    input(0, 0); /* wrap to 3 (Settings) */
                    input(2, 0); /* confirm */
                } else {
                    input(OS2_KEY_MENU, 0); /* open sidebar at 1 */
                    input(0, 0);            /* 0 (CarPlay) */
                    input(0, 0);            /* wrap to 3 (Settings) */
                    input(2, 0);            /* confirm */
                }
            } else {
                input(OS2_KEY_MENU, 0); /* open old menu at 1 */
                input(0, 0);            /* 0 (CarPlay) */
                input(0, 0);            /* wrap to 3 (Settings) */
                input(2, 0);            /* confirm */
            }
            assert(page == 4);
        }
    }
}

int main(void) {
    for (int id = 1; id <= 6; id++) {
        setup_ring();
        ring_bar_active = (id == 3);
        profile.opt[OPT_WALLPAPER] = (uint8_t)id;
        profile.map[0][0] = 8;
        input(0, 1);
        assert(profile.opt[OPT_WALLPAPER] == id);
        input(0, 0);
        assert(profile.opt[OPT_WALLPAPER] == (id == 6 ? 1 : id + 1));
    }
    for (int radar = 0; radar < 2; radar++) {
        setup_ring();
        ring_bar_active = 0;
        profile.opt[OPT_WALLPAPER] = 4;
        option_set(ITEM_RADAR_UI, radar);
        input(0, 0); assert(page == 1);
        if (radar) { input(0, 0); assert(page == 2); input(1, 0); assert(page == 1); }
        input(1, 0); assert(page == 0 && ring_sub == 0);
        input(1, 0); assert(page == 0 && ring_sub == 2 && logical_page() == 5);
        /* Quick Menu from Custom Now Playing highlights Music (5) & cancels back to Music */
        input(OS2_KEY_MENU, 0); assert(page == 5 && nav_dest_at(cursor) == 5);
        input(OS2_KEY_BACK, 0); assert(page == 0 && ring_sub == 2 && logical_page() == 5);
        /* BACK from Custom Now Playing returns to Custom Home */
        input(OS2_KEY_BACK, 0); assert(page == 0 && ring_sub == 0 && logical_page() == 0);
        /* Open Now Playing directly from Quick Menu */
        input(OS2_KEY_MENU, 0); assert(page == 5 && nav_dest_at(cursor) == 0);
        input(1, 0); assert(nav_dest_at(cursor) == 5);
        input(2, 0); assert(page == 0 && ring_sub == 2 && logical_page() == 5);
        /* DOWN from Now Playing previews Settings directly (NO standalone This Ride page!) */
        input(1, 0); assert(page == 5 && nav_dest_at(cursor) == 4);
        input(OS2_KEY_BACK, 0); assert(page == 0 && ring_sub == 2 && logical_page() == 5);
        input(1, 0); input(2, 0); assert(page == 4 && !depth);
        open_dest(5);
        input(0, 0); assert(page == 0 && ring_sub == 0);
    }
    setup_ring();
    input(0, 0); assert(page == 1);
    link_change(1);
    input(0, 0); assert(page == 1 && pending_cp_ctrl == CP_CTRL_PREV);
    input(1, 0); assert(page == 1 && pending_cp_ctrl == CP_CTRL_NEXT);
    input(2, 0); assert(page == 1 && pending_cp_ctrl == CP_CTRL_SELECT);
    link_change(0);
    input(1, 0); assert(page == 0 && !pending_cp_ctrl);
    /* Automatic Settings preview from Music competes with first frame and urgent overlays. */
    setup_ring(); open_dest(5); input(1, 0); link_change(1);
    assert(ring_menu_open && cp_auto_cand && nav_dest_at(ring_menu_cursor) == 4);
    input(2, 0); assert(page == 4 && !cp_auto_cand && !pending_cp_ctrl);
    setup_ring(); open_dest(5); input(1, 0); router_on_urgent();
    assert(!ring_menu_open && logical_page() == 5);
    setup_ring(); open_dest(5); input(1, 0); input(1, 0);
    assert(ring_menu_open && nav_dest_at(ring_menu_cursor) == 1);
    input(2, 0); assert(page == 1);
    test_ring_default_interactions();
    test_remapped_mid_and_cycle();
    test_fallback_old_menu_for_custom_empty();
    test_same_tick_frame_and_sidebar_candidate();
    test_urgent_preemption_and_reachability();
    printf("OS39_ROUTER_TESTS_PASS (V110 4/5-slot nav, Home-only This Ride toggle, 77 reachability + contention)\n");
    return 0;
}
