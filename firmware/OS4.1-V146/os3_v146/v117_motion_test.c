/* Host unit test for Asuka OS3.9.85 (V117) Built-in MiOS Wing-B Motion Engine */
#define MIOS_MOTION_HOST_TEST 1
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "mios_motion.h"

static void test_decode_and_status(void) {
    /* gyro_status: 0 or 255 OK; 1..254 blocked. imu_status: 0 or 0xFFFF OK; 1..4 blocked. */
    assert(mios_mot_status_ok(0, 0) == 1);
    assert(mios_mot_status_ok(255, 0xFFFF) == 1);
    assert(mios_mot_status_ok(0, 0xFFFF) == 1);
    assert(mios_mot_status_ok(255, 0) == 1);
    assert(mios_mot_status_ok(1, 0) == 0);
    assert(mios_mot_status_ok(128, 0) == 0);
    assert(mios_mot_status_ok(254, 0) == 0);
    assert(mios_mot_status_ok(0, 1) == 0);
    assert(mios_mot_status_ok(0, 4) == 0);
    assert(mios_mot_status_ok(255, 0xFFFE) == 0);

    /* vehicle_accel: signed int8_t in 0.1 m/s^2, valid [-120..+120] */
    int32_t mg = 0;
    assert(mios_mot_decode_accel_mg(0, &mg) == 1 && mg == 0);
    assert(mios_mot_decode_accel_mg(45, &mg) == 1 && mg == 459);
    assert(mios_mot_decode_accel_mg(256 - 46, &mg) == 1 && mg == -469);
    assert(mios_mot_decode_accel_mg(118, &mg) == 1 && mg == 1203);
    assert(mios_mot_decode_accel_mg(256 - 118, &mg) == 1 && mg == -1203);
    assert(mios_mot_decode_accel_mg(-1, &mg) == 0);
    assert(mios_mot_decode_accel_mg(256, &mg) == 0);
    assert(mios_mot_decode_accel_mg(0x7F, &mg) == 0);
    assert(mios_mot_decode_accel_mg(0x80, &mg) == 0);
    assert(mios_mot_decode_accel_mg(121, &mg) == 0);
    assert(mios_mot_decode_accel_mg(256 - 121, &mg) == 0);

    /* gyro_roll: signed int8_t degrees, valid [-90..+90] */
    int32_t q8 = 0;
    assert(mios_mot_decode_roll_q8(0, &q8) == 1 && q8 == 0);
    assert(mios_mot_decode_roll_q8(28, &q8) == 1 && q8 == (28 << 8));
    assert(mios_mot_decode_roll_q8(256 - 35, &q8) == 1 && q8 == (-35 << 8));
    assert(mios_mot_decode_roll_q8(90, &q8) == 1 && q8 == (90 << 8));
    assert(mios_mot_decode_roll_q8(256 - 90, &q8) == 1 && q8 == (-90 << 8));
    assert(mios_mot_decode_roll_q8(-1, &q8) == 0);
    assert(mios_mot_decode_roll_q8(256, &q8) == 0);
    assert(mios_mot_decode_roll_q8(91, &q8) == 0);
    assert(mios_mot_decode_roll_q8(0x7F, &q8) == 0);
    assert(mios_mot_decode_roll_q8(0x80, &q8) == 0);
    assert(mios_mot_decode_roll_q8(256 - 91, &q8) == 0);
}

