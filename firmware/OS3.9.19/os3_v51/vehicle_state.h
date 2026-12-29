/*
 * ASUKA-OS3.4 (V26) — Unified Global Vehicle State & Readable Telemetry API
 *
 * Centralizes ALL verified Ninebot N3 4.3" TFT (1945) exchanged_data property
 * IDs and developer-callable getters in one standalone header.
 *
 * Key guarantees:
 *   - Turn signal status merges stock turn_left_light (0x02704E01) /
 *     turn_right_light (0x02784F01) with turn_light_work_status (0x02E05C01)
 *     so turn indicators work reliably across VCU variants.
 *   - Turn signals, Parking gear (P), and Reverse gear (R) are exported as
 *     non-static global symbols backed by g_asuka_vehicle_state.
 *   - All other known vehicle telemetry getters are declared as static inline
 *     wrappers for zero flash/RAM bloat unless called.
 */
#ifndef ASUKA_VEHICLE_STATE_H
#define ASUKA_VEHICLE_STATE_H

#include <stdint.h>

#ifndef VEHICLE_STATE_HOST_TEST
#include "n3_api.h"
#endif

/* ---------- Verified 1945 Stock Exchanged-Data Property IDs ---------- */
#ifndef N3_PROP_POWER_ON_MODE
#define N3_PROP_POWER_ON_MODE       0x07A0CB02u
#endif
#ifndef N3_PROP_MAX_SPEED
#define N3_PROP_MAX_SPEED           0x04508A01u
#endif
#ifndef N3_PROP_SPEED_BAR
#define N3_PROP_SPEED_BAR           0x07B0CC02u
#endif
#ifndef N3_PROP_DISPLAY_SPEED
#define N3_PROP_DISPLAY_SPEED       0x0620B302u  /* 0.1 km/h */
#endif
#ifndef N3_PROP_BATTERY_SOC
#define N3_PROP_BATTERY_SOC         0x03286501u  /* 0..100 % */
#endif
#ifndef N3_PROP_CHARGE_TIME
#define N3_PROP_CHARGE_TIME         0x05E0AF02u
#endif
#ifndef N3_PROP_POWER_WATTS
#define N3_PROP_POWER_WATTS         0x0610B202u  /* signed 16-bit W */
#endif
#ifndef N3_PROP_MAX_POWER
#define N3_PROP_MAX_POWER           0x0B20EE04u
#endif
#ifndef N3_PROP_NITROGEN_PCT
#define N3_PROP_NITROGEN_PCT        0x04408801u
#endif
#ifndef N3_PROP_POWER_VALUE_TYPE
#define N3_PROP_POWER_VALUE_TYPE    0x01C03801u
#endif
#ifndef N3_PROP_GEAR_STATE
#define N3_PROP_GEAR_STATE          0x02F85F01u
#endif
#ifndef N3_PROP_GEAR_MODE
#define N3_PROP_GEAR_MODE           0x03B07601u
#endif
#ifndef N3_PROP_KEY_CODE
#define N3_PROP_KEY_CODE            0x06A0BB02u
#endif
#ifndef N3_PROP_KEY_STATUS
#define N3_PROP_KEY_STATUS          0x06B0BC02u
#endif

