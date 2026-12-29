/* Host unit test for OS3.9 M3 Trip Statistics (All PDF Page 8 & Page 11 assertions) */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include "trip_stats.h"

static void test_sampling_invariance(void) {
    /* 36 km/h, 1 kW, 100s at 10 / 16 / 20 / 100 / 1000 ms -> ALL 27.8 Wh/km (278) */
    const uint32_t periods[] = { 10u, 16u, 20u, 100u, 1000u };
    for (unsigned p = 0; p < 5u; p++) {
        uint32_t dt = periods[p];
        trip_reset();
        uint32_t t = 1000u;
        for (uint32_t el = 0; el <= 100000u; el += dt) {
            trip_tick(t + el, 1, 1, 360, 1, 1000, 780);
        }
        int32_t wh10 = 0, spd01 = 0;
        assert(trip_net_wh_per_km10(&wh10) == 1);
        assert(wh10 == 278);
        assert(trip_elapsed_avg_speed01(&spd01) == 1);
        assert(spd01 == 360);
    }
}

static void test_stop_60s_avg_speed(void) {
    /* 1 km in 100s + 60s stop -> 1 km / 160s = 22.5 km/h (225) */
    trip_reset();
    for (uint32_t s = 0; s <= 100u; s++) {
        trip_tick(1000u + s * 1000u, 1, 1, 360, 1, 1000, 780);
    }
    trip_tick(101000u, 1, 1, 0, 1, 0, 780); /* stop begins at t=101s */
    for (uint32_t s = 1; s <= 60u; s++) {
        trip_tick(101000u + s * 1000u, 1, 1, 0, 1, 0, 780);
    }
    int32_t spd01 = 0;
    assert(trip_elapsed_avg_speed01(&spd01) == 1);
    assert(spd01 == 225);
    /* Legacy trip_minutes still counts active riding time only (100s -> 1 min) */
    assert(trip_minutes() == 1);
}

static void test_120km_no_overflow(void) {
    /* 36 km/h for 120 km (12,000 s) -> 36.0 km/h (360) */
    trip_reset();
    for (uint32_t s = 0; s <= 12000u; s++) {
        trip_tick(1000u + s * 1000u, 1, 1, 360, 1, 1000, 780);
    }
    int32_t spd01 = 0, wh10 = 0;
    assert(trip_elapsed_avg_speed01(&spd01) == 1 && spd01 == 360);
    assert(trip_net_wh_per_km10(&wh10) == 1 && wh10 == 278);
    assert(g_trip.bucket_count == TRIP_BUCKET_COUNT);
}

static void test_12_3kmh_remainder(void) {
    /* 12.3 km/h for 100s at 10ms -> ~341,667 mm */
    trip_reset();
    for (uint32_t ms = 0; ms <= 100000u; ms += 10u) {
        trip_tick(1000u + ms, 1, 1, 123, 1, 300, 780);
    }
    assert(g_trip.dist_mm >= 341666u && g_trip.dist_mm <= 341668u);
}

static void test_missing_power_vs_regen(void) {
    /* 1 km with missing power -> unavailable (0), avg speed still valid! */
    trip_reset();
    for (uint32_t s = 0; s <= 100u; s++) {
        trip_tick(1000u + s * 1000u, 1, 1, 360, 0, 0, 780);
    }
    int32_t wh10 = 999, spd01 = 0;
    assert(trip_net_wh_per_km10(&wh10) == 0);
    assert(trip_elapsed_avg_speed01(&spd01) == 1 && spd01 == 360);

    /* 1 km with pure regen -500 W -> -13.9 Wh/km (-139) */
    trip_reset();
    for (uint32_t s = 0; s <= 100u; s++) {
        trip_tick(1000u + s * 1000u, 1, 1, 360, 1, -500, 780);
    }
    assert(trip_net_wh_per_km10(&wh10) == 1 && wh10 == -139);
}

static void test_invalid_speed_breaks_integration(void) {
    /* 1s invalid speed in middle must NOT integrate 20m across invalid gap */
    trip_reset();
    trip_tick(1000u, 1, 1, 360, 1, 1000, 780);
    trip_tick(2000u, 1, 1, 360, 1, 1000, 780); /* +10 m */
    assert(g_trip.dist_mm == 10000u);
    trip_tick(3000u, 1, 0, 360, 1, 1000, 780); /* invalid speed -> break */
    trip_tick(4000u, 1, 1, 360, 1, 1000, 780); /* re-establish baseline, NO distance added */
    assert(g_trip.dist_mm == 10000u);
    trip_tick(5000u, 1, 1, 360, 1, 1000, 780); /* +10 m -> 20 m total */
    assert(g_trip.dist_mm == 20000u);
}

