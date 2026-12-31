/* Host unit test for V121 (OS3.9.89) Built-in MiOS Scheme C Dynamic Island Dock & Navigation Order */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define MIOS_DOCK_HOST_TEST 1
#include "router.h"
#include "mios_dock.h"

static void setup_mios(void) {
    reset_all();
    clear_phone_state();
    was_live = 0;
    open_page(0);
    profile.opt[OPT_WALLPAPER] = WALLPAPER_MIOS;
    ring_bar_active = 0;
    mios_dock_active = 1u;
    mios_dock_reset();
}

static void test_nav_order(void) {
    setup_mios();
    /* Default 4-slot order: CarPlay(1) -> Home(0) -> NowPlaying(5) -> Settings(4) */
    assert(nav_count() == 4);
    assert(nav_dest_at(0) == 1 && nav_dest_at(1) == 0 && nav_dest_at(2) == 5 && nav_dest_at(3) == 4);
    assert(nav_slot_of(1) == 0 && nav_slot_of(0) == 1 && nav_slot_of(5) == 2 && nav_slot_of(4) == 3);

    /* Direct UP/DOWN from Home: UP -> CarPlay(1), DOWN -> NowPlaying(5) */
    input(0, 0); assert(page == 1 && logical_page() == 1);
    input(1, 0); assert(page == 0 && logical_page() == 0);
    input(1, 0); assert(page == 0 && ring_sub == 2 && logical_page() == 5);
    /* DOWN from NowPlaying previews Settings in MiOS dock (NEVER page==5!) */
    input(1, 0);
    assert(page == 0 && ring_sub == 2 && ring_menu_open == 1 && nav_dest_at(ring_menu_cursor) == 4);
    input(2, 0);
    assert(page == 4 && ring_menu_open == 0);
    input(OS2_KEY_BACK, 0);
    assert(page == 0 && ring_sub == 0);

    /* Radar-enabled 5-slot order: Radar(2) -> CarPlay(1) -> Home(0) -> NowPlaying(5) -> Settings(4) */
    option_set(ITEM_RADAR_UI, 1);
    assert(nav_count() == 5);
    assert(nav_dest_at(0) == 2 && nav_dest_at(1) == 1 && nav_dest_at(2) == 0 &&
           nav_dest_at(3) == 5 && nav_dest_at(4) == 4);
    assert(nav_slot_of(0) == 2);
    /* Verify CarPlay is still immediately before Home, NowPlaying next, Settings after NowPlaying */
    input(0, 0); assert(logical_page() == 1);
    input(1, 0); assert(logical_page() == 0);
    input(1, 0); assert(logical_page() == 5);
    input(1, 0); assert(ring_menu_open == 1 && nav_dest_at(ring_menu_cursor) == 4);
    input(OS2_KEY_BACK, 0); assert(!ring_menu_open);
    option_set(ITEM_RADAR_UI, 0);
}

