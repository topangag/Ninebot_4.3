/*
 * ASUKA-OS3.9.35 (os3_v67) — Unified Global Vehicle State & Readable Telemetry API
 *
 * Centralizes verified Ninebot N3 4.3" TFT (1945) exchanged_data property IDs
 * (stock table 0x402E5AEC..0x402E7214) and developer-callable getters in one
 * standalone header.
 *
 * Key guarantees:
 *   - Turn signal status merges stock turn_left_light (0x02704E01) /
 *     turn_right_light (0x02784F01) with turn_light_work_status (0x02E05C01)
 *     so turn indicators work reliably across VCU variants.
 *   - Turn signals, Parking gear (P), and Reverse gear (R) remain exported as
 *     non-static global symbols backed by g_asuka_vehicle_state (ABI-compatible).
 *   - Includes all 22 VCU setting/capability properties previously split in
 *     settings_props.h plus core stock 1945 telemetry (brake, ODO/trip, TPMS,
 *     multi-battery, IMU attitude, thermal sensors, ride assist & flags).
 *   - All telemetry getters are declared as static inline wrappers for zero
 *     flash/RAM bloat unless called.
 */
#ifndef ASUKA_VEHICLE_STATE_H
#define ASUKA_VEHICLE_STATE_H

#include <stdint.h>

#ifndef VEHICLE_STATE_HOST_TEST
#include "n3_api.h"
#endif

/* ---------- Verified 1945 Stock Exchanged-Data Property IDs ---------- */
/* Propulsion, Speed & Gear */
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
#ifndef N3_PROP_POWER_WATTS
#define N3_PROP_POWER_WATTS         0x0610B202u  /* signed 16-bit W */
#endif
#ifndef N3_PROP_MAX_POWER
#define N3_PROP_MAX_POWER           0x0B20EE04u
#endif
#ifndef N3_PROP_MAX_POS_POWER
#define N3_PROP_MAX_POS_POWER       0x0710C202u  /* max_positive_power */
#endif
#ifndef N3_PROP_MAX_NEG_POWER
#define N3_PROP_MAX_NEG_POWER       0x0700C102u  /* max_negative_power */
#endif
#ifndef N3_PROP_NITROGEN_PCT
#define N3_PROP_NITROGEN_PCT        0x04408801u
#endif
#ifndef N3_PROP_NITROGEN_BOOSTING
#define N3_PROP_NITROGEN_BOOSTING   0x01903201u  /* nitrogen_boosting */
#endif
#ifndef N3_PROP_NITROGEN_STATUS
#define N3_PROP_NITROGEN_STATUS     0x02D85B01u  /* nitrogen_status */
#endif
#ifndef N3_PROP_POWER_VALUE_TYPE
#define N3_PROP_POWER_VALUE_TYPE    0x01C03801u
#endif
#ifndef N3_PROP_POWER_LIMIT
#define N3_PROP_POWER_LIMIT         0x01B83701u  /* power_limit */
#endif
#ifndef N3_PROP_VEHICLE_ACCEL
#define N3_PROP_VEHICLE_ACCEL       0x04E09C01u  /* vehicle_accel */
#endif
#ifndef N3_PROP_GEAR_STATE
#define N3_PROP_GEAR_STATE          0x02F85F01u
#endif
#ifndef N3_PROP_GEAR_MODE
#define N3_PROP_GEAR_MODE           0x03B07601u
#endif
#ifndef N3_PROP_UNIT_EU
#define N3_PROP_UNIT_EU             0x02805001u  /* unit_eu (metric/imperial) */
#endif

/* Battery, Multi-Pack & Charging */
#ifndef N3_PROP_BATTERY_SOC
#define N3_PROP_BATTERY_SOC         0x03286501u  /* 0..100 % */
#endif
#ifndef N3_PROP_REMAIN_MILEAGE
#define N3_PROP_REMAIN_MILEAGE      0x07D0CE02u  /* 0.1 km */
#endif
#ifndef N3_PROP_CHARGE_TIME
#define N3_PROP_CHARGE_TIME         0x05E0AF02u  /* minutes */
#endif
#ifndef N3_PROP_CHARGING_STATUS
#define N3_PROP_CHARGING_STATUS     0x00B81701u
#endif
#ifndef N3_PROP_CHARGE_FULL
#define N3_PROP_CHARGE_FULL         0x00B01601u  /* charge_full */
#endif
#ifndef N3_PROP_TRICKLE_CHARGING
#define N3_PROP_TRICKLE_CHARGING    0x02684D01u  /* trickle_charging */
#endif
#ifndef N3_PROP_ABNORMAL_CHARGER
#define N3_PROP_ABNORMAL_CHARGER    0x00000001u
#endif
#ifndef N3_PROP_LEAD_ACID
#define N3_PROP_LEAD_ACID           0x04208401u  /* lead_acid */
#endif
#ifndef N3_PROP_BAT1_IN_USE
#define N3_PROP_BAT1_IN_USE         0x00580B01u  /* battery1_in_use */
#endif
#ifndef N3_PROP_BAT2_IN_USE
#define N3_PROP_BAT2_IN_USE         0x00600C01u  /* battery2_in_use */
#endif
#ifndef N3_PROP_BAT3_IN_USE
#define N3_PROP_BAT3_IN_USE         0x00680D01u  /* battery3_in_use */
#endif
#ifndef N3_PROP_BAT1_SOC
#define N3_PROP_BAT1_SOC            0x03106201u  /* battery1_electric_quantity */
#endif
#ifndef N3_PROP_BAT2_SOC
#define N3_PROP_BAT2_SOC            0x03186301u  /* battery2_electric_quantity */
#endif
#ifndef N3_PROP_BAT3_SOC
#define N3_PROP_BAT3_SOC            0x03206401u  /* battery3_electric_quantity */
#endif