#ifndef N3_PROP_TCS_ONOFF
#define N3_PROP_TCS_ONOFF           0x02504A01u
#endif
#ifndef N3_PROP_REMAIN_MILEAGE
#define N3_PROP_REMAIN_MILEAGE      0x07D0CE02u  /* 0.1 km */
#endif
#ifndef N3_PROP_TIMESTAMP
#define N3_PROP_TIMESTAMP           0x09E0E404u  /* unix epoch sec */
#endif
#ifndef N3_PROP_BRIGHTNESS
#define N3_PROP_BRIGHTNESS          0x04688D01u
#endif
#ifndef N3_PROP_BT_BLE_CONN
#define N3_PROP_BT_BLE_CONN         0x03306601u
#endif
#ifndef N3_PROP_BT_NAVI_STATUS
#define N3_PROP_BT_NAVI_STATUS      0x03606C01u
#endif
#ifndef N3_PROP_NAVI_FRAME_RDY
#define N3_PROP_NAVI_FRAME_RDY      0x01883101u
#endif
#ifndef N3_PROP_HIGH_TEMP_WARN
#define N3_PROP_HIGH_TEMP_WARN      0x01402801u
#endif
#ifndef N3_PROP_LOW_TEMP_WARN
#define N3_PROP_LOW_TEMP_WARN       0x01782F01u
#endif
#ifndef N3_PROP_TFT_UPG_STATUS
#define N3_PROP_TFT_UPG_STATUS      0x0C20F604u
#endif
#ifndef N3_PROP_WIFI_CONN_STATUS
#define N3_PROP_WIFI_CONN_STATUS    0x03006001u
#endif
#ifndef N3_PROP_ALL_KEY_STATUS
#define N3_PROP_ALL_KEY_STATUS      0x0520A302u
#endif
#ifndef N3_PROP_UP_KEY_STATUS
#define N3_PROP_UP_KEY_STATUS       0x02905201u
#endif
#ifndef N3_PROP_DOWN_KEY_STATUS
#define N3_PROP_DOWN_KEY_STATUS     0x00E01C01u
#endif
#ifndef N3_PROP_MID_KEY_STATUS
#define N3_PROP_MID_KEY_STATUS      0x01803001u
#endif
#ifndef N3_PROP_SOS_KEY_STATUS
#define N3_PROP_SOS_KEY_STATUS      0x02384701u
#endif
#ifndef N3_PROP_SOS_ALL_STATUS
#define N3_PROP_SOS_ALL_STATUS      0x04C09801u
#endif
#ifndef N3_PROP_SOS_STATE
#define N3_PROP_SOS_STATE           0x02404801u
#endif
#ifndef N3_PROP_SOS_ICON_WORK
#define N3_PROP_SOS_ICON_WORK       0x02304601u
#endif
#ifndef N3_PROP_SOS_CALL_STATE
#define N3_PROP_SOS_CALL_STATE      0x02284501u
#endif
#ifndef N3_PROP_TURN_LEFT
#define N3_PROP_TURN_LEFT           0x02704E01u  /* turn_left_light */
#endif
#ifndef N3_PROP_TURN_RIGHT
#define N3_PROP_TURN_RIGHT          0x02784F01u  /* turn_right_light */
#endif
#ifndef N3_PROP_TURN_WORK_STATUS
#define N3_PROP_TURN_WORK_STATUS    0x02E05C01u  /* turn_light_work_status (1=L,2=R,3=Hazard) */
#endif
#ifndef N3_PROP_LAMP_POS
#define N3_PROP_LAMP_POS            0x01B03601u  /* position lamp */
#endif
#ifndef N3_PROP_LAMP_LOW
#define N3_PROP_LAMP_LOW            0x01702E01u  /* low beam */
#endif
#ifndef N3_PROP_HIGH_BEAM
#define N3_PROP_HIGH_BEAM           0x01382701u  /* high beam */
#endif
#ifndef N3_PROP_LAMP_FOG
#define N3_PROP_LAMP_FOG            0x01D03A01u  /* fog lamp */
#endif
#ifndef N3_PROP_CRUISE_ONOFF
#define N3_PROP_CRUISE_ONOFF        0x00D01A01u
#endif
#ifndef N3_PROP_SIDE_SUPPORT
#define N3_PROP_SIDE_SUPPORT        0x02004001u
#endif
#ifndef N3_PROP_PARK_READY
#define N3_PROP_PARK_READY          0x01A03401u
#endif
#ifndef N3_PROP_PARKING_STATE
#define N3_PROP_PARKING_STATE       0x01A83501u
#endif
#ifndef N3_PROP_REVERSE_MODE
#define N3_PROP_REVERSE_MODE        0x00500A01u  /* stock 1945 back_up_mode */
#endif
#ifndef N3_PROP_CHARGING_STATUS
#define N3_PROP_CHARGING_STATUS     0x00B81701u
#endif
#ifndef N3_PROP_ABNORMAL_CHARGER
#define N3_PROP_ABNORMAL_CHARGER    0x00000001u
#endif
#ifndef N3_PROP_ABS_FAULT
#define N3_PROP_ABS_FAULT           0x00100201u
#endif
#ifndef N3_PROP_ERR_FLAG1
#define N3_PROP_ERR_FLAG1           0x0640B502u
#endif
#ifndef N3_PROP_ERR_FLAG2
#define N3_PROP_ERR_FLAG2           0x0650B602u
#endif
#ifndef N3_PROP_ERR_FLAG3
#define N3_PROP_ERR_FLAG3           0x0660B702u
#endif
#ifndef N3_PROP_ERR_FLAG4
#define N3_PROP_ERR_FLAG4           0x0670B802u
#endif
#ifndef N3_PROP_ERR_FLAG5
#define N3_PROP_ERR_FLAG5           0x0680B902u
#endif
#ifndef N3_PROP_APP_SET_CUSTOM_KEY
#define N3_PROP_APP_SET_CUSTOM_KEY  0x03086101u
#endif
#ifndef N3_PROP_PWD_COUNTDOWN
#define N3_PROP_PWD_COUNTDOWN       0x06D0BE02u
#endif
#ifndef N3_PROP_INPUT_PASSWORD
#define N3_PROP_INPUT_PASSWORD      0x06E0BF02u
#endif
#ifndef N3_PROP_PWD_FEEDBACK
#define N3_PROP_PWD_FEEDBACK        0x0770C802u
#endif
#ifndef N3_PROP_PWD_FEEDBACK_SIX
#define N3_PROP_PWD_FEEDBACK_SIX    0x0780C902u
#endif
#ifndef N3_PROP_INPUT_PASSWORD_SIX
#define N3_PROP_INPUT_PASSWORD_SIX  0x0AE0EC04u
#endif

