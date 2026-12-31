/* Host unit test for OS3.4+ vehicle_state.h and GE2D Stage 1 read-only probe. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define VEHICLE_STATE_HOST_TEST 1
#define GE2D_HOST_TEST 1

typedef struct {
    uint32_t prop;
    int32_t  val;
} MockProp;

static MockProp g_mock[32];
static unsigned g_mock_n;

static void mock_reset(void) { g_mock_n = 0; }
static void mock_set(uint32_t prop, int32_t val) {
    for (unsigned i = 0; i < g_mock_n; i++) {
        if (g_mock[i].prop == prop) { g_mock[i].val = val; return; }
    }
    assert(g_mock_n < 32u);
    g_mock[g_mock_n].prop = prop;
    g_mock[g_mock_n].val  = val;
    g_mock_n++;
}

static int32_t n3_get_exchanged_data(uint32_t prop_id) {
    for (unsigned i = 0; i < g_mock_n; i++) {
        if (g_mock[i].prop == prop_id) return g_mock[i].val;
    }
    return 0;
}

#define ASUKA_VEHICLE_STATE_IMPLEMENTATION
#include "vehicle_state.h"
#include "ge2d_accel.h"

static void test_vehicle_state(void) {
    mock_reset();
    mock_set(N3_PROP_REVERSE_MODE,-1);
    mock_set(N3_PROP_PARKING_STATE,1);
    asuka_vehicle_state_poll(11,1,0);
    assert(!asuka_is_parking_gear() && !asuka_is_reverse_gear());
    mock_set(N3_PROP_BOOT_ANIMATION_MODE,123);
    mock_set(N3_PROP_LAST_POWER_MODE,3);
    mock_set(N3_PROP_BOOT_ANIMATION_IS_SHOWED,1);
    mock_set(N3_PROP_REMOTE_POWER_ON_COUNTDOWN,42);
    mock_set(N3_PROP_BT_UNLOCK_STATUS,-1);
    assert(asuka_get_boot_animation_mode()==123 && asuka_get_last_power_mode()==3);
    assert(asuka_get_boot_animation_is_showed()==1 && asuka_get_remote_power_on_countdown()==42);
    assert(asuka_get_bt_unlock_status()==-1);
    mock_reset();
    /* 1. Classic turn_left_light / turn_right_light */
    mock_set(N3_PROP_TURN_LEFT, 1);
    asuka_vehicle_state_poll(100u, 1, 0);
    assert(asuka_get_turn_signal_mask() == ASUKA_TURN_LEFT);
    assert(asuka_is_turn_left_on() == 1);
    assert(asuka_is_turn_right_on() == 0);
    assert(asuka_is_hazard_on() == 0);

    mock_set(N3_PROP_TURN_LEFT, 0);
    mock_set(N3_PROP_TURN_RIGHT, 1);
    asuka_vehicle_state_poll(200u, 1, 0);
    assert(asuka_get_turn_signal_mask() == ASUKA_TURN_RIGHT);
    assert(asuka_is_turn_left_on() == 0);
    assert(asuka_is_turn_right_on() == 1);

    /* 2. Fallback turn_light_work_status (0x02E05C01) */
    mock_reset();
    mock_set(N3_PROP_TURN_WORK_STATUS, 1);
    asuka_vehicle_state_poll(300u, 1, 1);
    assert(asuka_is_turn_left_on() == 1 && asuka_is_turn_right_on() == 0);

    mock_set(N3_PROP_TURN_WORK_STATUS, 2);
    asuka_vehicle_state_poll(400u, 1, 1);
    assert(asuka_is_turn_left_on() == 0 && asuka_is_turn_right_on() == 1);

    mock_set(N3_PROP_TURN_WORK_STATUS, 3);
    asuka_vehicle_state_poll(500u, 1, 1);
    assert(asuka_get_turn_signal_mask() == ASUKA_TURN_HAZARD);
    assert(asuka_is_hazard_on() == 1);

    /* 3. Parking (P) and Reverse (R) gear precedence */
    mock_reset();
    mock_set(N3_PROP_PARKING_STATE, 1);
    mock_set(N3_PROP_PARK_READY, 1);
    asuka_vehicle_state_poll(600u, 1, 0);
    assert(asuka_is_parking_raw() == 1);
    assert(asuka_is_parking_gear() == 1);
    assert(asuka_is_park_ready() == 1);
    assert(asuka_is_reverse_gear() == 0);

    /* Moving clears confirmed parking_active while parking_raw stays 1 */
    asuka_vehicle_state_poll(700u, 1, 1);
    assert(asuka_is_parking_raw() == 1);
    assert(asuka_is_parking_gear() == 0);

    /* Reverse takes precedence over parking_active */
    mock_set(N3_PROP_REVERSE_MODE, 1);
    asuka_vehicle_state_poll(800u, 1, 0);
    assert(asuka_is_reverse_gear() == 1);
    assert(asuka_is_parking_gear() == 0);

    /* 4. General telemetry getters */
    mock_set(N3_PROP_DISPLAY_SPEED, 425);
    mock_set(N3_PROP_BATTERY_SOC, 87);
    mock_set(N3_PROP_POWER_WATTS, (int32_t)(uint16_t)(int16_t)(-120));
    mock_set(N3_PROP_LAMP_POS, 1);
    mock_set(N3_PROP_HIGH_BEAM, 1);
    mock_set(N3_PROP_ERR_FLAG3, 2);
    assert(asuka_get_speed_01kmh() == 425);
    assert(asuka_get_battery_soc() == 87);
    assert(asuka_get_power_watts() == -120);
    assert(asuka_is_regen_active() == 1);
    assert(asuka_get_lamp_mask() == 0x05u);
    assert(asuka_is_ecu_fault() == 1);
}