/* Mileage & Stock Trip Statistics */
#ifndef N3_PROP_ODO_TOTAL
#define N3_PROP_ODO_TOTAL           0x0BA0F204u  /* rid_mil_total */
#endif
#ifndef N3_PROP_TRIP_MILEAGE
#define N3_PROP_TRIP_MILEAGE        0x0B80F104u  /* rid_mil_sig */
#endif
#ifndef N3_PROP_TRIP_TIME
#define N3_PROP_TRIP_TIME           0x07F0D002u  /* rid_tim_sig */
#endif
#ifndef N3_PROP_TRIP_ENERGY
#define N3_PROP_TRIP_ENERGY         0x07E0CF02u  /* rid_energy_sig */
#endif
#ifndef N3_PROP_SIG_MIL_ENERGY
#define N3_PROP_SIG_MIL_ENERGY      0x04989301u  /* sig_mil_energy */
#endif
#ifndef N3_PROP_AVG_SPEED
#define N3_PROP_AVG_SPEED           0x0540A502u  /* average_speed */
#endif

/* Lamps, Braking, Parking & Riding Assistance */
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
#ifndef N3_PROP_AUTO_LIGHT
#define N3_PROP_AUTO_LIGHT          0x00400801u  /* auto_light */
#endif
#ifndef N3_PROP_BEAM_STATUS
#define N3_PROP_BEAM_STATUS         0x02F05E01u  /* beam_status */
#endif
#ifndef N3_PROP_BRAKE_ON
#define N3_PROP_BRAKE_ON            0x00780F01u  /* brake_on */
#endif
#ifndef N3_PROP_E_BRAKE_FORBIDDEN
#define N3_PROP_E_BRAKE_FORBIDDEN   0x00F01E01u  /* e_brake_forbidden */
#endif
#ifndef N3_PROP_ABS_WORK_STATE
#define N3_PROP_ABS_WORK_STATE      0x00280501u  /* abs_work_state */
#endif
#ifndef N3_PROP_ABS_CLOSE_STATE
#define N3_PROP_ABS_CLOSE_STATE     0x02E85D01u  /* abs_close_state */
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
#ifndef N3_PROP_TCS_ONOFF
#define N3_PROP_TCS_ONOFF           0x02504A01u
#endif
#ifndef N3_PROP_HAC_PLUS
#define N3_PROP_HAC_PLUS            0x04008001u  /* hac_plus */
#endif
#ifndef N3_PROP_HDC_STATUS
#define N3_PROP_HDC_STATUS          0x04108201u  /* hdc_status */
#endif
#ifndef N3_PROP_DRIVE_RAMP_ASSIST
#define N3_PROP_DRIVE_RAMP_ASSIST   0x00E81D01u  /* drive_ramp_assist */
#endif
#ifndef N3_PROP_PUSH_FORWARD_MODE
#define N3_PROP_PUSH_FORWARD_MODE   0x01C83901u  /* push_forward_mode */
#endif
#ifndef N3_PROP_CONVOY_MODE
#define N3_PROP_CONVOY_MODE         0x00C01801u  /* convoy_mode */
#endif
#ifndef N3_PROP_HEAD_LOCK_STATUS
#define N3_PROP_HEAD_LOCK_STATUS    0x01202401u  /* head_lock_status */
#endif