static void test_freshness_timeout_wraparound_and_independence(void) {
    MiosMotChan g, r;
    memset(&g, 0, sizeof(g));
    memset(&r, 0, sizeof(r));
    mios_mot_chan_reset(&g);
    mios_mot_chan_reset(&r);

    /* Uninitialized producer (seq==0) must never show fake valid zero */
    uint16_t age = mios_mot_chan_update(&g, 1000u, 16u, 0u, 0u, 0, 3u, &mios_mot_cfg[0]);
    assert(age == 0xFFFFu && g.valid == 0u && g.stale == 1u);

    /* 1st fresh sample -> still hidden (consec==1 < 2) */
    age = mios_mot_chan_update(&g, 1050u, 16u, 1u, 1050u, 0, 3u, &mios_mot_cfg[0]);
    assert(age == 0u && g.consec == 1u && g.valid == 0u && g.stale == 0u);

    /* 2nd fresh sample with constant 0 -> becomes valid (proves repeated 0 stays valid) */
    age = mios_mot_chan_update(&g, 1100u, 50u, 2u, 1100u, 0, 3u, &mios_mot_cfg[0]);
    assert(age == 0u && g.consec == 2u && g.valid == 1u && g.eff_val == 0 && g.period_ms == 50u);

    /* 3rd fresh sample still 0 -> stays valid */
    age = mios_mot_chan_update(&g, 1150u, 50u, 3u, 1150u, 0, 3u, &mios_mot_cfg[0]);
    assert(g.valid == 1u && g.stale == 0u);

    /* At 50ms period, timeout window = max(300, 150) = 300ms */
    age = mios_mot_chan_update(&g, 1450u, 16u, 3u, 1150u, 0, 3u, &mios_mot_cfg[0]);
    assert(age == 300u && g.valid == 1u && g.stale == 0u);
    age = mios_mot_chan_update(&g, 1451u, 16u, 3u, 1150u, 0, 3u, &mios_mot_cfg[0]);
    assert(age == 301u && g.valid == 0u && g.stale == 1u);

    /* Recovery requires 2 NEW consecutive fresh valid samples */
    mios_mot_chan_update(&g, 1500u, 16u, 4u, 1500u, 460, 3u, &mios_mot_cfg[0]);
    assert(g.valid == 0u && g.consec == 1u);
    mios_mot_chan_update(&g, 1550u, 50u, 5u, 1550u, 460, 3u, &mios_mot_cfg[0]);
    assert(g.valid == 1u && g.consec == 2u && g.eff_val == 460);

    /* Adaptive timeout at 200ms period -> window = 600ms */
    memset(&r, 0, sizeof(r));
    mios_mot_chan_reset(&r);
    mios_mot_chan_update(&r, 2000u, 16u, 1u, 2000u, 28 << 8, 3u, &mios_mot_cfg[1]);
    mios_mot_chan_update(&r, 2200u, 16u, 2u, 2200u, 28 << 8, 3u, &mios_mot_cfg[1]);
    assert(r.valid == 1u && r.period_ms == 200u);
    mios_mot_chan_update(&r, 2799u, 16u, 2u, 2200u, 28 << 8, 3u, &mios_mot_cfg[1]);
    assert(r.valid == 1u && r.stale == 0u);
    mios_mot_chan_update(&r, 2801u, 16u, 2u, 2200u, 28 << 8, 3u, &mios_mot_cfg[1]);
    assert(r.valid == 0u && r.stale == 1u);

    /* 32-bit now_ms wraparound across 0xFFFFFFF0 -> 0x00000100 */
    memset(&g, 0, sizeof(g));
    mios_mot_chan_reset(&g);
    mios_mot_chan_update(&g, 0xFFFFFFB0u, 16u, 1u, 0xFFFFFFB0u, 300, 3u, &mios_mot_cfg[0]);
    mios_mot_chan_update(&g, 0xFFFFFFF0u, 16u, 2u, 0xFFFFFFF0u, 300, 3u, &mios_mot_cfg[0]);
    assert(g.valid == 1u && g.period_ms == 64u);
    age = mios_mot_chan_update(&g, 0x00000030u, 16u, 3u, 0x00000030u, 300, 3u, &mios_mot_cfg[0]);
    assert(age == 0u && g.valid == 1u && g.stale == 0u);
    age = mios_mot_chan_update(&g, 0x0000015Du, 16u, 3u, 0x00000030u, 300, 3u, &mios_mot_cfg[0]);
    assert(age == 301u && g.valid == 0u && g.stale == 1u);

    /* Single-channel independence: G fails bad sentinel while Roll stays valid */
    memset(&g, 0, sizeof(g)); memset(&r, 0, sizeof(r));
    mios_mot_chan_reset(&g); mios_mot_chan_reset(&r);
    mios_mot_chan_update(&g, 100u, 16u, 1u, 100u, 500, 3u, &mios_mot_cfg[0]);
    mios_mot_chan_update(&g, 150u, 16u, 2u, 150u, 500, 3u, &mios_mot_cfg[0]);
    mios_mot_chan_update(&r, 100u, 16u, 1u, 100u, 20 << 8, 3u, &mios_mot_cfg[1]);
    mios_mot_chan_update(&r, 150u, 16u, 2u, 150u, 20 << 8, 3u, &mios_mot_cfg[1]);
    assert(g.valid == 1u && r.valid == 1u);
    mios_mot_chan_update(&g, 200u, 16u, 3u, 200u, 0, 2u /* raw_ok=0, st_ok=1 */, &mios_mot_cfg[0]);
    mios_mot_chan_update(&r, 200u, 16u, 3u, 200u, 20 << 8, 3u, &mios_mot_cfg[1]);
    assert(g.valid == 0u && g.bad_code == 1u && r.valid == 1u && r.eff_val == (20 << 8));
}

