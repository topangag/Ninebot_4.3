#pragma once
static __attribute__((noinline)) void ring_anim_reset(void) {
    ha_reset();
    ring_anim_active = 0;
    ring_cache_reset();
}

static __attribute__((noinline)) void ring_anim_tick(uint32_t now) {
    /* Re-evaluate immediately on input or reversal. Avoid intermediate layout
       writes between visible refreshes without gating telemetry or alerts. */
    /* Only sample an unchanged in-flight destination when dispatch is due.
       Inputs, reversals, alerts and the initial pose must never wait. */
    int was_morph = g_ha.mus_active;
    if (ring_bar_active && !g_key_this_tick && !critical_hot && !g_toast_active && !g_ota_visible &&
        g_ha.mus_target == (ring_sub == 2) && g_ha.sb_target == ring_menu_open &&
        g_ha.sub_target == (ring_sub == 1) &&
        (was_morph ? motion_wait(&morph_clock, now) : (ring_anim_active && hud_live && motion_wait(&ui_clock, now))))
        return;

    int has_right = (ring_sub == 1 && g_os39_feat.trip_cards) ||
                    (ring_sub == 0 && g_os39_feat.meta_cards && (os39_meta_nav_visible() || os39_meta_music_visible()));
    int active_row = ring_menu_open ? ring_menu_cursor : nav_slot_of(logical_page());
    ha_tick(now, (uint8_t)profile.opt[OPT_ANIM_FAST], ring_bar_active, ring_menu_open,
            ring_sub, active_row, has_right, g_ota_visible);
    /* Once the panorama is visible, keep only the live dock speed. */
    if(g_ha.mus_p>512)g_ha.ring_opa=0;
    ring_dx = (int16_t)(g_ha.dx - ((56 * g_ha.mus_p) >> 10));
    /* V113: On Now Playing (mus_p > 512), keep page stationary when Quick Menu sidebar opens
     * so the floating sidebar overlays cleanly without shifting the Now Playing canvas right. */
    ring_mus_sh = (int16_t)((g_ha.mus_p > 512) ? -19 : ((118 * g_ha.sb_p) >> 10));
    ring_anim_active = g_ha.any_active;
    morph_render=was_morph || g_ha.mus_active;
    if(morph_render)motion_commit(&morph_clock,now,!was_morph || g_key_this_tick);
}