/* VCU Settings, Capability Bits & Audio (unified from settings_props.h) */
#ifndef N3_PROP_TCS_SUPPORT
#define N3_PROP_TCS_SUPPORT         0x02584B01u  /* tcs_support */
#endif
#ifndef N3_PROP_SCREEN_CTL_BOOL2
#define N3_PROP_SCREEN_CTL_BOOL2    0x0800D102u  /* screen_ctl_fun_bool2 (bit13=TCS) */
#endif
#ifndef N3_PROP_ABS_ONOFF
#define N3_PROP_ABS_ONOFF           0x00180301u  /* abs_onoff */
#endif
#ifndef N3_PROP_ABS_SUPPORT
#define N3_PROP_ABS_SUPPORT         0x00200401u  /* abs_support */
#endif
#ifndef N3_PROP_NB_CTL_BOOL4
#define N3_PROP_NB_CTL_BOOL4        0x0730C402u  /* nb_ctl_bool4 (bit14=ABS) */
#endif
#ifndef N3_PROP_IS_PART_ENERGY
#define N3_PROP_IS_PART_ENERGY      0x01582B01u  /* is_part_energy */
#endif
#ifndef N3_PROP_ENERGY_RECOVER
#define N3_PROP_ENERGY_RECOVER      0x02A05401u  /* app_set_energy_recover */
#endif
#ifndef N3_PROP_S_ENERGY_RECOVER
#define N3_PROP_S_ENERGY_RECOVER    0x02A85501u  /* app_set_s_energy_recover */
#endif
#ifndef N3_PROP_APP_SET_DATA
#define N3_PROP_APP_SET_DATA        0x08A0DA04u  /* app_set_data (reg 125) */
#endif
#ifndef N3_PROP_NB_CTL_BOOL7
#define N3_PROP_NB_CTL_BOOL7        0x0740C502u  /* nb_ctl_bool7 (reg 335) */
#endif
#ifndef N3_PROP_SEAT_SUPPORT
#define N3_PROP_SEAT_SUPPORT        0x01E03C01u  /* seat_support */
#endif
#ifndef N3_PROP_DISABLE_SEAT
#define N3_PROP_DISABLE_SEAT        0x00300601u  /* app_set_disable_seat */
#endif
#ifndef N3_PROP_DISABLE_SIDE
#define N3_PROP_DISABLE_SIDE        0x00380701u  /* app_set_disable_side */
#endif
#ifndef N3_PROP_SLOPE_SUPPORT
#define N3_PROP_SLOPE_SUPPORT       0x02104201u  /* slope_support */
#endif
#ifndef N3_PROP_SLOPE_ONOFF
#define N3_PROP_SLOPE_ONOFF         0x02084101u  /* slope_onoff */
#endif
#ifndef N3_PROP_NB_CTL_BOOL2
#define N3_PROP_NB_CTL_BOOL2        0x0720C302u  /* nb_ctl_bool2 (reg 170) */
#endif
#ifndef N3_PROP_AUTO_SHUTDOWN
#define N3_PROP_AUTO_SHUTDOWN       0x00480901u  /* auto_shutdown_enable */
#endif
#ifndef N3_PROP_BT_SPK_INSTALL
#define N3_PROP_BT_SPK_INSTALL      0x00A01401u  /* bt_speaker_install_status */
#endif
#ifndef N3_PROP_SOUND_SW
#define N3_PROP_SOUND_SW            0x02484901u  /* sound_wave_switch */
#endif
#ifndef N3_PROP_SOUND_LVL
#define N3_PROP_SOUND_LVL           0x04C89901u  /* sound_wave_level */
#endif
#ifndef N3_PROP_IMU_PARKING
#define N3_PROP_IMU_PARKING         0x01502A01u  /* imu_parking_status */
#endif
#ifndef N3_PROP_IMU_STATUS
#define N3_PROP_IMU_STATUS          0x06C0BD02u  /* imu_status */
#endif

/* Tire Pressure Monitoring (TPMS) */
#ifndef N3_PROP_TPMS_FRONT_PRESSURE
#define N3_PROP_TPMS_FRONT_PRESSURE 0x0AA0EA04u  /* front_wheel_tire_pressure_value */
#endif
#ifndef N3_PROP_TPMS_REAR_PRESSURE
#define N3_PROP_TPMS_REAR_PRESSURE  0x0B60F004u  /* rear_wheel_tire_pressure_value */
#endif
#ifndef N3_PROP_TPMS_FRONT_TEMP
#define N3_PROP_TPMS_FRONT_TEMP     0x0A80E904u  /* front_wheel_temperature_value */
#endif
#ifndef N3_PROP_TPMS_REAR_TEMP
#define N3_PROP_TPMS_REAR_TEMP      0x0B40EF04u  /* rear_wheel_temperature_value */
#endif
#ifndef N3_PROP_TPMS_FRONT_STATUS
#define N3_PROP_TPMS_FRONT_STATUS   0x03A07401u  /* front_wheel_bt_tire_pressure_device_status */
#endif
#ifndef N3_PROP_TPMS_REAR_STATUS
#define N3_PROP_TPMS_REAR_STATUS    0x04588B01u  /* rear_wheel_bt_tire_pressure_device_status */
#endif
#ifndef N3_PROP_TPMS_ERROR_CODE
#define N3_PROP_TPMS_ERROR_CODE     0x09A0E204u  /* bt_tire_pressure_error_code */
#endif