static AsukaGeData make_valid_ge(int *lock_obj, int *ev_obj) {
    AsukaGeData ge;
    memset(&ge, 0, sizeof(ge));
    ge.lock        = lock_obj;
    ge.wait_event  = ev_obj;
    ge.ge_mode     = 1u;
    ge.hw_running  = 0u;
    ge.status      = 0u;
    ge.cmd_phys    = 0x40710000u;
    ge.base_phys   = 0x40710000u;
    ge.dither_phys = 0x40720000u;
    ge.total_size  = 0x780u;
    ge.empty_size  = 0x780;
    return ge;
}

static void test_ge2d_stage1_probe(void) {
    int dummy_lock = 1, dummy_ev = 1;
    AsukaGeData ge = make_valid_ge(&dummy_lock, &dummy_ev);

    /* 0. Host/QEMU probe skips hardware cleanly */
    memset(&g_ge2d, 0, sizeof(g_ge2d));
    assert(asuka_ge2d_stage1_probe(100u) == 0);
    assert(g_ge2d.probed == 1u && g_ge2d.stage1.qemu_skipped == 1u);
    assert(g_ge2d.stage1.stage1_ready == 0u && g_ge2d.hw_ready == 0u);
    assert(asuka_ge2d_can_use_hw() == 0);

    /* 1. Valid snapshot (SID 0x101 and 0x102) -> stage1_ready=1, hw_ready stays 0 */
    memset(&g_ge2d, 0, sizeof(g_ge2d));
    g_ge2d.stage1.queue_abi_ok = 1u;
    assert(asuka_ge2d_stage1_probe_from(&ge, 0x00010000u, ASUKA_D13X_SID_VER_EXPECT, 1234u) == 1);
    assert(g_ge2d.stage1.stage1_ready == 1u && g_ge2d.hw_ready == 0u);
    assert(g_ge2d.stage1.lock_ok == 1u && g_ge2d.stage1.event_ok == 1u);
    assert(g_ge2d.stage1.cmd_phys == 0x40710000u && g_ge2d.stage1.total_size == 0x780u);

    assert(asuka_ge2d_stage1_probe_from(&ge, 0x00010000u, ASUKA_D13X_SID_VER_REV102, 1235u) == 1);
    assert(g_ge2d.stage1.stage1_ready == 1u && g_ge2d.hw_ready == 0u);

    /* 2. SID mismatch */
    assert(asuka_ge2d_stage1_probe_from(&ge, 0x00010000u, 0x00000100u, 1236u) == 0);
    assert(g_ge2d.stage1.stage1_ready == 0u);
    assert(asuka_ge2d_stage1_probe_from(&ge, 0x00010000u, 0xDEADBEEFu, 1237u) == 0);
    assert(g_ge2d.stage1.stage1_ready == 0u);

    /* 3. Busy (hw_running=1 or status!=0) */
    ge = make_valid_ge(&dummy_lock, &dummy_ev);
    ge.hw_running = 1u;
    assert(asuka_ge2d_stage1_probe_from(&ge, 0x00010000u, ASUKA_D13X_SID_VER_EXPECT, 1238u) == 0);
    assert(g_ge2d.stage1.stage1_ready == 0u && g_ge2d.stage1.hw_running == 1u);

    ge = make_valid_ge(&dummy_lock, &dummy_ev);
    ge.status = ASUKA_GE_STATUS_BUSY;
    assert(asuka_ge2d_stage1_probe_from(&ge, 0x00010000u, ASUKA_D13X_SID_VER_EXPECT, 1239u) == 0);
    assert(g_ge2d.stage1.stage1_ready == 0u);

    /* 4. NULL pointer */
    assert(asuka_ge2d_stage1_probe_from(NULL, 0x00010000u, ASUKA_D13X_SID_VER_EXPECT, 1240u) == 0);
    assert(g_ge2d.stage1.stage1_ready == 0u);

    /* 5. Capacity errors (total_size==0, empty_size<0, empty_size>total_size) */
    ge = make_valid_ge(&dummy_lock, &dummy_ev);
    ge.total_size = 0u; ge.empty_size = 0;
    assert(asuka_ge2d_stage1_probe_from(&ge, 0x00010000u, ASUKA_D13X_SID_VER_EXPECT, 1241u) == 0);
    assert(g_ge2d.stage1.stage1_ready == 0u);

    ge = make_valid_ge(&dummy_lock, &dummy_ev);
    ge.empty_size = -1;
    assert(asuka_ge2d_stage1_probe_from(&ge, 0x00010000u, ASUKA_D13X_SID_VER_EXPECT, 1242u) == 0);
    assert(g_ge2d.stage1.stage1_ready == 0u);

    ge = make_valid_ge(&dummy_lock, &dummy_ev);
    ge.empty_size = (int32_t)(ge.total_size + 4u);
    assert(asuka_ge2d_stage1_probe_from(&ge, 0x00010000u, ASUKA_D13X_SID_VER_EXPECT, 1243u) == 0);
    assert(g_ge2d.stage1.stage1_ready == 0u);

    /* 6. Queue ABI mismatch (queue_abi_ok == 0) */
    ge = make_valid_ge(&dummy_lock, &dummy_ev);
    g_ge2d.stage1.queue_abi_ok = 0u;
    assert(asuka_ge2d_stage1_probe_from(&ge, 0x00010000u, ASUKA_D13X_SID_VER_EXPECT, 1244u) == 0);
    assert(g_ge2d.stage1.stage1_ready == 0u);
    g_ge2d.stage1.queue_abi_ok = 1u;

    /* 7. Missing event or lock */
    ge = make_valid_ge(&dummy_lock, &dummy_ev);
    ge.wait_event = NULL;
    assert(asuka_ge2d_stage1_probe_from(&ge, 0x00010000u, ASUKA_D13X_SID_VER_EXPECT, 1245u) == 0);
    assert(g_ge2d.stage1.stage1_ready == 0u && g_ge2d.stage1.event_ok == 0u);

    ge = make_valid_ge(&dummy_lock, &dummy_ev);
    ge.lock = NULL;
    assert(asuka_ge2d_stage1_probe_from(&ge, 0x00010000u, ASUKA_D13X_SID_VER_EXPECT, 1246u) == 0);
    assert(g_ge2d.stage1.stage1_ready == 0u && g_ge2d.stage1.lock_ok == 0u);

    /* 8. Invalid version ID (0 or 0xFFFFFFFF) */
    ge = make_valid_ge(&dummy_lock, &dummy_ev);
    assert(asuka_ge2d_stage1_probe_from(&ge, 0u, ASUKA_D13X_SID_VER_EXPECT, 1247u) == 0);
    assert(asuka_ge2d_stage1_probe_from(&ge, 0xFFFFFFFFu, ASUKA_D13X_SID_VER_EXPECT, 1248u) == 0);
}

int main(void) {
    test_vehicle_state();
    test_ge2d_stage1_probe();
    printf("OS34_STAGE1_AND_VEHICLE_STATE_TESTS_PASS\n");
    return 0;
}