static void test_iir_and_hysteresis(void) {
    /* Time-based IIR convergence + snap mode */
    int32_t v = 0;
    for (int i = 0; i < 18; i++) {
        int32_t nxt = mios_mot_iir_step(v, 1000, 16u, 65u, 0);
        assert(nxt > v && nxt <= 1000);
        v = nxt;
    }
    assert(v > 950 && v <= 1000);
    assert(mios_mot_iir_step(0, -1200, 16u, 65u, 1) == -1200);

    /* V126 G hysteresis: enter=25 mG, exit=40 mG */
    MiosMotChan g;
    memset(&g, 0, sizeof(g));
    mios_mot_chan_reset(&g);
    mios_mot_chan_update(&g, 100u, 16u, 1u, 100u, 0, 7u, &mios_mot_cfg[0]);
    mios_mot_chan_update(&g, 150u, 16u, 2u, 150u, 40, 7u, &mios_mot_cfg[0]);
    assert(g.valid == 1u && g.in_dz == 1u && g.eff_val == 0);
    mios_mot_chan_update(&g, 200u, 16u, 3u, 200u, 41, 7u, &mios_mot_cfg[0]);
    assert(g.in_dz == 0u && g.eff_val == 41);
    mios_mot_chan_update(&g, 250u, 16u, 4u, 250u, 25, 7u, &mios_mot_cfg[0]);
    assert(g.in_dz == 0u && g.eff_val == 25);
    mios_mot_chan_update(&g, 300u, 16u, 5u, 300u, 24, 7u, &mios_mot_cfg[0]);
    assert(g.in_dz == 1u && g.eff_val == 0);

    /* Roll hysteresis: enter=205 (0.8 deg), exit=384 (1.5 deg) */
    MiosMotChan r;
    memset(&r, 0, sizeof(r));
    mios_mot_chan_reset(&r);
    mios_mot_chan_update(&r, 100u, 16u, 1u, 100u, 0, 7u, &mios_mot_cfg[1]);
    mios_mot_chan_update(&r, 150u, 16u, 2u, 150u, 384, 7u, &mios_mot_cfg[1]);
    assert(r.valid == 1u && r.in_dz == 1u && r.eff_val == 0);
    mios_mot_chan_update(&r, 200u, 16u, 3u, 200u, 385, 7u, &mios_mot_cfg[1]);
    assert(r.in_dz == 0u && r.eff_val == 385);
    mios_mot_chan_update(&r, 250u, 16u, 4u, 250u, 205, 7u, &mios_mot_cfg[1]);
    assert(r.in_dz == 0u && r.eff_val == 205);
    mios_mot_chan_update(&r, 300u, 16u, 5u, 300u, 204, 7u, &mios_mot_cfg[1]);
    assert(r.in_dz == 1u && r.eff_val == 0);
}

static void test_wing_b_geometry_table(void) {
    /* Preset 1: upright (0 deg, 0.00 G) */
    assert(mios_mot_vis_angle_q8(0) == 0);
    assert(mios_mot_cursor_y(0) == 204);
    assert(mios_mot_cyan_amt_q8(0) == 0u);
    assert(mios_mot_chev_count(0) == 0u);
    assert(mios_mot_disp_deg(0) == 0);
    assert(mios_mot_disp_g_c(0) == 0);

    /* Preset 2: (+28 deg, +0.46 G) -> +3.36 deg (860 Q8), y=191, 3 chevrons */
    assert(mios_mot_vis_angle_q8(28 << 8) == 860);
    assert(mios_mot_cursor_y(460) == 191);
    assert(mios_mot_chev_count(28 << 8) == 3u);
    assert(mios_mot_disp_deg(28 << 8) == 28);
    assert(mios_mot_disp_g_c(460) == 46);

    /* Preset 3: (-35 deg, +0.18 G) -> -4.20 deg (-1075 Q8), y=199, 3 chevrons */
    assert(mios_mot_vis_angle_q8(-35 << 8) == -1075);
    assert(mios_mot_cursor_y(180) == 199);
    assert(mios_mot_chev_count(-35 << 8) == 3u);
    assert(mios_mot_disp_deg(-35 << 8) == -35);
    assert(mios_mot_disp_g_c(180) == 18);

    /* Preset 4: (+9 deg, -0.47 G) -> +1.08 deg (276 Q8), y=217, 1 chevron */
    assert(mios_mot_vis_angle_q8(9 << 8) == 276);
    assert(mios_mot_cursor_y(-470) == 217);
    assert(mios_mot_chev_count(9 << 8) == 1u);
    assert(mios_mot_disp_deg(9 << 8) == 9);
    assert(mios_mot_disp_g_c(-470) == -47);

    /* Preset 5: (-55 deg, -1.20 G) -> clamped -6.00 deg (-1536 Q8) & y=232, unclamped readouts */
    assert(mios_mot_vis_angle_q8(-55 << 8) == -1536);
    assert(mios_mot_cursor_y(-1200) == 232);
    assert(mios_mot_cyan_amt_q8(-55 << 8) == 255u);
    assert(mios_mot_chev_count(-55 << 8) == 4u);
    assert(mios_mot_disp_deg(-55 << 8) == -55);
    assert(mios_mot_disp_g_c(-1200) == -120);

    /* Chevron boundary checks */
    assert(mios_mot_chev_count(1 << 8) == 1u);
    assert(mios_mot_chev_count(3200) == 1u);   /* 12.5 deg */
    assert(mios_mot_chev_count(3201) == 2u);
    assert(mios_mot_chev_count(6400) == 2u);   /* 25.0 deg */
    assert(mios_mot_chev_count(6401) == 3u);
    assert(mios_mot_chev_count(9600) == 3u);   /* 37.5 deg */
    assert(mios_mot_chev_count(9601) == 4u);
    assert(mios_mot_chev_count(55 << 8) == 4u);
}