/* IMU Attitude & Thermal Sensors */
#ifndef N3_PROP_GYRO_PITCH
#define N3_PROP_GYRO_PITCH          0x03E87D01u  /* gyro_pitch */
#endif
#ifndef N3_PROP_GYRO_ROLL
#define N3_PROP_GYRO_ROLL           0x03F07E01u  /* gyro_roll */
#endif
#ifndef N3_PROP_GYRO_STATUS
#define N3_PROP_GYRO_STATUS         0x03F87F01u  /* gyro_status */
#endif
#ifndef N3_PROP_VCU_TEMP
#define N3_PROP_VCU_TEMP            0x0880D902u  /* vcu_temperature */
#endif
#ifndef N3_PROP_CPU_TEMP
#define N3_PROP_CPU_TEMP            0x0600B102u  /* cpu_temp_value */
#endif
#ifndef N3_PROP_TFT_NTC_TEMP
#define N3_PROP_TFT_NTC_TEMP        0x0860D702u  /* tft_ntc_value */
#endif
#ifndef N3_PROP_BT_TEMP
#define N3_PROP_BT_TEMP             0x05D0AE02u  /* bt_temperature */
#endif

/* Faults & Thermal Warnings */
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
#ifndef N3_PROP_HIGH_TEMP_WARN
#define N3_PROP_HIGH_TEMP_WARN      0x01402801u
#endif
#ifndef N3_PROP_LOW_TEMP_WARN
#define N3_PROP_LOW_TEMP_WARN       0x01782F01u
#endif

/* System, Connectivity, Flags & Projection */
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
#ifndef N3_PROP_TFT_UPG_STATUS
#define N3_PROP_TFT_UPG_STATUS      0x0C20F604u
#endif
#ifndef N3_PROP_TFT_UPG_PROGRESS
#define N3_PROP_TFT_UPG_PROGRESS    0x04D89B01u  /* tft_upgrade_progress */
#endif
#ifndef N3_PROP_WIFI_CONN_STATUS
#define N3_PROP_WIFI_CONN_STATUS    0x03006001u
#endif
#ifndef N3_PROP_BIKE_STATE_BOOL1
#define N3_PROP_BIKE_STATE_BOOL1    0x0550A602u  /* bike_state_bool1 */
#endif
#ifndef N3_PROP_VCU_SUPPORT_FEAT
#define N3_PROP_VCU_SUPPORT_FEAT    0x0870D802u  /* vcu_support_feat */
#endif
#ifndef N3_PROP_REPAIR_MODE
#define N3_PROP_REPAIR_MODE         0x01D83B01u  /* repair_mode */
#endif
#ifndef N3_PROP_OBD_STATUS
#define N3_PROP_OBD_STATUS          0x01983301u  /* obd_status */
#endif
#ifndef N3_PROP_GPS_SIGNAL
#define N3_PROP_GPS_SIGNAL          0x03D07A01u  /* gps_signal_intensity */
#endif
#ifndef N3_PROP_GSM_SIGNAL
#define N3_PROP_GSM_SIGNAL          0x03D87B01u  /* gsm_signal_intensity */
#endif
#ifndef N3_PROP_BT_UNLOCK_STATUS
#define N3_PROP_BT_UNLOCK_STATUS    0x03807001u  /* bt_unlock_status */
#endif
#ifndef N3_PROP_NFC_LEARNING_STATUS
#define N3_PROP_NFC_LEARNING_STATUS 0x02D05A01u  /* learning_nfc_status */
#endif

/* Handlebar Keys & SOS */
#ifndef N3_PROP_KEY_CODE
#define N3_PROP_KEY_CODE            0x06A0BB02u
#endif
#ifndef N3_PROP_KEY_STATUS
#define N3_PROP_KEY_STATUS          0x06B0BC02u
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
#ifndef N3_PROP_APP_SET_CUSTOM_KEY
#define N3_PROP_APP_SET_CUSTOM_KEY  0x03086101u
#endif

/* Boot Password Lock */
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

/* Raw stock boot observations only. No inferred unlock or authorization semantics. */
#ifndef N3_PROP_BOOT_ANIMATION_IS_SHOWED
#define N3_PROP_BOOT_ANIMATION_IS_SHOWED 0x00700E01u
#endif
static inline int32_t asuka_get_boot_animation_is_showed(void) {return n3_get_exchanged_data(N3_PROP_BOOT_ANIMATION_IS_SHOWED);}
#ifndef N3_PROP_REMOTE_POWER_ON_COUNTDOWN
#define N3_PROP_REMOTE_POWER_ON_COUNTDOWN 0x04608C01u
#endif
static inline int32_t asuka_get_remote_power_on_countdown(void) {return n3_get_exchanged_data(N3_PROP_REMOTE_POWER_ON_COUNTDOWN);}
#ifndef N3_PROP_BOOT_ANIMATION_MODE
#define N3_PROP_BOOT_ANIMATION_MODE 0x0560A702u
#endif
static inline int32_t asuka_get_boot_animation_mode(void) {return n3_get_exchanged_data(N3_PROP_BOOT_ANIMATION_MODE);}
#ifndef N3_PROP_LAST_POWER_MODE
#define N3_PROP_LAST_POWER_MODE 0x06F0C002u
#endif
static inline int32_t asuka_get_last_power_mode(void) {return n3_get_exchanged_data(N3_PROP_LAST_POWER_MODE);}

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
_Static_assert(sizeof(AsukaVehicleState)==16, "1945 vehicle state ABI");
extern volatile AsukaVehicleState g_asuka_vehicle_state;
void asuka_vehicle_state_poll(uint32_t now_ms, int spd_valid, int moving);
#ifdef ASUKA_VEHICLE_STATE_IMPLEMENTATION
__attribute__((used)) volatile AsukaVehicleState g_asuka_vehicle_state;