/* Turn signal bitmask flags */
#define ASUKA_TURN_NONE             0x00u
#define ASUKA_TURN_LEFT             0x01u
#define ASUKA_TURN_RIGHT            0x02u
#define ASUKA_TURN_HAZARD           0x03u

typedef struct {
    uint8_t  turn_mask;       /* bit0=left, bit1=right (merged light + work_status) */
    uint8_t  turn_left;       /* 0/1 */
    uint8_t  turn_right;      /* 0/1 */
    uint8_t  hazard;          /* 0/1 */
    uint8_t  parking_raw;     /* 0/1 raw parking_state */
    uint8_t  parking_active;  /* 0/1 confirmed P gear (!moving && spd_valid && !reverse) */
    uint8_t  park_ready;      /* 0/1 stock park_ready */
    uint8_t  reverse_active;  /* 0/1 stock back_up_mode == 1 */
    uint8_t  raw_turn_work;   /* raw 0x02E05C01 for diagnostics */
    uint8_t  pad[3];
    uint32_t updated_ms;
} AsukaVehicleState;

/* ---------- Global Exported State & Core Safety/Gear Functions ---------- */
__attribute__((used)) volatile AsukaVehicleState g_asuka_vehicle_state;

__attribute__((used)) void asuka_vehicle_state_poll(uint32_t now_ms, int spd_valid, int moving) {
    int32_t work = n3_get_exchanged_data(N3_PROP_TURN_WORK_STATUS);
    int32_t tl = (n3_get_exchanged_data(N3_PROP_TURN_LEFT) > 0) || (work == 1) || (work == 3);
    int32_t tr = (n3_get_exchanged_data(N3_PROP_TURN_RIGHT) > 0) || (work == 2) || (work == 3);
    int32_t rev = (n3_get_exchanged_data(N3_PROP_REVERSE_MODE) == 1);
    int32_t park_raw = (n3_get_exchanged_data(N3_PROP_PARKING_STATE) == 1);
    int32_t park_rdy = (n3_get_exchanged_data(N3_PROP_PARK_READY) > 0);
    uint8_t tmask = (uint8_t)((tl ? ASUKA_TURN_LEFT : 0u) | (tr ? ASUKA_TURN_RIGHT : 0u));

    g_asuka_vehicle_state.turn_mask      = tmask;
    g_asuka_vehicle_state.turn_left      = (uint8_t)(tl ? 1u : 0u);
    g_asuka_vehicle_state.turn_right     = (uint8_t)(tr ? 1u : 0u);
    g_asuka_vehicle_state.hazard         = (uint8_t)((tmask == ASUKA_TURN_HAZARD) ? 1u : 0u);
    g_asuka_vehicle_state.parking_raw    = (uint8_t)(park_raw ? 1u : 0u);
    g_asuka_vehicle_state.parking_active = (uint8_t)((park_raw && spd_valid && !moving && !rev) ? 1u : 0u);
    g_asuka_vehicle_state.park_ready     = (uint8_t)(park_rdy ? 1u : 0u);
    g_asuka_vehicle_state.reverse_active = (uint8_t)(rev ? 1u : 0u);
    g_asuka_vehicle_state.raw_turn_work  = (uint8_t)(work >= 0 ? (work & 0xFF) : 0xFF);
    g_asuka_vehicle_state.updated_ms     = now_ms;
}

