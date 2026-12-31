/* Host unit test for V112 (OS3.9.80) Built-in MiOS Light Field motion layer & routing */
#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define N3_THEME_HOST_TEST 1
#define ASUKA_OS3_HOST_TEST 1

#include "router.h"
#include "theme_engine.h"

int main(void) {
    /* 1. Default wallpaper is built-in MiOS (ID=1), 6 picker options (MiOS/Black/Ring/A/B/C) */
    reset_all();
    assert(profile.opt[OPT_WALLPAPER] == WALLPAPER_MIOS);
    assert(item_limits[12] == 6);
    assert(option_get(12) == 0);
    option_set(12, 2); /* Star Ring */
    assert(profile.opt[OPT_WALLPAPER] == 3u);
    option_set(12, 0); /* MiOS */
    assert(profile.opt[OPT_WALLPAPER] == WALLPAPER_MIOS);

    /* 2. 1.15s Slow Graceful Staged Entry Choreography across all 6 zones */
    mios_fx_reset();
    mios_fx_trigger_enter(1000u, 0u);
    assert(g_mios_fx.enter_active == 1u && g_mios_fx.enter_dur == 1150u);
    mios_fx_tick(1250u, 16u, 0u, 4, 0, 0);
    assert(g_mios_fx.any_active == 1u);

    /* Center (idx 6) & Wings already gliding at t=+266ms while Top Bar (idx 14) hasn't started (del ~345ms) */
    ThemeResolvedState st_ctr = { 1u, 255u, 0u, 240, 107, 47u, 0u };
    ThemeResolvedState st_lft = { 1u, 255u, 0u, 32,  108, 110u, 0u };
    ThemeResolvedState st_rgt = { 1u, 255u, 0u, 388, 107, 65u, 0u };
    ThemeResolvedState st_top = { 1u, 255u, 0u, 36,   14, 134u, 0u };
    mios_fx_apply(6u,  &st_ctr, 1250u, 0u);
    mios_fx_apply(11u, &st_lft, 1250u, 0u);
    mios_fx_apply(8u,  &st_rgt, 1250u, 0u);
    mios_fx_apply(14u, &st_top, 1250u, 0u);
    assert(st_ctr.opa > 0u && st_ctr.opa < 255u && st_ctr.y >= 107);
    assert(st_lft.x < 32 && st_rgt.x > 388); /* Wings slide inward symmetrically */
    assert(st_top.opa == 0u);                /* Top bar staggered after center/wings */

    /* After 1150ms, staged entry completes cleanly at exact rest coordinates */
    mios_fx_tick(2200u, 16u, 0u, 4, 0, 0);
    assert(g_mios_fx.enter_active == 0u && g_mios_fx.any_active == 2u);
    mios_fx_tick(2216u,16u,0u,4,0,0);
    assert(!g_mios_fx.any_active);
    ThemeResolvedState st_done = { 1u, 255u, 0u, 32, 108, 110u, 0u };
    mios_fx_apply(11u, &st_done, 2200u, 0u);
    assert(st_done.x == 32 && st_done.y == 108 && st_done.opa == 255u);

    /* 3. OPT_ANIM_FAST=2 (OFF) snaps immediately with zero animation */
    mios_fx_trigger_enter(2000u, 2u);
    assert(g_mios_fx.enter_active == 0u);

    /* 4. P <-> Drive Gear bidirectional slide & fade + gear glow crossfade */
    mios_fx_tick(2100u, 16u, 0u, 6, 1, 0); /* Enter P */
    assert(g_mios_fx.park_active == 1u && g_mios_fx.park_dir == 1);
    assert(g_mios_fx.shift_active == 1u);
    ThemeResolvedState st_status = { 1u, 255u, 0u, 219, 14, 152u, 0u };
    ThemeResolvedState st_glow   = { 1u, 235u, 0u, 114, 145, 6u, 0u };
    mios_fx_apply(21u, &st_status, 2160u, 0u);
    mios_fx_apply(0u,  &st_glow,   2160u, 0u);
    assert(st_status.y > 14 && st_status.opa < 255u);
    assert(st_glow.opa > 0u && st_glow.opa < 235u);
    mios_fx_tick(2590u, 16u, 0u, 6, 1, 0);
    assert(g_mios_fx.park_active == 0u && g_mios_fx.shift_active == 0u);

    /* Exit P -> SPORT (direction reverses to -1) */
    mios_fx_tick(2595u, 16u, 0u, 5, 0, 0);
    assert(g_mios_fx.park_active == 1u && g_mios_fx.park_dir == -1);

    /* 5. High-power / Nitrogen gold dot-matrix smooth fade envelope */
    assert(g_mios_fx.dot_env == 0u);
    for (int k = 0; k < 10; k++) mios_fx_tick(2600u + (uint32_t)k * 16u, 16u, 0u, 5, 0, 1);
    assert(g_mios_fx.dot_env > 100u && g_mios_fx.dot_env < 255u);
    ThemeResolvedState st_dot = { 0u, 255u, 0u, 13, 36, 7u, 0u };
    mios_fx_apply(1u, &st_dot, 2750u, 0u);
    assert(st_dot.vis == 1u && st_dot.opa > 0u && st_dot.opa < 255u);
    for (int k = 0; k < 25; k++) mios_fx_tick(2800u + (uint32_t)k * 16u, 16u, 0u, 5, 0, 1);
    assert(g_mios_fx.dot_env == 255u);
    for (int k = 0; k < 30; k++) mios_fx_tick(3400u + (uint32_t)k * 16u, 16u, 0u, 5, 0, 0);
    assert(g_mios_fx.dot_env == 0u);

    /* A shift must travel monotonically outward, hide on completion,
     * and follow the validated parking signal even in D. */
    mios_fx_tick(4000,16,0,4,1,0);
    assert(g_mios_fx.last_park==1);
    int last=176;
    for(unsigned t=4000;t<=4432;t+=16){
        mios_fx_tick(t,16,0,4,1,0);
        ThemeResolvedState wing={1,255,0,175,59,32,0};
        mios_fx_apply(40,&wing,t,0);
        assert(wing.vis && wing.x<=last && wing.x>=45);
        last=wing.x;
    }
    mios_fx_tick(4480,16,0,4,1,0);
    ThemeResolvedState wing={1,255,0,175,59,32,0};
    mios_fx_apply(40,&wing,4480,0);
    assert(!wing.vis);
    mios_fx_tick(4500,16,2,5,0,1);
    assert(!g_mios_fx.shift_active && !g_mios_fx.park_active && g_mios_fx.dot_env==255);
    puts("PASS V114 mios_fx: builtin slot, 1.15s slow entry, P<->gear slide/fade, gold dot envelope");
    return 0;
}