__attribute__((used)) void asuka_vehicle_state_poll(uint32_t now_ms, int spd_valid, int moving) {
    int32_t work = n3_get_exchanged_data(N3_PROP_TURN_WORK_STATUS);
    int32_t tl = (n3_get_exchanged_data(N3_PROP_TURN_LEFT) > 0) || (work == 1) || (work == 3);
    int32_t tr = (n3_get_exchanged_data(N3_PROP_TURN_RIGHT) > 0) || (work == 2) || (work == 3);
    int32_t reverse_raw = n3_get_exchanged_data(N3_PROP_REVERSE_MODE);
    int32_t rev = (reverse_raw == 1);
    int32_t park_raw = (n3_get_exchanged_data(N3_PROP_PARKING_STATE) == 1);
    int32_t park_rdy = (n3_get_exchanged_data(N3_PROP_PARK_READY) > 0);
    uint8_t tmask = (uint8_t)((tl ? ASUKA_TURN_LEFT : 0u) | (tr ? ASUKA_TURN_RIGHT : 0u));

    g_asuka_vehicle_state.turn_mask      = tmask;
    g_asuka_vehicle_state.turn_left      = (uint8_t)(tl ? 1u : 0u);
    g_asuka_vehicle_state.turn_right     = (uint8_t)(tr ? 1u : 0u);
    g_asuka_vehicle_state.hazard         = (uint8_t)((tmask == ASUKA_TURN_HAZARD) ? 1u : 0u);
    g_asuka_vehicle_state.parking_raw    = (uint8_t)(park_raw ? 1u : 0u);
    g_asuka_vehicle_state.parking_active = (uint8_t)((park_raw && spd_valid && !moving && reverse_raw==0) ? 1u : 0u);
    g_asuka_vehicle_state.park_ready     = (uint8_t)(park_rdy ? 1u : 0u);
    g_asuka_vehicle_state.reverse_active = (uint8_t)(rev ? 1u : 0u);
    g_asuka_vehicle_state.raw_turn_work  = (uint8_t)(work >= 0 ? (work & 0xFF) : 0xFF);
    g_asuka_vehicle_state.updated_ms     = now_ms;
}
#endif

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
static inline int32_t asuka_get_max_pos_power(void)     { return n3_get_exchanged_data(N3_PROP_MAX_POS_POWER); }
static inline int32_t asuka_get_max_neg_power(void)     { return n3_get_exchanged_data(N3_PROP_MAX_NEG_POWER); }
static inline int32_t asuka_get_power_value_type(void)  { return n3_get_exchanged_data(N3_PROP_POWER_VALUE_TYPE); }
static inline int     asuka_is_power_limited(void)      { return n3_get_exchanged_data(N3_PROP_POWER_LIMIT) > 0; }
static inline int32_t asuka_get_vehicle_accel(void)     { return n3_get_exchanged_data(N3_PROP_VEHICLE_ACCEL); }
static inline int32_t asuka_get_nitrogen_pct(void)      { return n3_get_exchanged_data(N3_PROP_NITROGEN_PCT); }
static inline int     asuka_is_nitrogen_boosting(void)  { return n3_get_exchanged_data(N3_PROP_NITROGEN_BOOSTING) > 0; }
static inline int32_t asuka_get_nitrogen_status(void)   { return n3_get_exchanged_data(N3_PROP_NITROGEN_STATUS); }
static inline int     asuka_is_unit_imperial(void)      { return n3_get_exchanged_data(N3_PROP_UNIT_EU) > 0; }

/* Battery, Multi-Pack & Charging */
static inline int32_t asuka_get_battery_soc(void)       { return n3_get_exchanged_data(N3_PROP_BATTERY_SOC); }
static inline int32_t asuka_get_remain_mileage_01km(void){ return n3_get_exchanged_data(N3_PROP_REMAIN_MILEAGE); }
static inline int32_t asuka_get_charge_time(void)       { return n3_get_exchanged_data(N3_PROP_CHARGE_TIME); }
static inline int32_t asuka_get_charging_status(void)   { return n3_get_exchanged_data(N3_PROP_CHARGING_STATUS); }
static inline int     asuka_is_charging(void)           { return n3_get_exchanged_data(N3_PROP_CHARGING_STATUS) > 0; }
static inline int     asuka_is_charge_full(void)        { return n3_get_exchanged_data(N3_PROP_CHARGE_FULL) > 0; }
static inline int     asuka_is_trickle_charging(void)   { return n3_get_exchanged_data(N3_PROP_TRICKLE_CHARGING) > 0; }
static inline int     asuka_is_charger_abnormal(void)   { return n3_get_exchanged_data(N3_PROP_ABNORMAL_CHARGER) > 0; }
static inline int     asuka_is_lead_acid_battery(void)  { return n3_get_exchanged_data(N3_PROP_LEAD_ACID) > 0; }
static inline int     asuka_is_bat1_in_use(void)        { return n3_get_exchanged_data(N3_PROP_BAT1_IN_USE) > 0; }
static inline int     asuka_is_bat2_in_use(void)        { return n3_get_exchanged_data(N3_PROP_BAT2_IN_USE) > 0; }
static inline int     asuka_is_bat3_in_use(void)        { return n3_get_exchanged_data(N3_PROP_BAT3_IN_USE) > 0; }
static inline int32_t asuka_get_bat1_soc(void)          { return n3_get_exchanged_data(N3_PROP_BAT1_SOC); }
static inline int32_t asuka_get_bat2_soc(void)          { return n3_get_exchanged_data(N3_PROP_BAT2_SOC); }
static inline int32_t asuka_get_bat3_soc(void)          { return n3_get_exchanged_data(N3_PROP_BAT3_SOC); }