static inline __attribute__((always_inline)) uint8_t asuka_get_turn_signal_mask(void) { return g_asuka_vehicle_state.turn_mask; }
static inline __attribute__((always_inline)) int     asuka_is_turn_left_on(void)      { return (int)g_asuka_vehicle_state.turn_left; }
static inline __attribute__((always_inline)) int     asuka_is_turn_right_on(void)     { return (int)g_asuka_vehicle_state.turn_right; }
static inline __attribute__((always_inline)) int     asuka_is_hazard_on(void)         { return (int)g_asuka_vehicle_state.hazard; }
static inline __attribute__((always_inline)) int     asuka_is_parking_gear(void)      { return (int)g_asuka_vehicle_state.parking_active; }
static inline __attribute__((always_inline)) int     asuka_is_parking_raw(void)       { return (int)g_asuka_vehicle_state.parking_raw; }
static inline __attribute__((always_inline)) int     asuka_is_park_ready(void)        { return (int)g_asuka_vehicle_state.park_ready; }
static inline __attribute__((always_inline)) int     asuka_is_reverse_gear(void)      { return (int)g_asuka_vehicle_state.reverse_active; }

/* ---------- Complete Readable Vehicle Telemetry Getters (Zero-Overhead Inline) ---------- */
/* Propulsion, Speed & Gear */
static inline int32_t asuka_get_speed_01kmh(void)       { return n3_get_exchanged_data(N3_PROP_DISPLAY_SPEED); }
static inline int32_t asuka_get_max_speed(void)         { return n3_get_exchanged_data(N3_PROP_MAX_SPEED); }
static inline int32_t asuka_get_speed_bar(void)         { return n3_get_exchanged_data(N3_PROP_SPEED_BAR); }
static inline int32_t asuka_get_gear_state(void)        { return n3_get_exchanged_data(N3_PROP_GEAR_STATE); }
static inline int32_t asuka_get_gear_mode(void)         { return n3_get_exchanged_data(N3_PROP_GEAR_MODE); }
static inline int32_t asuka_get_power_watts_raw(void)   { return n3_get_exchanged_data(N3_PROP_POWER_WATTS); }
static inline int32_t asuka_get_power_watts(void) {
    int32_t raw = n3_get_exchanged_data(N3_PROP_POWER_WATTS);
    return (raw == -1) ? 0 : (int32_t)(int16_t)(raw & 0xFFFF);
}
static inline int     asuka_is_regen_active(void)       { return asuka_get_power_watts() < -30; }
static inline int32_t asuka_get_max_power(void)         { return n3_get_exchanged_data(N3_PROP_MAX_POWER); }
static inline int32_t asuka_get_power_value_type(void)  { return n3_get_exchanged_data(N3_PROP_POWER_VALUE_TYPE); }
static inline int32_t asuka_get_nitrogen_pct(void)      { return n3_get_exchanged_data(N3_PROP_NITROGEN_PCT); }