static void test_mios_never_enters_page5(void) {
    setup_mios();
    /* MID short opens bottom dock focused on Home (1), NOT page==5 */
    input(2, 0);
    assert(page == 0 && ring_menu_open == 1 && ring_menu_cursor == 1);
    /* UP selects CarPlay (0), DOWN selects Home (1) -> NowPlaying (2) -> Settings (3) */
    input(0, 0); assert(ring_menu_cursor == 0 && nav_dest_at(0) == 1);
    input(1, 0); assert(ring_menu_cursor == 1 && nav_dest_at(1) == 0);
    input(1, 0); assert(ring_menu_cursor == 2 && nav_dest_at(2) == 5);
    input(1, 0); assert(ring_menu_cursor == 3 && nav_dest_at(3) == 4);
    /* MID double closes dock */
    input(OS2_KEY_MENU, 0);
    assert(page == 0 && ring_menu_open == 0);

    /* MID double opens dock (never toggles Star Ring This Ride, never page==5) */
    input(OS2_KEY_MENU, 0);
    assert(page == 0 && ring_sub == 0 && ring_menu_open == 1 && ring_menu_cursor == 1);
    /* Confirm CarPlay via dock */
    input(0, 0); input(2, 0);
    assert(page == 1 && ring_menu_open == 0);
    /* MID short on CarPlay standby opens dock focused on CarPlay (0), NOT page==5 */
    input(2, 0);
    assert(page == 1 && ring_menu_open == 1 && ring_menu_cursor == 0);
    /* Move to NowPlaying (2) and confirm */
    input(1, 0); input(1, 0); input(2, 0);
    assert(page == 0 && ring_sub == 2 && ring_menu_open == 0);
    /* MID double on NowPlaying opens dock focused on Music (2) */
    input(OS2_KEY_MENU, 0);
    assert(page == 0 && ring_sub == 2 && ring_menu_open == 1 && ring_menu_cursor == 2);
    /* Confirm Settings (3) */
    input(1, 0); input(2, 0);
    assert(page == 4 && ring_menu_open == 0);
    /* MID double on Settings opens dock focused on Settings (3), NOT page==5 */
    input(OS2_KEY_MENU, 0);
    assert(page == 4 && ring_menu_open == 1 && ring_menu_cursor == 3);
    input(OS2_KEY_BACK, 0);
    assert(page == 4 && ring_menu_open == 0);

    /* External custom theme (wp=4) STILL uses legacy page==5 Quick Menu */
    open_dest(0);
    profile.opt[OPT_WALLPAPER] = 4u;
    mios_dock_active = 0u;
    input(2, 0);
    assert(page == 5 && ring_menu_open == 0);
}

static void test_dock_anim_and_scheme_c_geometry(void) {
    setup_mios();
    MiosDockGeom g;

    /* Resting Home state: compact 28px slots, white underline under Home(1), mask offscreen */
    mios_dock_tick(1000u, 0u, 1, 1);
    assert(g_mios_dock.open_p == 0u && g_mios_dock.anim_busy == 0u);
    mios_dock_layout(0, g_mios_dock.focus_q8, 4, 1, 1, 256, &g);
    assert(g.bar_w == 112 && g.bar_h == 22 && g.bar_x == 184 && g.bar_y == 248);
    assert(g.mask_y >= 272 && g.bar_solid == 0u && g.hl_is_line == 1u && g.hl_w == 10 && g.hl_h == 2);
    assert(g.lbl_opa == 0u && g.ico_act[1] == 1u && g.ico_act[0] == 0u);

    /* Open dock: 60Hz ticks advance monotonically over 400ms */
    input(2, 0);
    int16_t prev_p = 0;
    int busy_frames = 0;
    for (uint32_t t = 1016u; t <= 1420u; t += 16u) {
        mios_dock_tick(t, 0u, 1, 1);
        assert(g_mios_dock.open_p >= prev_p);
        prev_p = g_mios_dock.open_p;
        if (g_mios_dock.anim_busy) busy_frames++;
    }
    assert(busy_frames >= 23 && g_mios_dock.open_p == 256 && g_mios_dock.anim_busy == 0u);

    /* Fully open Scheme C geometry (4 slots): 96 + 3*34 + 3*6 + 16 = 232px wide, y=238..270 */
    mios_dock_layout(256, g_mios_dock.focus_q8, 4, 1, 1, 256, &g);
    assert(g.bar_w == 232 && g.bar_h == 32 && g.bar_x == 124 && g.bar_y == 238);
    assert(g.mask_y >= 272 && g.bar_solid == 1u && g.hl_is_line == 0u && g.hl_w == 96 && g.hl_h == 26);
    assert(g.lbl_opa == 255u && g.ico_act[1] == 1u);
    for (int i = 0; i < 4; i++) {
        assert(g.ico_x[i] >= 0 && g.ico_x[i] + 18 <= g.bar_w);
    }

    /* Switch left to CarPlay (0): smooth 320ms focus glide */
    input(0, 0);
    int16_t prev_f = g_mios_dock.focus_q8;
    int glide_frames = 0;
    for (uint32_t t = 1500u; t <= 1840u; t += 16u) {
        mios_dock_tick(t, 0u, 1, 1);
        assert(g_mios_dock.focus_q8 <= prev_f);
        prev_f = g_mios_dock.focus_q8;
        if (g_mios_dock.anim_busy) glide_frames++;
    }
    assert(glide_frames >= 18 && g_mios_dock.focus_q8 == 0 && g_mios_dock.anim_busy == 0u);

    /* Idle auto-collapse after 4000ms (with deferred CarPlay auto-enter check) */
    link_change(1);
    assert(cp_auto_cand == 1 && page == 0);
    mios_dock_tick(1840u + MIOS_DOCK_IDLE_MS + 16u, 0u, 1, 1);
    assert(ring_menu_open == 0 && page == 1 && auto_live == 1);

    /* Urgent alert immediately collapses dock */
    setup_mios();
    input(2, 0);
    mios_dock_tick(2000u, 2u, 1, 1); /* OPT_ANIM_FAST=2 snaps open immediately */
    assert(g_mios_dock.open_p == 256 && g_mios_dock.anim_busy == 0u);
    mios_dock_tick(2016u, 2u, 0, 1); /* allow_open=0 (urgent alert) */
    assert(ring_menu_open == 0 && g_mios_dock.open_p == 0);

    /* 5-slot expanded width check: 96 + 4*34 + 4*6 + 16 = 272px, centered x=104..376 */
    option_set(ITEM_RADAR_UI, 1);
    mios_dock_layout(256, 512, 5, 2, 1, 256, &g);
    assert(g.bar_w == 272 && g.bar_x == 104 && g.bar_y == 238 && g.hl_w == 96);
}