/* Mileage & Stock Trip Statistics */
static inline int32_t asuka_get_odo_total(void)         { return n3_get_exchanged_data(N3_PROP_ODO_TOTAL); }
static inline int32_t asuka_get_trip_mileage(void)      { return n3_get_exchanged_data(N3_PROP_TRIP_MILEAGE); }
static inline int32_t asuka_get_trip_time(void)         { return n3_get_exchanged_data(N3_PROP_TRIP_TIME); }
static inline int32_t asuka_get_trip_energy(void)       { return n3_get_exchanged_data(N3_PROP_TRIP_ENERGY); }
static inline int32_t asuka_get_sig_mil_energy(void)    { return n3_get_exchanged_data(N3_PROP_SIG_MIL_ENERGY); }
static inline int32_t asuka_get_avg_speed(void)         { return n3_get_exchanged_data(N3_PROP_AVG_SPEED); }

/* Lamps, Braking & Riding Assistance */
static inline int     asuka_is_lamp_pos_on(void)        { return n3_get_exchanged_data(N3_PROP_LAMP_POS) > 0; }
static inline int     asuka_is_lamp_low_beam_on(void)   { return n3_get_exchanged_data(N3_PROP_LAMP_LOW) > 0; }
static inline int     asuka_is_lamp_high_beam_on(void)  { return n3_get_exchanged_data(N3_PROP_HIGH_BEAM) > 0; }
static inline int     asuka_is_lamp_fog_on(void)        { return n3_get_exchanged_data(N3_PROP_LAMP_FOG) > 0; }
static inline int     asuka_is_auto_light_on(void)      { return n3_get_exchanged_data(N3_PROP_AUTO_LIGHT) > 0; }
static inline int32_t asuka_get_beam_status(void)       { return n3_get_exchanged_data(N3_PROP_BEAM_STATUS); }
static inline uint8_t asuka_get_lamp_mask(void) {
    return (uint8_t)((asuka_is_lamp_pos_on() ? 1u : 0u) |
                     (asuka_is_lamp_low_beam_on() ? 2u : 0u) |
                     (asuka_is_lamp_high_beam_on() ? 4u : 0u) |
                     (asuka_is_lamp_fog_on() ? 8u : 0u));
}
static inline int     asuka_is_brake_on(void)           { return n3_get_exchanged_data(N3_PROP_BRAKE_ON) > 0; }
static inline int     asuka_is_e_brake_forbidden(void)  { return n3_get_exchanged_data(N3_PROP_E_BRAKE_FORBIDDEN) > 0; }
static inline int     asuka_is_abs_working(void)        { return n3_get_exchanged_data(N3_PROP_ABS_WORK_STATE) > 0; }
static inline int32_t asuka_get_abs_close_state(void)   { return n3_get_exchanged_data(N3_PROP_ABS_CLOSE_STATE); }
static inline int     asuka_is_cruise_on(void)          { return n3_get_exchanged_data(N3_PROP_CRUISE_ONOFF) > 0; }
static inline int     asuka_is_side_stand_down(void)    { return n3_get_exchanged_data(N3_PROP_SIDE_SUPPORT) > 0; }
static inline int32_t asuka_get_tcs_onoff_raw(void)     { return n3_get_exchanged_data(N3_PROP_TCS_ONOFF); }
static inline int     asuka_is_hac_plus_on(void)        { return n3_get_exchanged_data(N3_PROP_HAC_PLUS) > 0; }
static inline int32_t asuka_get_hdc_status(void)        { return n3_get_exchanged_data(N3_PROP_HDC_STATUS); }
static inline int     asuka_is_ramp_assist_on(void)     { return n3_get_exchanged_data(N3_PROP_DRIVE_RAMP_ASSIST) > 0; }
static inline int     asuka_is_push_forward_on(void)    { return n3_get_exchanged_data(N3_PROP_PUSH_FORWARD_MODE) > 0; }
static inline int     asuka_is_convoy_mode_on(void)     { return n3_get_exchanged_data(N3_PROP_CONVOY_MODE) > 0; }
static inline int     asuka_is_head_locked(void)        { return n3_get_exchanged_data(N3_PROP_HEAD_LOCK_STATUS) > 0; }

