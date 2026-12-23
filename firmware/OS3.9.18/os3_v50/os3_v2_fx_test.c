/* Host unit tests for ASUKA-OS3-V2:
 *   1. Interruptible 3-stage gear-shift animation (gear_fx.h)
 *   2. Hard acceleration warp particle pool + debounce/hysteresis (warp_fx.h)
 *   3. Voltage EMA filter + 5Hz UI throttle + 3-tier color warning (voltage.h)
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ASUKA_OS3_HOST_TEST 1
#include "gear_fx.h"
#include "warp_fx.h"

/* Minimal mocks for voltage.h host test */
typedef struct { uint8_t sin_len, sin_family; uint16_t sin_port; uint32_t sin_addr; uint8_t pad[8]; } n3_sockaddr_in_t;
static n3_sockaddr_in_t mock_peer = {16, 2, 0, 123, {0}};
#define N3_RTCP_PEER_PTR (&mock_peer)
#define N3_RTCP_PEER_ACTIVE 1
#define N3_AF_INET 2
#define N3_MSG_DONTWAIT 8
#define tnet_htons(x) (x)
#define n3_lwip_socket(a,b,c) 5
#define n3_lwip_close(fd) ((void)0)
#define n3_lwip_bind(a,b,c) 0
#define tnet_fd_readable(fd) 0
typedef int lv_obj_t;
#define place(a,b,c) ((void)0)
#define lv_obj_invalidate(p) ((void)0)
static int crumb_key;
static int ui_draw_count;
static uint32_t ui_last_color;
static char ui_last_label[16];
static char menu_crumb_fld;
static void argb_draw_text(void *f, const char *b, uint32_t col, int align) {
    (void)f; (void)align;
    ui_draw_count++;
    ui_last_color = col;
    snprintf(ui_last_label, sizeof(ui_last_label), "%s", b);
}
static char *put_uint(char *b, unsigned v) { return b + snprintf(b, 12, "%u", v); }

#include "voltage.h"

static void test_gear_fx(void) {
    assert(rim_index(0)==0 && rim_index(223)==13 && rim_index(224)==-1);
    assert(speed_step_x16(0,3,10,0)==48);
    assert(speed_step_x16(90*16,3,10,1)==48);
    assert(speed_step_x16(90*16,0,10,0)==0);
    assert(speed_step_x16(16,40,16,0)>speed_step_x16(16,40,8,0));
}

static void test_warp_fx(void) {
    AsukaWarpState w;
    memset(&w, 0, sizeof(w));

    /* 1. V4: NO speed floor — hard acceleration from 0 km/h launch MUST trigger! */
    assert(warp_fx_update(&w, 1000u, 0, 1, 2200, 1) == 0);
    assert(warp_fx_update(&w, 1100u, 45, 1, 2200, 1) == 1); /* +4.5 km/h launch from 0 -> ACTIVE! */
    assert(w.active == 1u && w.intensity > 0u);

    /* Ramp intensity up and verify frame_idx advances */
    uint8_t first_frame = w.frame_idx;
    for (uint32_t t = 1116u; t <= 1400u; t += 16u) {
        (void)warp_fx_update(&w, t, 45 + (int32_t)(t - 1100u) / 4, 1, 2500, 1);
    }
    uint8_t peak = w.intensity;
    assert(peak >= 140u);
    assert(w.frame_idx != first_frame || peak > 200u);

    /* 2. Deceleration (dv < 0) cuts off snappily (~125ms) with zero sluggish tail */
    assert(warp_fx_update(&w, 1500u, 100, 1, 0, 1) == 1);
    assert(w.decel == 1u && w.accel_ema == 0);
    int still_on = 1;
    for (uint32_t t = 1516u; t <= 1720u; t += 16u) {
        still_on = warp_fx_update(&w, t, 90, 1, 0, 1);
    }
    assert(still_on == 0 && w.active == 0u && w.intensity == 0u);

    /* 3. Steady cruise (dv=0) does NOT trigger */
    assert(warp_fx_update(&w, 2200u, 90, 1, 600, 1) == 0);
    assert(warp_fx_update(&w, 2300u, 90, 1, 600, 1) == 0);
    assert(w.active == 0u && w.intensity == 0u);

    /* 4. OTA / CarPlay / Menu (!allowed) immediately kills tunnel FX */
    assert(warp_fx_update(&w, 4500u, 100, 1, 2500, 1) == 0);
    assert(warp_fx_update(&w, 4600u, 150, 1, 2500, 1) == 1);
    assert(warp_fx_update(&w, 4616u, 155, 1, 2500, 0) == 0);
    assert(w.active == 0u && w.intensity == 0u);
}

static void test_voltage_ema_and_tiers(void) {
    voltage_stop();
    volt_img = &crumb_key;
    ui_draw_count = 0;

    /* First valid sample initializes immediately: 72.00V -> 720 dV, normal cyan */
    voltage_feed_cv(7200u, 1000u);
    assert(voltage_dv == 720);
    show_voltage(voltage_dv, 374, 31, 1000u);
    assert(ui_draw_count == 1);
    assert(strcmp(ui_last_label, "72.0 V") == 0);
    assert(ui_last_color == 0xC0EFFFu);

    /* Sudden sag to 64.00V: EMA = 0.2 * 6400 + 0.8 * 7200 = 7040 cV -> 70.4 V */
    voltage_feed_cv(6400u, 1050u);
    assert(voltage_ema_cv == 7040 && voltage_dv == 704);
    /* Within 200ms 5Hz throttle -> should NOT redraw yet */
    show_voltage(voltage_dv, 374, 31, 1050u);
    assert(ui_draw_count == 1);

    /* After 200ms -> redraws smoothed 70.4 V */
    show_voltage(voltage_dv, 374, 31, 1210u);
    assert(ui_draw_count == 2);
    assert(strcmp(ui_last_label, "70.4 V") == 0);

    /* Tiered color thresholds */
    assert(voltage_tier_color(-1)  == 0x94A3B8u);
    assert(voltage_tier_color(720) == 0xC0EFFFu);
    assert(voltage_tier_color(645) == 0xFFD166u);
    assert(voltage_tier_color(610) == 0xFF5A5Au);

    /* Disconnect clears state cleanly */
    voltage_tick(5000u, 0);
    assert(voltage_fd == -1 && voltage_dv == -1 && voltage_ema_cv == -1);
}

int main(void) {
    test_gear_fx();
    test_warp_fx();
    test_voltage_ema_and_tiers();
    printf("PASS os3_v2_fx_test (rim timing and speed filter, warp_fx debounce/hysteresis, voltage EMA/5Hz/tiers)\n");
    return 0;
}
