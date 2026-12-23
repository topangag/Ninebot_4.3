#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#define N3_SETTINGS_HOST_TEST 1
#include "../os2_v35/settings_props.h"

static int pending_vcu_cmd = -1;
static int reads, exp_reads, writes, exp_writes, shutdown_calls, sound_calls;
static int last_reg, last_val, last_snd_type, last_snd_val;
static int timeout_toasts, ok_toasts, wait_reply_toasts, cooldown_toasts, locked_toasts;

/* Mock exchanged_data store */
static int32_t m_tcs_sup, m_ctl2, m_abs_sup, m_ctl4, m_abs_on;
static int32_t m_part_er, m_er, m_ser, m_app_set, m_ctl7;
static int32_t m_seat_sup, m_dis_seat, m_dis_side;
static int32_t m_slope_sup, m_slope_on, m_nb_ctl2;
static int32_t m_auto_off, m_bt_spk, m_snd_sw, m_snd_lvl;

static int32_t n3_get_exchanged_data(uint32_t id) {
    switch (id) {
        case N3_PROP_TCS_SUPPORT:      return m_tcs_sup;
        case N3_PROP_SCREEN_CTL_BOOL2: return m_ctl2;
        case N3_PROP_ABS_SUPPORT:      return m_abs_sup;
        case N3_PROP_NB_CTL_BOOL4:     return m_ctl4;
        case N3_PROP_ABS_ONOFF:        return m_abs_on;
        case N3_PROP_IS_PART_ENERGY:   return m_part_er;
        case N3_PROP_ENERGY_RECOVER:   return m_er;
        case N3_PROP_S_ENERGY_RECOVER: return m_ser;
        case N3_PROP_APP_SET_DATA:     return m_app_set;
        case N3_PROP_NB_CTL_BOOL7:     return m_ctl7;
        case N3_PROP_SEAT_SUPPORT:     return m_seat_sup;
        case N3_PROP_DISABLE_SEAT:     return m_dis_seat;
        case N3_PROP_DISABLE_SIDE:     return m_dis_side;
        case N3_PROP_SLOPE_SUPPORT:    return m_slope_sup;
        case N3_PROP_SLOPE_ONOFF:      return m_slope_on;
        case N3_PROP_NB_CTL_BOOL2:     return m_nb_ctl2;
        case N3_PROP_AUTO_SHUTDOWN:    return m_auto_off;
        case N3_PROP_BT_SPK_INSTALL:   return m_bt_spk;
        case N3_PROP_SOUND_SW:         return m_snd_sw;
        case N3_PROP_SOUND_LVL:        return m_snd_lvl;
        default: return -1;
    }
}

static void read_setting_word(uint16_t reg) { reads++; last_reg = reg; }
static void read_setting_word_exp(uint16_t reg) { exp_reads++; last_reg = reg; }
static void n3_set_ctl_fun_bool(uint16_t v, uint8_t cmd, uint8_t idx) {
    assert(cmd == 0x92u);
    writes++; last_reg = idx; last_val = v;
}
static void n3_set_ctl_fun_bool_exp(uint16_t v, uint8_t cmd, uint16_t idx) {
    assert(cmd == 0x92u && idx == 0x014Fu);
    exp_writes++; last_reg = idx; last_val = v;
}
static void n3_set_shutdown_time(uint16_t v) { assert(v == 1000u); shutdown_calls++; }
static void n3_set_sound_wave(uint32_t t, uint32_t v, uint32_t e) {
    assert(e == 0u);
    sound_calls++; last_snd_type = (int)t; last_snd_val = (int)v;
}
static void trigger_toast(const char *s, int color, uint32_t t) {
    (void)color; (void)t;
    if (strncmp(s, "NO VCU", 6) == 0) timeout_toasts++;
    else if (strstr(s, "UPDATED")) ok_toasts++;
    else if (strncmp(s, "WAIT VCU", 8) == 0) wait_reply_toasts++;
    else if (strncmp(s, "WAIT COOL", 9) == 0) cooldown_toasts++;
    else if (strncmp(s, "VCU LOCK", 8) == 0) locked_toasts++;
}