/* VCU Settings, Capability Bits & Audio */
static inline int     asuka_is_tcs_supported(void)      { return n3_get_exchanged_data(N3_PROP_TCS_SUPPORT) > 0; }
static inline int32_t asuka_get_screen_ctl_bool2(void)  { return n3_get_exchanged_data(N3_PROP_SCREEN_CTL_BOOL2); }
static inline int     asuka_is_abs_supported(void)      { return n3_get_exchanged_data(N3_PROP_ABS_SUPPORT) > 0; }
static inline int32_t asuka_get_abs_onoff(void)         { return n3_get_exchanged_data(N3_PROP_ABS_ONOFF); }
static inline int32_t asuka_get_nb_ctl_bool4(void)      { return n3_get_exchanged_data(N3_PROP_NB_CTL_BOOL4); }
static inline int     asuka_is_part_energy_mode(void)   { return n3_get_exchanged_data(N3_PROP_IS_PART_ENERGY) > 0; }
static inline int32_t asuka_get_energy_recover(void)    { return n3_get_exchanged_data(N3_PROP_ENERGY_RECOVER); }
static inline int32_t asuka_get_s_energy_recover(void)  { return n3_get_exchanged_data(N3_PROP_S_ENERGY_RECOVER); }
static inline int32_t asuka_get_app_set_data(void)      { return n3_get_exchanged_data(N3_PROP_APP_SET_DATA); }
static inline int32_t asuka_get_nb_ctl_bool7(void)      { return n3_get_exchanged_data(N3_PROP_NB_CTL_BOOL7); }
static inline int     asuka_is_seat_supported(void)     { return n3_get_exchanged_data(N3_PROP_SEAT_SUPPORT) > 0; }
static inline int     asuka_is_seat_disabled(void)      { return n3_get_exchanged_data(N3_PROP_DISABLE_SEAT) > 0; }
static inline int     asuka_is_side_disabled(void)      { return n3_get_exchanged_data(N3_PROP_DISABLE_SIDE) > 0; }
static inline int     asuka_is_slope_supported(void)    { return n3_get_exchanged_data(N3_PROP_SLOPE_SUPPORT) > 0; }
static inline int32_t asuka_get_slope_onoff(void)       { return n3_get_exchanged_data(N3_PROP_SLOPE_ONOFF); }
static inline int32_t asuka_get_nb_ctl_bool2(void)      { return n3_get_exchanged_data(N3_PROP_NB_CTL_BOOL2); }
static inline int32_t asuka_get_auto_shutdown(void)     { return n3_get_exchanged_data(N3_PROP_AUTO_SHUTDOWN); }
static inline int     asuka_is_bt_speaker_installed(void){ return n3_get_exchanged_data(N3_PROP_BT_SPK_INSTALL) > 0; }
static inline int32_t asuka_get_sound_wave_switch(void) { return n3_get_exchanged_data(N3_PROP_SOUND_SW); }
static inline int32_t asuka_get_sound_wave_level(void)  { return n3_get_exchanged_data(N3_PROP_SOUND_LVL); }
static inline int32_t asuka_get_imu_parking_status(void){ return n3_get_exchanged_data(N3_PROP_IMU_PARKING); }
static inline int32_t asuka_get_imu_status(void)        { return n3_get_exchanged_data(N3_PROP_IMU_STATUS); }

/* Tire Pressure Monitoring (TPMS) */
static inline int32_t asuka_get_tpms_front_pressure(void){ return n3_get_exchanged_data(N3_PROP_TPMS_FRONT_PRESSURE); }
static inline int32_t asuka_get_tpms_rear_pressure(void) { return n3_get_exchanged_data(N3_PROP_TPMS_REAR_PRESSURE); }
static inline int32_t asuka_get_tpms_front_temp(void)    { return n3_get_exchanged_data(N3_PROP_TPMS_FRONT_TEMP); }
static inline int32_t asuka_get_tpms_rear_temp(void)     { return n3_get_exchanged_data(N3_PROP_TPMS_REAR_TEMP); }
static inline int32_t asuka_get_tpms_front_status(void)  { return n3_get_exchanged_data(N3_PROP_TPMS_FRONT_STATUS); }
static inline int32_t asuka_get_tpms_rear_status(void)   { return n3_get_exchanged_data(N3_PROP_TPMS_REAR_STATUS); }
static inline int32_t asuka_get_tpms_error_code(void)    { return n3_get_exchanged_data(N3_PROP_TPMS_ERROR_CODE); }