static void test_boundaries_499_500m_and_299_300s_and_poweroff_and_wrap(void) {
    /* 499m vs 500m threshold */
    trip_reset();
    trip_tick(1000u, 1, 1, 360, 1, 1000, 780);
    for (uint32_t i = 1; i <= 49u; i++) {
        trip_tick(1000u + i * 1000u, 1, 1, 360, 1, 1000, 780); /* 490 m */
    }
    trip_tick(50900u, 1, 1, 360, 1, 1000, 780); /* 499 m */
    int32_t wh10 = 0;
    assert(g_trip.dist_mm == 499000u && trip_net_wh_per_km10(&wh10) == 0);
    trip_tick(51000u, 1, 1, 360, 1, 1000, 780); /* 500 m */
    assert(g_trip.dist_mm == 500000u && trip_net_wh_per_km10(&wh10) == 1 && wh10 == 278);

    /* 299s pause continues trip; 300s pause rolls back and seals BEFORE starting new trip */
    trip_tick(52000u, 1, 1, 0, 1, 0, 780); /* enter PAUSED at 52000 */
    assert(g_trip.state == TRIP_PAUSED);
    trip_tick(52000u + 299000u, 1, 1, 0, 1, 0, 780); /* 299s -> still paused */
    assert(g_trip.state == TRIP_PAUSED);
    /* Exactly 300s AND moving -> MUST seal old trip first and start NEW trip */
    trip_tick(52000u + 300000u, 1, 1, 360, 1, 1000, 780);
    assert(g_trip.state == TRIP_ACTIVE && g_trip.dist_mm == 0u);

    /* Power-off immediately seals trip; next movement starts fresh */
    trip_tick(353000u, 1, 1, 360, 1, 1000, 780);
    assert(g_trip.dist_mm == 10000u);
    trip_tick(354000u, 0, 1, 0, 0, 0, -1); /* power off */
    assert(g_trip.state == TRIP_SEALED && g_trip.dist_mm == 10000u);
    trip_tick(355000u, 1, 1, 360, 1, 1000, 780); /* power on + moving -> new trip */
    assert(g_trip.state == TRIP_ACTIVE && g_trip.dist_mm == 0u);

    /* uint32_t wraparound around 0xFFFFFFFF */
    trip_reset();
    uint32_t t0 = 0xFFFFF000u;
    for (uint32_t s = 0; s <= 100u; s++) {
        trip_tick(t0 + s * 1000u, 1, 1, 360, 1, 1000, 780);
    }
    int32_t spd01 = 0;
    assert(trip_net_wh_per_km10(&wh10) == 1 && wh10 == 278);
    assert(trip_elapsed_avg_speed01(&spd01) == 1 && spd01 == 360);
}

static void test_stop_snapshot(void) {
    for (int poweroff=0; poweroff<=1; ++poweroff) {
        trip_reset();
        for (unsigned i=0; i<=60; ++i) trip_tick(i*1000,1,1,360,1,1000,780);
        trip_tick(61000,1,1,0,1,0,780);
        for (unsigned i=62; i<=300; ++i) trip_tick(i*1000,1,i<120,0,i<90,-100,780);
        assert(g_trip.bucket_count==2);
        trip_tick(361000,!poweroff,1,0,0,0,780);
        assert(g_trip.state==TRIP_SEALED && g_trip.elapsed_ms==61000);
        assert(g_trip.dist_mm==605000 && g_trip.bucket_count==0);
        assert(g_trip.spd_valid_ms==61000 && g_trip.pwr_valid_ms==61000);
        assert(!g_trip.regen_uwh && g_trip.net_energy_num2==121000000);
        assert(trip_wh_per_km10()==278);
    }
}
int main(void) {
    test_stop_snapshot();
    test_sampling_invariance();
    test_stop_60s_avg_speed();
    test_120km_no_overflow();
    test_12_3kmh_remainder();
    test_missing_power_vs_regen();
    test_invalid_speed_breaks_integration();
    test_boundaries_499_500m_and_299_300s_and_poweroff_and_wrap();
    printf("OS39_TRIP_TESTS_PASS (all Page 8 & boundary assertions)\n");
    return 0;
}
