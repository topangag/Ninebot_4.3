/* Host unit test for V19 synergy modules:
 * - V19-01 radar_policy.h (confirm, anti-flicker hold, immediate offline revocation, L/R separation)
 * - V19-02 fps_governor.h (congestion step-down, calm recovery, telemetry fallback, manual fixed lock)
 * - V19-03 day_night.h (headlight/clock validation, 8s anti-tunnel hysteresis, invalid hold, manual lock)
 * - V19-04 key_dedup.h (180ms bounce dedup, clean teardown on exit/disconnect/OTA)
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "radar_policy.h"
#include "fps_governor.h"
#include "day_night.h"
#include "key_dedup.h"

int main(void) {
    /* 1. V19-01 Radar warning stabilization */
    int ol = -1, or_ = -1;
    /* Offline -> never reports clear/safe */
    radar_policy_update(0, 2, 1, 5, 10, 20, 10, 1000, &ol, &or_);
    assert(ol == 0 && or_ == 0 && g_radar_pol.link_state == RADAR_LINK_OFFLINE);
    /* Single-frame level-1 noise rejected (<160ms) */
    radar_policy_update(1, 1, 0, 14, 20, 5, 0, 1100, &ol, &or_);
    assert(ol == 0 && or_ == 0 && g_radar_pol.link_state == RADAR_LINK_ONLINE_CLEAR);
    radar_policy_update(1, 0, 0, 20, 20, 0, 0, 1180, &ol, &or_);
    assert(ol == 0 && g_radar_pol.flicker_suppressed >= 1);
    /* Sustained level-1 confirmed after 160ms; brief drop held for 450ms */
    radar_policy_update(1, 1, 0, 12, 20, 6, 0, 2000, &ol, &or_);
    assert(ol == 0);
    radar_policy_update(1, 1, 0, 12, 20, 6, 0, 2160, &ol, &or_);
    assert(ol == 1 && or_ == 0 && g_radar_pol.link_state == RADAR_LINK_ONLINE_ALERT);
    radar_policy_update(1, 0, 0, 20, 20, 0, 0, 2400, &ol, &or_);
    assert(ol == 1); /* anti-flicker hold active */
    radar_policy_update(1, 0, 0, 20, 20, 0, 0, 2620, &ol, &or_);
    assert(ol == 0 && g_radar_pol.link_state == RADAR_LINK_ONLINE_CLEAR);
    /* Urgent right-side target confirms immediately & revokes immediately on disconnect */
    radar_policy_update(1, 0, 2, 20, 4, 0, 18, 3000, &ol, &or_);
    assert(ol == 0 && or_ == 2);
    radar_policy_update(0, 0, 2, 20, 4, 0, 18, 3100, &ol, &or_);
    assert(ol == 0 && or_ == 0 && g_radar_pol.link_state == RADAR_LINK_OFFLINE && g_radar_pol.offline_revocations == 1);

    /* 2. V19-02 Adaptive FPS governor */
    assert(fps_gov_effective(60, 0) == 60);
    assert(fps_gov_effective(60, 1) == 15); /* static screen conservative 15 FPS */
    assert(fps_gov_effective(30, 0) == 30); /* respects CarWithin cap */
    /* 3 consecutive congestion windows step down 60 -> 45 */
    for (uint32_t t = 1000; t <= 2500; t += 500) fps_gov_tick(t, 25, 0, 1, 0);
    assert(fps_gov_effective(60, 0) == 45 && g_fps_gov.steps_down == 1);
    /* 8 consecutive calm windows recover 45 -> 60 */
    for (uint32_t t = 3000; t <= 7000; t += 500) fps_gov_tick(t, 8, 0, 1, 0);
    assert(fps_gov_effective(60, 0) == 60 && g_fps_gov.steps_up == 1);
    /* Telemetry interruption falls back to conservative 30 FPS */
    fps_gov_tick(7500, 8, 0, 0, 0);
    assert(fps_gov_effective(60, 0) == 30 && g_fps_gov.telemetry_fallbacks == 1);
    /* One-key fixed fallback is NEVER overridden by adaptive congestion */
    fps_gov_set_fixed(30);
    for (uint32_t t = 8000; t <= 12000; t += 500) fps_gov_tick(t, 40, 2, 1, 0);
    assert(fps_gov_effective(60, 0) == 30);

    /* 3. V19-03 Day/Night theme adaptation */
    /* Noon UTC+8 (12:00 -> ts_sec = 4*3600 = 14400) with lamps off: must wait 8000ms */
    assert(day_night_update(0, 0, 0, 14400u, 1000) == 1);
    assert(day_night_update(0, 0, 0, 14400u, 8999) == 1);
    assert(day_night_update(0, 0, 0, 14400u, 9000) == 0); /* switched to Day */
    /* Short 5s tunnel (headlights on) MUST NOT flip to Night */
    assert(day_night_update(1, 0, 1, 14400u, 10000) == 0);
    assert(day_night_update(1, 0, 1, 14400u, 15000) == 0);
    assert(day_night_update(0, 0, 0, 14400u, 15500) == 0);
    /* Invalid lamps (-1) + invalid clock (0) holds current Day state */
    assert(day_night_update(-1, -1, -1, 0u, 30000) == 0);
    /* Manual lock overrides immediately */
    g_dn.lock_mode = DN_LOCK_NIGHT;
    assert(day_night_update(0, 0, 0, 14400u, 31000) == 1);

    /* 4. V19-04 Dual-endpoint handlebar key dedup & teardown */
    int pending = 3;
    assert(key_dedup_allow(1, 0, 1000) == 1);
    assert(key_dedup_allow(1, 0, 1100) == 0 && g_key_dedup.dedup_dropped == 1); /* <180ms duplicate */
    assert(key_dedup_allow(2, 1, 1120) == 1); /* distinct key allowed immediately */
    assert(key_dedup_allow(2, 1, 1310) == 1); /* >=180ms repeat allowed */
    key_dedup_clear(&pending);
    assert(pending == 0 && g_key_dedup.stale_cleared == 1 && g_key_dedup.armed == 0);

    puts("PASS V19 synergy: radar policy, adaptive FPS, day/night hysteresis, key dedup");
    return 0;
}
