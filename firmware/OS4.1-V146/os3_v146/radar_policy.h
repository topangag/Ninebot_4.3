/*
 * ASUKA-OS3-V19 (V19-01): Radar Warning Policy & Stabilization
 *
 * - Separates RADAR_LINK_OFFLINE from RADAR_LINK_ONLINE_CLEAR (never displays
 *   "rear safe" when offline; revokes stale targets immediately on timeout).
 * - Per-side entry confirmation (160ms for level 1; instant for urgent level 2
 *   or fast closing >=15 km/h or <6m) prevents single-frame noise flashes.
 * - Per-side release hold (450ms) prevents flicker on continuous same-side targets.
 * - Preserves independent left/right direction and respects manual page override.
 */
#ifndef N3_RADAR_POLICY_H
#define N3_RADAR_POLICY_H

#include <stdint.h>

enum {
    RADAR_LINK_OFFLINE      = 0,
    RADAR_LINK_ONLINE_CLEAR = 1,
    RADAR_LINK_ONLINE_ALERT = 2
};

enum {
    RADAR_MODE_EDGE  = 0, /* Existing edge light strips (default) */
    RADAR_MODE_BADGE = 1, /* Compact hint mode */
    RADAR_MODE_FULL  = 2  /* Existing full-screen radar page */
};

#define RADAR_CONFIRM_MS 160u
#define RADAR_HOLD_MS    450u

typedef struct {
    uint8_t  confirmed;
    uint8_t  pending;
    uint32_t pending_since;
    uint32_t last_seen_ms;
} RadarSideState;

typedef struct {
    RadarSideState side[2]; /* 0 = left, 1 = right */
    uint8_t  link_state;
    uint8_t  display_mode;
    uint32_t offline_revocations;
    uint32_t flicker_suppressed;
} RadarPolicyState;

#ifdef ASUKA_RT_HEAP
#define g_radar_pol_p ((RadarPolicyState *)g_rt[RT_radar_pol])
#define g_radar_pol (*g_radar_pol_p)
#else
static RadarPolicyState g_radar_pol;
#endif

static __attribute__((noinline)) int radar_side_step(
    RadarSideState *s, int raw_lvl, int dist_m, int spd_kmh, uint32_t now_ms)
{
    if (raw_lvl > 2) raw_lvl = 2;
    if (raw_lvl < 0) raw_lvl = 0;

    if (raw_lvl > 0) {
        s->last_seen_ms = now_ms;
        int urgent = (raw_lvl >= 2) || (spd_kmh >= 15) || (dist_m > 0 && dist_m < 6);
        if (s->confirmed > 0 || urgent) {
            s->confirmed = (uint8_t)raw_lvl;
            s->pending = 0u;
        } else {
            if (s->pending != (uint8_t)raw_lvl) {
                s->pending = (uint8_t)raw_lvl;
                s->pending_since = now_ms;
            } else if ((now_ms - s->pending_since) >= RADAR_CONFIRM_MS) {
                s->confirmed = (uint8_t)raw_lvl;
                s->pending = 0u;
            }
        }
    } else {
        if (s->pending) {
            s->pending = 0u;
            g_radar_pol.flicker_suppressed++;
        }
        if (s->confirmed > 0) {
            if ((now_ms - s->last_seen_ms) >= RADAR_HOLD_MS) {
                s->confirmed = 0u;
            } else {
                g_radar_pol.flicker_suppressed++;
            }
        }
    }
    return (int)s->confirmed;
}

static __attribute__((noinline)) void radar_policy_update(
    int online, int raw_l, int raw_r, int l_m, int r_m,
    int l_spd, int r_spd, uint32_t now_ms, int *out_l, int *out_r)
{
    RadarPolicyState *rp = &g_radar_pol;
    if (!online) {
        if (rp->side[0].confirmed || rp->side[1].confirmed) {
            rp->offline_revocations++;
        }
        rp->side[0].confirmed = rp->side[0].pending = 0u;
        rp->side[1].confirmed = rp->side[1].pending = 0u;
        rp->link_state = RADAR_LINK_OFFLINE;
        *out_l = 0;
        *out_r = 0;
        return;
    }
    int cl = radar_side_step(&rp->side[0], raw_l, l_m, l_spd, now_ms);
    int cr = radar_side_step(&rp->side[1], raw_r, r_m, r_spd, now_ms);
    rp->link_state = (cl || cr) ? RADAR_LINK_ONLINE_ALERT : RADAR_LINK_ONLINE_CLEAR;
    *out_l = cl;
    *out_r = cr;
}

#endif /* N3_RADAR_POLICY_H */
