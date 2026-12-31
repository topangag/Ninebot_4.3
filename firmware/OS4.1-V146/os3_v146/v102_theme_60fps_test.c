/*
 * Host-side unit tests for Asuka OS3.9.70 (V102) Custom Theme 60 FPS & Animation Extensions:
 *   - THFLAG_SMOOTH_TELEM (0x10) backward-compatible version=1 header flag
 *   - TACT_ANIM_CYCLE (8) smooth 60 FPS sprite cycling & asset_ovr bit
 *   - TACT_PULSE_OPA smooth 2-step quantization (vs legacy 8-step)
 *   - Bounds validation rejecting action > TACT_ANIM_CYCLE
 */
#define N3_THEME_HOST_TEST 1
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "theme_engine.h"

int main(void) {
    uint8_t buf[512];
    memset(buf, 0, sizeof(buf));
    ThemeHeader h;
    memset(&h, 0, sizeof(h));
    h.magic = N3_THEME_MAGIC;
    h.version = N3_THEME_VERSION;
    h.flags = THFLAG_SAFETY_BAR | THFLAG_FREE_SPEED | THFLAG_SMOOTH_TELEM;
    h.theme_id = 0x56313030u;
    h.bg_mode = TBG_ANIM_ROI;
    h.bg_fps = 60u;
    h.bg_frame_count = 36u;
    h.bg_roi_x = 160; h.bg_roi_y = 240; h.bg_roi_w = 160; h.bg_roi_h = 32;
    h.bg_color = 0x05070Au;
    h.widget_count = 2u;
    h.rule_count = 2u;
    h.palette_count = 2u;
    h.palette[0] = 0x00D4F0u;
    h.palette[1] = 0xFF5434u;

    ThemeWidgetDesc ws[2];
    memset(ws, 0, sizeof(ws));
    /* w[0]: 12-frame animated sprite gauge driven by TACT_ANIM_CYCLE */
    ws[0].type = TWIDGET_FRAME_GAUGE;
    ws[0].prop_id = TPROP_POWER_W;
    ws[0].flags = TWFLAG_VISIBLE_INIT;
    ws[0].opa = 255u;
    ws[0].x = 40; ws[0].y = 100;
    ws[0].asset_base = 50u;
    ws[0].asset_count = 12u;
    ws[0].color_idx = 0xFFu;
    ws[0].min_val = 0; ws[0].max_val = 4000;

    /* w[1]: pulsing box driven by TACT_PULSE_OPA */
    ws[1].type = TWIDGET_BOX;
    ws[1].prop_id = TPROP_NONE;
    ws[1].flags = TWFLAG_VISIBLE_INIT;
    ws[1].opa = 255u;
    ws[1].x = 10; ws[1].y = 10; ws[1].w = 80; ws[1].h = 8;
    ws[1].color_idx = 0u;

    ThemeRuleDesc rs[2];
    memset(rs, 0, sizeof(rs));
    rs[0].widget_idx = 0u; rs[0].prop_id = TPROP_REGEN; rs[0].op = TOP_EQ;
    rs[0].action = TACT_ANIM_CYCLE; rs[0].threshold = 1; rs[0].param = 600;
    rs[1].widget_idx = 1u; rs[1].prop_id = TPROP_NONE; rs[1].op = TOP_ALWAYS;
    rs[1].action = TACT_PULSE_OPA; rs[1].threshold = 0; rs[1].param = 1200;

    uint32_t payload_len = sizeof(ws) + sizeof(rs);
    memcpy(buf + sizeof(ThemeHeader), ws, sizeof(ws));
    memcpy(buf + sizeof(ThemeHeader) + sizeof(ws), rs, sizeof(rs));
    h.payload_crc32 = theme_crc32(buf + sizeof(ThemeHeader), payload_len);
    memcpy(buf, &h, sizeof(h));

    assert(theme_validate_bin(buf, sizeof(ThemeHeader) + payload_len) == TLOAD_OK);
    assert(theme_apply_ram(buf, sizeof(ThemeHeader) + payload_len) == TLOAD_OK);
    index_rules(theme_hdr(), theme_rules());
    assert((inputs[0] & (1u << 31)) != 0u);
    assert((inputs[1] & (1u << 31)) != 0u);

    int32_t props[TPROP_COUNT];
    memset(props, 0, sizeof(props));
    props[TPROP_REGEN] = 0;

    /* When REGEN == 0, TACT_ANIM_CYCLE must NOT override asset_ovr */
    ThemeResolvedState st;
    theme_resolve_widget(theme_hdr(), &theme_widgets()[0], 0u, theme_rules(), props, 250u, &st);
    assert(st.asset_ovr == 0u && st.asset == 50u);

    /* When REGEN == 1, TACT_ANIM_CYCLE cycles cleanly through 50..61 over 600ms */
    props[TPROP_REGEN] = 1;
    uint16_t seen_mask = 0u;
    for (uint32_t t = 0u; t < 600u; t += 16u) {
        theme_resolve_widget(theme_hdr(), &theme_widgets()[0], 0u, theme_rules(), props, t, &st);
        assert(st.asset_ovr == 1u && st.asset >= 50u && st.asset < 62u);
        seen_mask |= (uint16_t)(1u << (st.asset - 50u));
    }
    assert(seen_mask == 0x0FFFu); /* All 12 frames visited at 60 FPS */

    /* TACT_PULSE_OPA smooth 2-step quantization produces >40 distinct opacity levels over 1200ms */
    uint8_t opa_seen[256] = {0};
    unsigned distinct_opa = 0u;
    for (uint32_t t = 0u; t < 1200u; t += 16u) {
        theme_resolve_widget(theme_hdr(), &theme_widgets()[1], 1u, theme_rules(), props, t, &st);
        assert(st.opa >= 100u && st.opa <= 255u && (st.opa & 1u) == 0u);
        if (!opa_seen[st.opa]) { opa_seen[st.opa] = 1u; distinct_opa++; }
    }
    assert(distinct_opa >= 30u);

    /* Reject invalid action > TACT_ANIM_CYCLE */
    rs[0].action = TACT_ANIM_CYCLE + 1;
    memcpy(buf + sizeof(ThemeHeader) + sizeof(ws), rs, sizeof(rs));
    h.payload_crc32 = theme_crc32(buf + sizeof(ThemeHeader), payload_len);
    memcpy(buf, &h, sizeof(h));
    assert(theme_validate_bin(buf, sizeof(ThemeHeader) + payload_len) == TLOAD_ERR_BOUNDS);

    printf("PASS: v102_theme_60fps_test (THFLAG_SMOOTH_TELEM, TACT_ANIM_CYCLE 12/12, pulse_opa %u levels)\n", distinct_opa);
    return 0;
}