static void test_retarget_and_timing(void) {
    for (int fast = 0; fast <= 1; ++fast) {
        unsigned dur = fast ? 240 : 400, glide = fast ? 192 : 320;
        setup_mios();
        input(2, 0);
        mios_dock_tick(1016, fast, 1, 1);
        mios_dock_tick(1000 + dur/4, fast, 1, 1);
        assert(g_mios_dock.open_p == 40);
        mios_dock_tick(1000 + dur/2, fast, 1, 1);
        assert(g_mios_dock.open_p == 128);
        mios_dock_tick(1000 + dur, fast, 1, 1);
        assert(g_mios_dock.open_p == 256);
        input(0, 0);
        mios_dock_tick(1516, fast, 1, 1);
        mios_dock_tick(1500 + glide/2, fast, 1, 1);
        assert(g_mios_dock.focus_q8 == 128);
        input(1, 0);
        mios_dock_tick(1516 + glide/2, fast, 1, 1);
        assert(g_mios_dock.focus_q8 >= 128 && g_mios_dock.focus_q8 < 135);
        mios_dock_tick(2000, fast, 1, 1);
        assert(g_mios_dock.focus_q8 == 256 && !g_mios_dock.anim_busy);
        input(OS2_KEY_BACK, 0);
        mios_dock_tick(2116, fast, 1, 1);
        mios_dock_tick(2100 + dur/2, fast, 1, 1);
        assert(g_mios_dock.open_p == 128);
        mios_dock_tick(2100 + dur, fast, 1, 1);
        assert(!g_mios_dock.open_p && !g_mios_dock.anim_busy);
    }
}

int main(void) {
    test_retarget_and_timing();
    for (int n=4;n<=5;n++) {
        MiosDockGeom g;
        for(int q=0;q<=(n-1)*256;q++) {
            mios_dock_layout(256,q,n,n-3,1,256,&g);
            assert(g.hl_x>=0 && g.hl_x+g.hl_w<=g.bar_w);
            if((q&255)==128) {
                assert(g.hl_w==112 && g.lbl_opa==0);
                assert(g.ico_x[q>>8]>=g.hl_x && g.ico_x[(q>>8)+1]+18<=g.hl_x+g.hl_w);
            }
        }
    }
    for (int i=0; i<=256; ++i) {
        MiosDockGeom g;
        page=0;
        mios_dock_layout(i,256,4,1,0,256,&g);
        assert(g.bar_y >= 190 && g.bar_y+g.bar_h < 224);
        page=1;
        mios_dock_layout(i,0,4,1,0,256,&g);
        assert(g.bar_y >= 207 && g.bar_y+g.bar_h < 243);
    }
    test_nav_order();
    test_mios_never_enters_page5();
    test_dock_anim_and_scheme_c_geometry();
    puts("PASS V121 mios_dock: nav order, no page==5 on MiOS, Scheme C 60FPS accordion & safety guards");
    return 0;
}