#include "settings_tx.h"

static void reset_mocks(void) {
    m_tcs_sup = 1; m_ctl2 = 0x0025; /* bit13=0 -> TCS ON */
    m_abs_sup = 1; m_ctl4 = 0x0011; m_abs_on = 0; /* bit14=0 -> ABS ON */
    m_part_er = 0; m_app_set = 0x0000; m_er = 0; m_dis_seat = 0; m_dis_side = 0; m_auto_off = 0;
    m_ctl7 = 0x0000; m_ser = 0;
    m_seat_sup = 1;
    m_slope_sup = 1; m_nb_ctl2 = 0x0025; m_slope_on = 0; /* bit9=0 -> Slope OFF */
    m_bt_spk = 1; m_snd_sw = 0; m_snd_lvl = 0x10;
    reads = exp_reads = writes = exp_writes = shutdown_calls = sound_calls = 0;
    timeout_toasts = ok_toasts = wait_reply_toasts = cooldown_toasts = locked_toasts = 0;
    last_reg = last_val = 0;
    write_has_cooldown = 0;
    stop_settings();
}

static void press(int item, int ok, uint32_t t) {
    pending_vcu_cmd = item;
    tick_settings(item, ok, t);
}

static int reject_value(uint32_t id, uint32_t *value) {
    (void)id; (void)value; return -7;
}
int main(void) {
    uint32_t word=1;
    setting_orig_cb[0]=reject_value;
    assert(setting_rx_observer(setting_rx_props[0],&word)==-7 && setting_rx_seq[0]==0);
    setting_orig_cb[0]=NULL;
    assert(!setting_rx_observer(setting_rx_props[0],&word) && setting_rx_seq[0]==1);
    reset_mocks();
    m_part_er=1; m_ser=0; m_ctl7=0;
    tick_settings(2,1,1000);
    setting_rx_seq[3]++;
    tick_settings(2,1,1050);
    press(2,1,1100);
    assert(waiting==2);
    m_part_er=0; m_er=1; m_app_set=8; setting_rx_seq[2]+=3;
    tick_settings(2,1,1200);
    assert(waiting==-1 && !fresh_seen && !ok_toasts);
    puts("PASS filter veto and changing energy register while waiting");
    /* 1. Missing reply MUST block write even after 10 seconds elapsed! */
    reset_mocks();
    tick_settings(0, 1, 1000);
    assert(reads == 1 && last_reg == 124);
    press(0, 1, 1500);
    press(0, 1, 11000); /* 10 seconds passed, ZERO VCU RX -> MUST still block! */
    assert(writes == 0 && wait_reply_toasts == 2);

    /* 2. Genuine RX reply arrives (even with SAME value) -> write allowed; both TCS transitions! */
    setting_rx_seq[0]++; /* Real VCU reply for reg 124 arrives */
    tick_settings(0, 1, 11050);
    assert(setting_is_fresh(0, 11050));
    /* Stale after >1500ms without newer reply -> blocked again! */
    press(0, 1, 12600);
    assert(writes == 0 && wait_reply_toasts == 3);
    /* Fresh reply -> toggle TCS ON(0) -> OFF(1, bit13=1) */
    setting_rx_seq[0]++;
    tick_settings(0, 1, 12650);
    press(0, 1, 12700);
    assert(writes == 1 && last_reg == 124 && last_val == (0x0025 | 0x2000) && waiting == 0);
    /* Duplicate presses while waiting are ignored (no auto-resend!) */
    press(0, 1, 12800);
    press(0, 1, 13000);
    assert(writes == 1);
    /* Stale/unchanged value reply does NOT prematurely confirm */
    setting_rx_seq[0]++;
    tick_settings(0, 1, 13050);
    assert(waiting == 0 && ok_toasts == 0);
    /* Post-write matching reply confirms */
    m_ctl2 = last_val;
    setting_rx_seq[0]++;
    tick_settings(0, 1, 13100);
    assert(waiting == -1 && ok_toasts == 1);
    /* Cooldown blocks immediate rapid re-click within 1200ms */
    press(0, 1, 13500);
    assert(writes == 1 && cooldown_toasts == 1);
    /* After cooldown + fresh RX, toggle TCS OFF(1) -> ON(0, bit13=0) */
    setting_rx_seq[0]++;
    tick_settings(0, 1, 14100);
    press(0, 1, 14200);
    assert(writes == 2 && last_val == 0x0025 && waiting == 0);
    /* Timeout after 2400ms clears waiting AND clears freshness so retry requires fresh RX! */
    tick_settings(0, 1, 16700);
    assert(waiting == -1 && timeout_toasts == 1 && !setting_is_fresh(0, 16700));
    press(0, 1, 16750);
    assert(writes == 2); /* Blocked until fresh RX arrives! */

    /* 3. Page exit + immediate re-entry during cooldown MUST block duplicate write & require fresh RX */
    reset_mocks();
    tick_settings(5, 1, 5000);
    setting_rx_seq[4]++;
    tick_settings(5, 1, 5050);
    press(5, 1, 5100); /* Slope OFF(0) -> ON(1, bit9=0x200) */
    assert(writes == 1 && last_reg == 170 && last_val == (0x0025 | 0x0200));
    /* Exit page while waiting */
    tick_settings(-1, 1, 5200);
    assert(waiting == -1);
    /* Re-enter immediately at 5300ms + fake RX -> STILL blocked by 1200ms cooldown! */
    tick_settings(5, 1, 5300);
    setting_rx_seq[4]++;
    tick_settings(5, 1, 5350);
    press(5, 1, 5400);
    assert(writes == 1 && cooldown_toasts == 1);

    /* 4. Concurrent official App mutation + mismatch guard on Slope & ABS */
    reset_mocks();
    tick_settings(1, 1, 1000);
    assert(last_reg == 253);
    /* Mismatched NB_CTL_BOOL4 vs ABS_ONOFF -> rejected */
    m_ctl4 = 0x4011; m_abs_on = 0;
    setting_rx_seq[1]++;
    tick_settings(1, 1, 1050);
    press(1, 1, 1100);
    assert(writes == 0);
    /* Consistent ABS OFF(1) -> toggle to ON(0, clear bit 14) */
    m_abs_on = 1;
    setting_rx_seq[1]++;
    tick_settings(1, 1, 1150);
    press(1, 1, 1200);
    assert(writes == 1 && last_reg == 253 && last_val == 0x0011);

    /* 5. Part-energy recovery (is_part_energy == 1) MUST poll reg 335 via AA 55 and write 0x014F! */
    reset_mocks();
    m_part_er = 1; m_ctl7 = 0x0000; m_ser = 0;
    tick_settings(2, 1, 2000);
    assert(exp_reads == 1 && last_reg == 335);
    setting_rx_seq[3]++;
    tick_settings(2, 1, 2050);
    press(2, 1, 2100); /* 0 -> 1 (0x0100) */
    assert(exp_writes == 1 && last_reg == 0x014F && last_val == 0x0100);
    m_ctl7 = 0x0100; m_ser = 1;
    setting_rx_seq[3]++;
    tick_settings(2, 1, 2200);
    assert(waiting == -1 && ok_toasts == 1);

    /* 6. Normal energy recovery (reg 125), Seat (bit9), Side (bit8), AutoOff (bit2 + shutdown_time) */
    reset_mocks();
    tick_settings(2, 1, 3000);
    assert(reads == 1 && last_reg == 125);
    setting_rx_seq[2]++; tick_settings(2, 1, 3050);
    press(2, 1, 3100);
    assert(writes == 1 && last_val == 0x0008);
    m_app_set = 0x0008; m_er = 1; setting_rx_seq[2]++; tick_settings(2, 1, 3200);
    assert(waiting == -1);

    /* Seat (item 3) */
    tick_settings(3, 1, 5000); setting_rx_seq[2]++; tick_settings(3, 1, 5050);
    press(3, 1, 5100);
    press(3, 1, 5200);
    assert(writes == 1 && seat_armed);
    press(3, 1, 5600);
    assert(writes == 2 && last_val == (0x0008 | 0x0200));
    m_app_set |= 0x0200; m_dis_seat = 1; setting_rx_seq[2]++; tick_settings(3, 1, 5700);
    assert(waiting == -1);

    /* Side stand (item 4) */
    tick_settings(4, 1, 7000); setting_rx_seq[2]++; tick_settings(4, 1, 7050);
    press(4, 1, 7100);
    assert(writes == 3 && last_val == (0x0208 | 0x0100));
    m_app_set |= 0x0100; m_dis_side = 1; setting_rx_seq[2]++; tick_settings(4, 1, 7200);
    assert(waiting == -1);

    /* Auto shutdown (item 6): enabling calls set_shutdown_time(1000) */
    tick_settings(6, 1, 9000); setting_rx_seq[2]++; tick_settings(6, 1, 9050);
    press(6, 1, 9100);
    assert(writes == 4 && last_val == (0x0308 | 0x0004) && shutdown_calls == 1);
    m_app_set |= 0x0004; m_auto_off = 1; setting_rx_seq[2]++; tick_settings(6, 1, 9200);
    assert(waiting == -1);

    /* 7. Sound wave switch (item 7) & level (item 8) + moving lock */
    reset_mocks();
    press(7, 0, 1000); /* moving/invalid speed -> locked */
    assert(sound_calls == 0 && locked_toasts == 1);
    tick_settings(7, 1, 2000);
    press(7, 1, 2050);
    assert(sound_calls == 1 && last_snd_type == 0 && last_snd_val == 1 && waiting == 7);
    m_snd_sw = 1; setting_rx_seq[5]++; tick_settings(7, 1, 2150);
    assert(waiting == -1 && ok_toasts == 1);

    tick_settings(8, 1, 4000);
    press(8, 1, 4050); /* 0x10 -> 0x31 */
    assert(sound_calls == 2 && last_snd_type == 1 && last_snd_val == 0x31 && waiting == 8);
    m_snd_lvl = 0x31; setting_rx_seq[6]++; tick_settings(8, 1, 4150);
    assert(waiting == -1 && ok_toasts == 2);

    puts("PASS all 9 VCU settings: RX freshness proof, stale/missing block, cooldown, polarity, reg 335 AA55, timeout, moving lock");
    /* A second click after moving or after a changed register must re-arm. */
    reset_mocks();
    tick_settings(3,1,10000);
    setting_rx_seq[2]++;press(3,1,10100);
    assert(seat_armed && writes==0);
    tick_settings(3,0,10500);
    assert(!seat_armed);
    tick_settings(3,1,10600);setting_rx_seq[2]++;press(3,1,10800);
    assert(seat_armed && writes==0);
    m_app_set=8; setting_rx_seq[2]++;press(3,1,11400);
    assert(seat_armed && writes==0);
    tick_settings(3,1,15800);
    assert(!seat_armed && writes==0);
    m_app_set=0x208;m_dis_seat=1;setting_rx_seq[2]++;press(3,1,15900);
    assert(writes==1 && last_val==8 && waiting==3);
    m_app_set=8;m_dis_seat=0;tick_settings(3,1,15950);
    assert(waiting==3);
    setting_rx_seq[2]++;tick_settings(3,1,16000);
    assert(waiting==-1);
    puts("PASS seat cancel, changed state, expiry, enable, post-write reply");
    return 0;
}