static uint8_t strip_px(const uint8_t *buf, int x, int y) {
    uint8_t b = buf[64u + (unsigned)y * MIOS_STRIP_STRIDE + (unsigned)(x >> 1)];
    return (x & 1) ? (b & 0x0Fu) : (b >> 4);
}

static void test_strip_rasterizer(void) {
    uint8_t guard[MIOS_STRIP_BYTES + 64u];
    memset(guard, 0xA5, sizeof(guard));

    /* 1. Upright 0 deg, 39 km/h -> 42 fill rows, zero cyan */
    mios_mot_raster_strip(guard, -1, 0, 0u, 42);
    for (unsigned k = MIOS_STRIP_BYTES; k < sizeof(guard); k++) assert(guard[k] == 0xA5);
    const uint32_t *pal = (const uint32_t *)(const void *)guard;
    assert(pal[0] == 0x00000000u && pal[4] == 0xFFF3F8FFu && pal[8] == 0xFF77DCFFu && pal[14] == 0xFFFFFFFFu);

    int lit_rows = 0, unlit_rows = 0, cyan_px = 0, white_arc_px = 0;
    for (int y = 0; y < (int)MIOS_STRIP_H; y++) {
        int row_lit = 0, row_unlit = 0;
        for (int x = 0; x < (int)MIOS_STRIP_W; x++) {
            uint8_t c = strip_px(guard, x, y);
            if (c == 14u || c == 10u) row_lit = 1;
            if (c == 9u || c == 11u) row_unlit = 1;
            if ((c >= 5u && c <= 8u) || c == 12u || c == 13u) cyan_px++;
            if (c == 4u) white_arc_px++;
        }
        if (row_lit) lit_rows++;
        else if (row_unlit) unlit_rows++;
    }
    assert(cyan_px == 0);
    assert(white_arc_px > 100);
    assert(lit_rows == 42);
    assert(unlit_rows == 65);

    /* 2. Right lean +28 deg (+3.36 deg -> 860 Q8): right strip has cyan, left strip has zero cyan */
    uint8_t cyan_r = mios_mot_cyan_amt_q8(28 << 8);
    mios_mot_raster_strip(guard, 1, 860, cyan_r, 42);
    for (unsigned k = MIOS_STRIP_BYTES; k < sizeof(guard); k++) assert(guard[k] == 0xA5);
    int r_cyan = 0;
    for (int y = 0; y < (int)MIOS_STRIP_H; y++)
        for (int x = 0; x < (int)MIOS_STRIP_W; x++)
            if (strip_px(guard, x, y) == 8u) r_cyan++;
    assert(r_cyan > 40);

    mios_mot_raster_strip(guard, -1, 860, 0u, 42);
    int l_cyan = 0;
    for (int y = 0; y < (int)MIOS_STRIP_H; y++)
        for (int x = 0; x < (int)MIOS_STRIP_W; x++) {
            uint8_t c = strip_px(guard, x, y);
            if ((c >= 5u && c <= 8u) || c == 12u || c == 13u) l_cyan++;
        }
    assert(l_cyan == 0);

    /* 3. Extreme left lean -6.00 deg (-1536 Q8): left strip cyan full height, canary intact */
    mios_mot_raster_strip(guard, -1, -1536, 255u, 107);
    for (unsigned k = MIOS_STRIP_BYTES; k < sizeof(guard); k++) assert(guard[k] == 0xA5);
    int full_cyan = 0;
    for (int y = 0; y < (int)MIOS_STRIP_H; y++)
        for (int x = 0; x < (int)MIOS_STRIP_W; x++)
            if (strip_px(guard, x, y) == 8u) full_cyan++;
    assert(full_cyan > 90);
}

int main(void) {
    test_decode_and_status();
    test_freshness_timeout_wraparound_and_independence();
    test_iir_and_hysteresis();
    test_wing_b_geometry_table();
    test_strip_rasterizer();
    printf("v117_motion_test PASS\n");
    return 0;
}