/* IMU Attitude & Thermal Sensors */
static inline int32_t asuka_get_gyro_pitch(void)        { return n3_get_exchanged_data(N3_PROP_GYRO_PITCH); }
static inline int32_t asuka_get_gyro_roll(void)         { return n3_get_exchanged_data(N3_PROP_GYRO_ROLL); }
static inline int32_t asuka_get_gyro_status(void)       { return n3_get_exchanged_data(N3_PROP_GYRO_STATUS); }
static inline int32_t asuka_get_vcu_temp(void)          { return n3_get_exchanged_data(N3_PROP_VCU_TEMP); }
static inline int32_t asuka_get_cpu_temp(void)          { return n3_get_exchanged_data(N3_PROP_CPU_TEMP); }
static inline int32_t asuka_get_tft_ntc_temp(void)      { return n3_get_exchanged_data(N3_PROP_TFT_NTC_TEMP); }
static inline int32_t asuka_get_bt_temp(void)           { return n3_get_exchanged_data(N3_PROP_BT_TEMP); }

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

/* System, Connectivity, Flags & Projection */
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
static inline int32_t asuka_get_tft_upg_progress(void)  { return n3_get_exchanged_data(N3_PROP_TFT_UPG_PROGRESS); }
static inline int32_t asuka_get_bike_state_bool1(void)  { return n3_get_exchanged_data(N3_PROP_BIKE_STATE_BOOL1); }
static inline int32_t asuka_get_vcu_support_feat(void)  { return n3_get_exchanged_data(N3_PROP_VCU_SUPPORT_FEAT); }
static inline int     asuka_is_repair_mode(void)        { return n3_get_exchanged_data(N3_PROP_REPAIR_MODE) > 0; }
static inline int32_t asuka_get_obd_status(void)        { return n3_get_exchanged_data(N3_PROP_OBD_STATUS); }
static inline int32_t asuka_get_gps_signal(void)        { return n3_get_exchanged_data(N3_PROP_GPS_SIGNAL); }
static inline int32_t asuka_get_gsm_signal(void)        { return n3_get_exchanged_data(N3_PROP_GSM_SIGNAL); }
static inline int32_t asuka_get_bt_unlock_status(void)  { return n3_get_exchanged_data(N3_PROP_BT_UNLOCK_STATUS); }
static inline int32_t asuka_get_nfc_learning_status(void){ return n3_get_exchanged_data(N3_PROP_NFC_LEARNING_STATUS); }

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

/* Verified Stock 1945 Weather Properties (table 0x402E69D4..0x402E7214, renderer 0x4004950A) */
#ifndef N3_PROP_WEATHER_WARN
#define N3_PROP_WEATHER_WARN        0x02985301u  /* weather_warn */
#endif
#ifndef N3_PROP_WEATHER_SIGN
#define N3_PROP_WEATHER_SIGN        0x04F89F01u  /* weather_forecast_sign (1..17 valid; 0/255=nodata) */
#endif
#ifndef N3_PROP_WEATHER_DAY_NIGHT
#define N3_PROP_WEATHER_DAY_NIGHT   0x0500A001u  /* weather_forecast_sign_day_night (1=day, 0=night) */
#endif
#ifndef N3_PROP_WEATHER_TEMP
#define N3_PROP_WEATHER_TEMP        0x0508A101u  /* weather_forecast_tempreature (0..100 => raw-50 C; >100=nodata) */
#endif
#ifndef N3_PROP_WEATHER_UVI
#define N3_PROP_WEATHER_UVI         0x0510A201u  /* weather_forecast_uvi */
#endif
#ifndef N3_PROP_WEATHER_TIME
#define N3_PROP_WEATHER_TIME        0x0C40F704u  /* weather_latest_recived_time */
#endif

/* Exact stock 1945 weather icon & temperature decoder (matches 0x40049550..0x40049E4A):
 * Returns 1 if temperature is valid (*temp_c_out in [-50, +50]), 0 if no valid temp data.
 * *icon_idx_out is always in 0..20 (w00.png=nodata, w01..w20=stock weather icons). */
static inline int asuka_weather_decode(int32_t raw_sign, int32_t raw_dn, int32_t raw_temp,
                                       uint8_t *icon_idx_out, int8_t *temp_c_out) {
    uint8_t idx = 0u;
    int sign_ok = (raw_sign >= 1 && raw_sign <= 17);
    if (sign_ok) {
        int day = ((raw_dn & 0xFF) == 1);
        if (raw_sign == 1)      idx = day ? 1u : 2u;
        else if (raw_sign == 2) idx = day ? 3u : 4u;
        else if (raw_sign == 3) idx = 5u;
        else if (raw_sign == 4) idx = day ? 6u : 7u;
        else                    idx = (uint8_t)(raw_sign + 3);
    }
    if (icon_idx_out) *icon_idx_out = idx;
    /* Guard uninitialized all-zero RAM (raw_temp==0 && !sign_ok) from displaying fake -50 C. */
    int temp_ok = (raw_temp >= 0 && raw_temp <= 100 && (raw_temp != 0 || sign_ok));
    if (temp_c_out) *temp_c_out = temp_ok ? (int8_t)(raw_temp - 50) : (int8_t)-128;
    return temp_ok;
}

#endif /* ASUKA_VEHICLE_STATE_H */