/* Battery & Charging */
static inline int32_t asuka_get_battery_soc(void)       { return n3_get_exchanged_data(N3_PROP_BATTERY_SOC); }
static inline int32_t asuka_get_remain_mileage_01km(void){ return n3_get_exchanged_data(N3_PROP_REMAIN_MILEAGE); }
static inline int32_t asuka_get_charge_time(void)       { return n3_get_exchanged_data(N3_PROP_CHARGE_TIME); }
static inline int32_t asuka_get_charging_status(void)   { return n3_get_exchanged_data(N3_PROP_CHARGING_STATUS); }
static inline int     asuka_is_charging(void)           { return n3_get_exchanged_data(N3_PROP_CHARGING_STATUS) > 0; }
static inline int     asuka_is_charger_abnormal(void)   { return n3_get_exchanged_data(N3_PROP_ABNORMAL_CHARGER) > 0; }

/* Lamps & Riding Assistance */
static inline int     asuka_is_lamp_pos_on(void)        { return n3_get_exchanged_data(N3_PROP_LAMP_POS) > 0; }
static inline int     asuka_is_lamp_low_beam_on(void)   { return n3_get_exchanged_data(N3_PROP_LAMP_LOW) > 0; }
static inline int     asuka_is_lamp_high_beam_on(void)  { return n3_get_exchanged_data(N3_PROP_HIGH_BEAM) > 0; }
static inline int     asuka_is_lamp_fog_on(void)        { return n3_get_exchanged_data(N3_PROP_LAMP_FOG) > 0; }
static inline uint8_t asuka_get_lamp_mask(void) {
    return (uint8_t)((asuka_is_lamp_pos_on() ? 1u : 0u) |
                     (asuka_is_lamp_low_beam_on() ? 2u : 0u) |
                     (asuka_is_lamp_high_beam_on() ? 4u : 0u) |
                     (asuka_is_lamp_fog_on() ? 8u : 0u));
}
static inline int     asuka_is_cruise_on(void)          { return n3_get_exchanged_data(N3_PROP_CRUISE_ONOFF) > 0; }
static inline int     asuka_is_side_stand_down(void)    { return n3_get_exchanged_data(N3_PROP_SIDE_SUPPORT) > 0; }
static inline int32_t asuka_get_tcs_onoff_raw(void)     { return n3_get_exchanged_data(N3_PROP_TCS_ONOFF); }

/* Faults & Thermal Warnings */
static inline int     asuka_is_abs_fault(void)          { return n3_get_exchanged_data(N3_PROP_ABS_FAULT) > 0; }
static inline int32_t asuka_get_err_flag1(void)         { return n3_get_exchanged_data(N3_PROP_ERR_FLAG1); }
static inline int32_t asuka_get_err_flag2(void)         { return n3_get_exchanged_data(N3_PROP_ERR_FLAG2); }
static inline int32_t asuka_get_err_flag3(void)         { return n3_get_exchanged_data(N3_PROP_ERR_FLAG3); }
static inline int32_t asuka_get_err_flag4(void)         { return n3_get_exchanged_data(N3_PROP_ERR_FLAG4); }
static inline int32_t asuka_get_err_flag5(void)         { return n3_get_exchanged_data(N3_PROP_ERR_FLAG5); }
static inline int     asuka_is_ecu_fault(void) {
    return (asuka_get_err_flag1() > 0) || (asuka_get_err_flag2() > 0) ||
           (asuka_get_err_flag3() > 0) || (asuka_get_err_flag4() > 0) ||
           (asuka_get_err_flag5() > 0);
}
static inline int     asuka_is_high_temp_warn(void)     { return n3_get_exchanged_data(N3_PROP_HIGH_TEMP_WARN) > 0; }
static inline int     asuka_is_low_temp_warn(void)      { return n3_get_exchanged_data(N3_PROP_LOW_TEMP_WARN) > 0; }

