/* Host unit test for V20:
 * - V20-01 trip_stats.h (constant power, regen, red-light pause, >3s gap suppression,
 *   short-distance Wh/km suppression, min/max voltage, reset)
 * - V20-02 theme_format.h backward compatibility (old .nbtheme with flags=0/reserved0=0
 *   yields 0 boot frames; new .nbtheme with THFLAG_CUSTOM_BOOT decodes frames & FPS)
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "trip_stats.h"
#include "theme_format.h"

int main(void) {
    /* 1. V20-01 Trip stats: constant speed 36.0 km/h (10 m/s) & constant power 1000 W for 100s */
    trip_reset();
    assert(trip_distance_km10() == -1 && trip_wh_per_km10() == -1);
    for (uint32_t s = 0; s <= 100; s++) {
        trip_tick(1000u + s * 1000u, 1, 1, 360, 1, 1000, 780);
    }
    /* 100s @ 10 m/s = 1000 m = 1.0 km (km10 == 10), 100s @ 1000W = 27.77 Wh (~27777 mWh) */
    assert(g_trip.state == TRIP_ACTIVE);
    assert(g_trip.dist_mm >= 999000u && g_trip.dist_mm <= 1001000u);
    assert(trip_distance_km10() == 10);
    assert(g_trip.max_speed01 == 360 && g_trip.peak_power_w == 1000);
    assert(g_trip.drive_uwh >= 27000u && g_trip.drive_uwh <= 28000u);
    assert(g_trip.regen_uwh == 0u);
    assert(trip_wh_per_km10() >= 270 && trip_wh_per_km10() <= 280);
    assert(g_trip.min_volt_dv == 780 && g_trip.max_volt_dv == 780);

    /* 2. Red-light stop (60s stationary) MUST NOT split the trip */
    trip_tick(102000u, 1, 1, 0, 1, 0, 785);
    assert(g_trip.state == TRIP_PAUSED);
    trip_tick(160000u, 1, 1, 0, 1, 0, 785);
    assert(g_trip.state == TRIP_PAUSED);
    /* Resume riding with regen (-500 W) for 10s */
    for (uint32_t s = 0; s <= 10; s++) {
        trip_tick(161000u + s * 1000u, 1, 1, 180, 1, -500, 795);
    }
    assert(g_trip.state == TRIP_ACTIVE);
    assert(g_trip.regen_uwh > 1000u);
    assert(g_trip.min_volt_dv == 780 && g_trip.max_volt_dv == 795);

    /* 3. Sample gap > 3000ms MUST NOT integrate across gap */
    uint32_t before_dist = g_trip.dist_mm;
    uint32_t before_drive = g_trip.drive_uwh;
    trip_tick(180000u, 1, 1, 360, 1, 2000, 770);
    assert(g_trip.dist_mm == before_dist && g_trip.drive_uwh == before_drive);

    /* 4. Short-distance Wh/km suppression (< 500 m) */
    trip_reset();
    for (uint32_t s = 0; s <= 10; s++) {
        trip_tick(1000u + s * 1000u, 1, 1, 360, 1, 1000, 780);
    }
    assert(g_trip.dist_mm < 500000u && trip_wh_per_km10() == -1);

    /* 5. V20-02 Custom boot animation header backward compatibility */
    /* Old .nbtheme (flags without THFLAG_CUSTOM_BOOT, reserved0 == 0) -> 0 boot frames */
    assert(theme_boot_frame_count(THFLAG_SAFETY_BAR | THFLAG_SHIFT_PAUSE, 0u) == 0u);
    /* New .nbtheme with 45 frames @ 20 FPS (tier 1) */
    uint8_t r0 = (uint8_t)((1u << 6) | 45u);
    assert(theme_boot_frame_count(THFLAG_SAFETY_BAR | THFLAG_CUSTOM_BOOT, r0) == 45u);
    assert(theme_boot_fps_val(r0) == 20u);
    /* Out-of-bounds frame count (>60) rejected safely -> 0 (falls back to built-in intro) */
    assert(theme_boot_frame_count(THFLAG_CUSTOM_BOOT, 63u) == 0u);

    puts("PASS V20 trip_stats & custom boot .nbtheme backward compatibility");
    return 0;
}
