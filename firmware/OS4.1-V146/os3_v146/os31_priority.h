/*
 * ASUKA-OS3.1: Main-Screen Information Priority Arbitration + Compact Nav & Music Capsule State
 *
 * Strict hierarchy (highest -> lowest):
 *   5. OS31_PRI_SYSTEM : OEM safety & mandatory overlays (OTA, Boot Password, OEM Faults)
 *   4. OS31_PRI_HAZARD : High-temp & active Radar collision warnings
 *   3. OS31_PRI_NAV    : Compact turn-by-turn nav (direction + distance; 3s expiry, off-switchable)
 *   2. OS31_PRI_RIDE   : Normal vehicle telemetry
 *   1. OS31_PRI_MUSIC  : Authorized music capsule (3s auto-collapse on track change, yields to Nav/Hazard)
 *   0. OS31_PRI_DECOR  : Decorative wallpaper / ambient
 *
 * - Both Nav and Music can be toggled off independently.
 * - On disconnect, permission revoke, or >3000ms data timeout, stale content is cleared immediately.
 */
#ifndef N3_OS31_PRIORITY_H
#define N3_OS31_PRIORITY_H

#include <stdint.h>

enum {
    OS31_PRI_DECOR  = 0,
    OS31_PRI_MUSIC  = 1,
    OS31_PRI_RIDE   = 2,
    OS31_PRI_NAV    = 3,
    OS31_PRI_HAZARD = 4,
    OS31_PRI_SYSTEM = 5
};

#define OS31_DATA_TTL_MS       3000u
#define OS31_MUSIC_SHOW_MS     3000u

typedef struct {
    uint8_t  nav_enabled;
    uint8_t  music_enabled;
    uint8_t  nav_dir;        /* 0=none, 1=straight, 2=left, 3=right, 4=uturn, 5=arrive */
    uint8_t  music_playing;
    uint16_t nav_dist_m;
    uint8_t  music_capsule_vis;
    uint8_t  active_pri;
    uint32_t nav_last_ms;
    uint32_t music_last_ms;
    uint32_t music_change_ms;
    uint32_t music_track_hash;
} Os31State;

static Os31State g_os31 = { .nav_enabled = 1u, .music_enabled = 1u };

static __attribute__((noinline)) void os31_clear_remote(void) {
    g_os31.nav_dir = 0u;
    g_os31.nav_dist_m = 0u;
    g_os31.music_playing = 0u;
    g_os31.music_capsule_vis = 0u;
}

static __attribute__((unused, noinline)) void os31_feed_nav(uint8_t dir, uint16_t dist_m, uint32_t now_ms) {
    if (!g_os31.nav_enabled || dir > 5u) {
        g_os31.nav_dir = 0u;
        g_os31.nav_dist_m = 0u;
        return;
    }
    g_os31.nav_dir = dir;
    g_os31.nav_dist_m = dist_m;
    g_os31.nav_last_ms = now_ms;
}

static __attribute__((unused, noinline)) void os31_feed_music(uint8_t playing, uint32_t track_hash, uint32_t now_ms) {
    if (!g_os31.music_enabled) {
        g_os31.music_playing = 0u;
        g_os31.music_capsule_vis = 0u;
        return;
    }
    if (playing && track_hash != g_os31.music_track_hash) {
        g_os31.music_track_hash = track_hash;
        g_os31.music_change_ms = now_ms;
        g_os31.music_capsule_vis = 1u;
    }
    g_os31.music_playing = playing ? 1u : 0u;
    g_os31.music_last_ms = now_ms;
    if (!playing) g_os31.music_capsule_vis = 0u;
}

static __attribute__((noinline)) uint8_t os31_arbitrate(
    uint32_t now_ms, int link_ok, int sys_mandatory, int hazard_active)
{
    if (!link_ok) {
        os31_clear_remote();
    } else {
        if (!g_os31.nav_enabled || (g_os31.nav_dir && (now_ms - g_os31.nav_last_ms) > OS31_DATA_TTL_MS)) {
            g_os31.nav_dir = 0u;
            g_os31.nav_dist_m = 0u;
        }
        if (!g_os31.music_enabled || (g_os31.music_playing && (now_ms - g_os31.music_last_ms) > OS31_DATA_TTL_MS)) {
            g_os31.music_playing = 0u;
            g_os31.music_capsule_vis = 0u;
        }
        if (g_os31.music_capsule_vis && (now_ms - g_os31.music_change_ms) >= OS31_MUSIC_SHOW_MS) {
            g_os31.music_capsule_vis = 0u;
        }
    }

    if (sys_mandatory) {
        g_os31.music_capsule_vis = 0u;
        g_os31.active_pri = OS31_PRI_SYSTEM;
    } else if (hazard_active) {
        g_os31.music_capsule_vis = 0u;
        g_os31.active_pri = OS31_PRI_HAZARD;
    } else if (g_os31.nav_dir > 0u) {
        g_os31.music_capsule_vis = 0u; /* Music yields to active turn-by-turn nav */
        g_os31.active_pri = OS31_PRI_NAV;
    } else if (g_os31.music_capsule_vis) {
        g_os31.active_pri = OS31_PRI_MUSIC;
    } else {
        g_os31.active_pri = OS31_PRI_RIDE;
    }
    return g_os31.active_pri;
}

#endif /* N3_OS31_PRIORITY_H */