/* System, Connectivity & Projection */
static inline int32_t asuka_get_power_on_mode(void)     { return n3_get_exchanged_data(N3_PROP_POWER_ON_MODE); }
static inline uint32_t asuka_get_timestamp_sec(void)    { return (uint32_t)n3_get_exchanged_data(N3_PROP_TIMESTAMP); }
static inline int32_t asuka_get_brightness(void)        { return n3_get_exchanged_data(N3_PROP_BRIGHTNESS); }
static inline int32_t asuka_get_wifi_conn_status(void)  { return n3_get_exchanged_data(N3_PROP_WIFI_CONN_STATUS); }
static inline int     asuka_is_wifi_connected(void)     { return n3_get_exchanged_data(N3_PROP_WIFI_CONN_STATUS) == 2; }
static inline int32_t asuka_get_bt_ble_conn(void)       { return n3_get_exchanged_data(N3_PROP_BT_BLE_CONN); }
static inline int     asuka_is_bt_connected(void)       { return n3_get_exchanged_data(N3_PROP_BT_BLE_CONN) > 0; }
static inline int32_t asuka_get_bt_navi_status(void)    { return n3_get_exchanged_data(N3_PROP_BT_NAVI_STATUS); }
static inline int     asuka_is_navi_frame_ready(void)   { return n3_get_exchanged_data(N3_PROP_NAVI_FRAME_RDY) > 0; }
static inline int32_t asuka_get_tft_upg_status(void)    { return n3_get_exchanged_data(N3_PROP_TFT_UPG_STATUS); }

/* Handlebar Keys & SOS */
static inline int32_t asuka_get_key_code(void)          { return n3_get_exchanged_data(N3_PROP_KEY_CODE); }
static inline int32_t asuka_get_key_status(void)        { return n3_get_exchanged_data(N3_PROP_KEY_STATUS); }
static inline int32_t asuka_get_all_key_status(void)    { return n3_get_exchanged_data(N3_PROP_ALL_KEY_STATUS); }
static inline int     asuka_is_up_key_pressed(void)     { return n3_get_exchanged_data(N3_PROP_UP_KEY_STATUS) > 0; }
static inline int     asuka_is_down_key_pressed(void)   { return n3_get_exchanged_data(N3_PROP_DOWN_KEY_STATUS) > 0; }
static inline int     asuka_is_mid_key_pressed(void)    { return n3_get_exchanged_data(N3_PROP_MID_KEY_STATUS) > 0; }
static inline int     asuka_is_sos_key_pressed(void)    { return n3_get_exchanged_data(N3_PROP_SOS_KEY_STATUS) > 0; }
static inline int32_t asuka_get_sos_all_status(void)    { return n3_get_exchanged_data(N3_PROP_SOS_ALL_STATUS); }
static inline int32_t asuka_get_sos_state(void)         { return n3_get_exchanged_data(N3_PROP_SOS_STATE); }
static inline int32_t asuka_get_sos_icon_work(void)     { return n3_get_exchanged_data(N3_PROP_SOS_ICON_WORK); }
static inline int32_t asuka_get_sos_call_state(void)    { return n3_get_exchanged_data(N3_PROP_SOS_CALL_STATE); }
static inline int32_t asuka_get_app_custom_key(void)    { return n3_get_exchanged_data(N3_PROP_APP_SET_CUSTOM_KEY); }

/* Boot Password Lock */
static inline int32_t asuka_get_pwd_countdown(void)     { return n3_get_exchanged_data(N3_PROP_PWD_COUNTDOWN); }
static inline uint32_t asuka_get_input_password(void)   { return (uint32_t)n3_get_exchanged_data(N3_PROP_INPUT_PASSWORD); }
static inline uint32_t asuka_get_input_password_six(void){ return (uint32_t)n3_get_exchanged_data(N3_PROP_INPUT_PASSWORD_SIX); }
static inline uint32_t asuka_get_pwd_feedback(void)     { return (uint32_t)n3_get_exchanged_data(N3_PROP_PWD_FEEDBACK); }
static inline uint32_t asuka_get_pwd_feedback_six(void) { return (uint32_t)n3_get_exchanged_data(N3_PROP_PWD_FEEDBACK_SIX); }

#endif /* ASUKA_VEHICLE_STATE_H */
