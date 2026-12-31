/*
 * ASUKA-OS3-V19 (V19-03): Day/Night Theme Adaptation with Anti-Tunnel Hysteresis
 *
 * - Validates vehicle headlight signals (low beam / high beam / position lamp) and
 *   vehicle clock (N3_PROP_TIMESTAMP).
 * - Requires 8000ms sustained change before switching so tunnels, brief headlight
 *   flashes, or transient clock jumps never cause rapid flickering.
 * - Holds current readable state when both light and time sources are invalid.
 * - Supports manual lock (Auto / Force Day / Force Night); never modifies stock
 *   backlight PWM control or safety alarm visibility.
 */
#ifndef N3_DAY_NIGHT_H
#define N3_DAY_NIGHT_H

#include <stdint.h>

enum {
    DN_LOCK_AUTO  = 0,
    DN_LOCK_DAY   = 1,
    DN_LOCK_NIGHT = 2
};

#define DN_SWITCH_DELAY_MS 8000u

typedef struct {
    uint8_t  is_night;       /* 0 = Day palette, 1 = Night palette (default 1 = existing dark) */
    uint8_t  lock_mode;      /* DN_LOCK_AUTO / DAY / NIGHT */
    uint8_t  pending_night;
    uint8_t  pending_active;
    uint32_t pending_since;
    uint32_t switch_count;
} DayNightState;

static DayNightState g_dn = { .is_night = 1u };

static __attribute__((noinline)) int day_night_update(
    int low_beam, int high_beam, int pos_lamp, uint32_t ts_sec, uint32_t now_ms)
{
    if (g_dn.lock_mode == DN_LOCK_DAY) {
        g_dn.pending_active = 0u;
        if (g_dn.is_night) { g_dn.is_night = 0u; g_dn.switch_count++; }
        return 0;
    }
    if (g_dn.lock_mode == DN_LOCK_NIGHT) {
        g_dn.pending_active = 0u;
        if (!g_dn.is_night) { g_dn.is_night = 1u; g_dn.switch_count++; }
        return 1;
    }

    int target = (int)g_dn.is_night; /* Hold current readable state if sources invalid */
    int lamp_valid = (low_beam >= 0) || (high_beam >= 0) || (pos_lamp >= 0);
    int lamp_on = (low_beam > 0) || (high_beam > 0) || (pos_lamp > 0);
    int ts_valid = (ts_sec != 0u && ts_sec != 0xFFFFFFFFu);

    if (lamp_on) {
        target = 1;
    } else if (ts_valid) {
        uint32_t hr = ((ts_sec + 28800u) % 86400u) / 3600u;
        if (hr < 6u || hr >= 19u) target = 1;
        else if (hr >= 7u && hr <= 17u) target = 0;
        /* Hours 6 and 18 act as twilight hysteresis: keep current state */
    } else if (lamp_valid) {
        target = 0;
    }

    if (target == (int)g_dn.is_night) {
        g_dn.pending_active = 0u;
        return (int)g_dn.is_night;
    }
    if (!g_dn.pending_active || g_dn.pending_night != (uint8_t)target) {
        g_dn.pending_active = 1u;
        g_dn.pending_night = (uint8_t)target;
        g_dn.pending_since = now_ms;
    } else if ((now_ms - g_dn.pending_since) >= DN_SWITCH_DELAY_MS) {
        g_dn.is_night = (uint8_t)target;
        g_dn.pending_active = 0u;
        g_dn.switch_count++;
    }
    return (int)g_dn.is_night;
}

#endif /* N3_DAY_NIGHT_H */
