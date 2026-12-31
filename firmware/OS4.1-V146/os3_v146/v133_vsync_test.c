#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#define V140_STATUS 1
static unsigned pending,clear_on_wait;
#define V141_IRQ_WORD pending
#define LV_VSYNC_TEST 1

static uint32_t t_now_ms;
static int t_de_ready = 1;
static int t_cp_active = 0;
static int32_t t_pan_rc = 0;
static int32_t t_vsync_rc = 0;
static uint32_t t_vsync_delay_ms = 14u;
static int t_calls_len;
static uint32_t t_calls_cmd[8];
static void *t_calls_fb[8];
static void *t_calls_arg[8];

static int32_t mock_ioctl(void *fb, uint32_t cmd, void *arg) {
    if (t_calls_len < 8) {
        t_calls_fb[t_calls_len] = fb;
        t_calls_cmd[t_calls_len] = cmd;
        t_calls_arg[t_calls_len] = arg;
        t_calls_len++;
    }
    if (cmd == 0x4643u) return t_pan_rc;
    if (cmd == 0x4620u) {
        if(clear_on_wait && t_calls_len==3) pending=0;
        t_now_ms += t_vsync_delay_ms;
        return t_vsync_rc;
    }
    return -1;
}

#define LV_VSYNC_IOCTL(fb, cmd, arg) mock_ioctl((fb), (cmd), (arg))
#define LV_VSYNC_DE_READY() (t_de_ready)
#define LV_VSYNC_CARPLAY_ACTIVE() (t_cp_active)
#define LV_VSYNC_NOW_MS() (t_now_ms)

#include "lv_vsync.h"

int main(void) {
    int dummy_fb = 0;
    uint32_t buf_id = 1u;

    /* 1. Normal LVGL flush: PAN_DISPLAY (0x4643) followed by WAIT_FOR_VSYNC (0x4620) */
    t_calls_len = 0;
    t_now_ms = 1000u;
    t_de_ready = 1;
    t_cp_active = 0;
    t_pan_rc = 0;
    t_vsync_rc = 0;
    t_vsync_delay_ms = 14u;
    g_lv_vsync_wait_ms = 0u;
    g_lv_vsync_flushes = 0u;
    g_lv_vsync_timeouts = 0u;

    assert(asuka_lv_pan_vsync(&dummy_fb, 0xDEADu, &buf_id) == 0);
    assert(t_calls_len == 2);
    assert(t_calls_fb[0] == &dummy_fb && t_calls_cmd[0] == 0x4643u && t_calls_arg[0] == &buf_id);
    assert(t_calls_fb[1] == &dummy_fb && t_calls_cmd[1] == 0x4620u && t_calls_arg[1] == NULL);
    assert(g_lv_vsync_flushes == 1u && g_lv_vsync_wait_ms == 14u && g_lv_vsync_timeouts == 0u);
    assert(lv_vsync_adjust_gui_spent(16u, g_lv_vsync_wait_ms) == 2u);
    assert(lv_vsync_adjust_gui_spent(10u, 14u) == 0u);

    /* 2. CarPlay active: PAN_DISPLAY runs, WAIT_FOR_VSYNC skipped to avoid double wait */
    t_calls_len = 0;
    t_cp_active = 1;
    assert(asuka_lv_pan_vsync(&dummy_fb, 0u, &buf_id) == 0);
    assert(t_calls_len == 1 && t_calls_cmd[0] == 0x4643u);
    assert(g_lv_vsync_flushes == 1u);

    /* 3. DE disabled (screen off): PAN_DISPLAY runs, WAIT_FOR_VSYNC skipped (no 100ms stall) */
    t_calls_len = 0;
    t_cp_active = 0;
    t_de_ready = 0;
    assert(asuka_lv_pan_vsync(&dummy_fb, 0u, &buf_id) == 0);
    assert(t_calls_len == 1 && t_calls_cmd[0] == 0x4643u);
    assert(g_lv_vsync_flushes == 1u);

    /* 4. PAN_DISPLAY error: WAIT_FOR_VSYNC skipped, error propagated */
    t_calls_len = 0;
    t_de_ready = 1;
    t_pan_rc = -22;
    assert(asuka_lv_pan_vsync(&dummy_fb, 0u, &buf_id) == -22);
    assert(t_calls_len == 1 && t_calls_cmd[0] == 0x4643u);

    /* 5. VSYNC timeout: counted without altering PAN_DISPLAY return code */
    t_calls_len = 0;
    t_pan_rc = 0;
    t_vsync_rc = -2;
    t_vsync_delay_ms = 100u;
    assert(asuka_lv_pan_vsync(&dummy_fb, 0u, &buf_id) == 0);
    assert(t_calls_len == 2 && t_calls_cmd[1] == 0x4620u);
    assert(g_lv_vsync_flushes == 2u && g_lv_vsync_timeouts == 1u && g_lv_vsync_wait_ms == 114u);

    uint8_t previous=g_lv_last_scanout_id;
    buf_id ^= 1u;
    for(int i=0;i<4;i++){
        t_calls_len=0;
        assert(!asuka_lv_pan_vsync(&dummy_fb,0,&buf_id));
        assert(t_calls_len==2 && vs_result==VS_TIMEOUT && g_lv_last_scanout_id==previous);
    }
    assert(g_lv_vsync_timeouts==5);
    t_cp_active=1;
    assert(!asuka_lv_pan_vsync(&dummy_fb,0,&buf_id));
    assert(vs_result==VS_BYPASS && g_lv_last_scanout_id==previous);
    t_cp_active=0;
    t_vsync_rc=0;
    assert(!asuka_lv_pan_vsync(&dummy_fb,0,&buf_id));
    assert(vs_result==VS_WAIT_OK && g_lv_last_scanout_id==buf_id);
    pending=1;
    buf_id ^= 1;
    t_calls_len=0;
    assert(!asuka_lv_pan_vsync(&dummy_fb,0,&buf_id));
    assert(v141_pending() && vs_result==VS_TIMEOUT && g_lv_last_scanout_id!=buf_id);
    assert(t_calls_len==3 && t_calls_cmd[2]==0x4620u);
    assert(vs_early==1 && v141_defer(0xfffffff0u));
    assert(v141_defer(0x10u));
    pending=0;
    assert(!v141_defer(0x24u) && vs_peak_ms==52 && vs_defers==2 && vs_late==1);
    assert(!v141_pending());
    pending=clear_on_wait=1;
    t_calls_len=0;
    assert(!asuka_lv_pan_vsync(&dummy_fb,0,&buf_id));
    assert(t_calls_len==3 && vs_early==2 && !pending && vs_result==VS_WAIT_OK);
    assert(g_lv_last_scanout_id==buf_id && g_lv_vsync_timeouts==6);
    puts("PASS V141 lv_vsync PAN_DISPLAY+WAIT_FOR_VSYNC order, CarPlay/DE-off skip, gui_spent subtraction, timeout tracking");
    return 0;
}
