/*
 * ASUKA-OS3-V18 (V18-02): Dedicated Charging Page
 *
 * - Pure black background, large SOC digits (reusing built-in speed/SOC sprites),
 *   short charging status, progress bar, and optional remaining time / voltage.
 * - Stock 1945 N3_PROP_CHARGE_TIME (0x05E0AF02) unit verified at 0x40045264: minutes
 *   (DIVU/REMU 60). Valid range: 1..2880 min; 0 / negative / >= 0xFFFE collapsed.
 * - Voltage shown only when voltage_dv >= 0; missing fields collapse cleanly.
 * - Zero extra .bss ARGB buffers: reuses g_px_pool.hud.{dial,kw,rng} which are
 *   strictly mutually exclusive with the Home HUD while the charging page is shown.
 * - Lives on g_ui.root (below layer_top), so OTA, Boot Password, and High-Temp
 *   overlays on layer_top are NEVER occluded.
 */
#ifndef N3_CHARGE_VIEW_H
#define N3_CHARGE_VIEW_H

#include <stdint.h>

static int charge_time_valid(int32_t raw_min) {
    return (raw_min >= 1 && raw_min <= 2880) ? 1 : 0;
}

static __attribute__((noinline)) void charge_fmt_eta(char *buf, int32_t mins) {
    unsigned m = (unsigned)mins, h = m / 60u, rm = m % 60u;
    char *p = buf;
    if (h) {
        p = put_uint(p, h); *p++ = 'H';
        if (rm) { *p++ = ' '; p = put_uint(p, rm); *p++ = 'M'; }
    } else {
        p = put_uint(p, rm);
        *p++ = ' '; *p++ = 'M'; *p++ = 'I'; *p++ = 'N';
    }
    *p = 0;
}

static __attribute__((noinline)) void charge_fmt_volt(char *buf, int dv) {
    char *p = put_uint(buf, (unsigned)dv / 10u);
    *p++ = '.'; *p++ = (char)('0' + (dv % 10)); *p++ = ' '; *p++ = 'V'; *p = 0;
}

#ifndef N3_CHARGE_VIEW_HOST_TEST

ARGB_FIELD_BUF(chg_status, g_px_pool.hud.chg.status, 144, 13);
ARGB_FIELD_BUF(chg_eta,    g_px_pool.hud.chg.eta,     64, 13);
ARGB_FIELD_BUF(chg_volt,   g_px_pool.hud.chg.volt,    56, 13);

typedef struct {
    lv_obj_t *box;
    lv_obj_t *ico;
    lv_obj_t *status_img;
    lv_obj_t *dig[3];
    lv_obj_t *pct_img;
    lv_obj_t *bar_bg;
    lv_obj_t *bar_fg;
    lv_obj_t *eta_img;
    lv_obj_t *volt_img;
    int visible;
    int last_soc;
    int last_mode;
    int last_eta;
    int last_dv;
} ChargeViewState;

static ChargeViewState g_chg_view;

static __attribute__((noinline)) void charge_view_init(lv_obj_t *parent) {
    if (g_chg_view.box || !parent) return;
    lv_obj_t *b = make_box(parent, 500, 0, 480, 272, 0u, 255u, 0, 0, 0, 0);
    if (!b) return;
    g_chg_view.box = b;
    g_chg_view.ico = make_img(b, 228, 26, PATH_TT_CHARGE);
    g_chg_view.status_img = make_img(b, 168, 56, &chg_status_fld);
    for (int i = 0; i < 3; i++) g_chg_view.dig[i] = make_img(b, 500, 92, PFX "s2_0.png");
    g_chg_view.pct_img = make_img(b, 500, 128, SOC_OK_PATHS[10]);
    g_chg_view.bar_bg = make_box(b, 120, 178, 240, 8, 0x1A222Cu, 255u, 4, 0, 0, 0);
    g_chg_view.bar_fg = make_box(b, 120, 178,   0, 8, 0x46EE96u, 255u, 4, 0, 0, 0);
    g_chg_view.eta_img = make_img(b, 500, 208, &chg_eta_fld);
    g_chg_view.volt_img = make_img(b, 500, 208, &chg_volt_fld);
}

static __attribute__((noinline)) void charge_view_hide(void) {
    if (!g_chg_view.visible) return;
    g_chg_view.visible = 0;
    if (g_chg_view.box) place(g_chg_view.box, 500, 0);
}

static __attribute__((noinline)) void charge_view_draw_soc(int soc, int valid) {
    int cnt = 0, d[3];
    if (valid) {
        if (soc < 0) soc = 0;
        if (soc > 100) soc = 100;
        if (soc >= 100) { d[0] = 1; d[1] = 0; d[2] = 0; cnt = 3; }
        else if (soc >= 10) { d[0] = soc / 10; d[1] = soc % 10; cnt = 2; }
        else { d[0] = soc; cnt = 1; }
    }
    unsigned fam = (cnt == 3) ? 1u : 0u;
    const uint8_t *adv = (cnt == 3) ? AOS_SPD3_ADV : AOS_SPD2_ADV;
    int tw = 24;
    for (int i = 0; i < cnt; i++) tw += adv[d[i]];
    int x = (480 - tw) / 2, y = (cnt == 3) ? 100 : 90;
    for (int i = 0; i < 3; i++) {
        if (!g_chg_view.dig[i]) continue;
        if (i < cnt) {
            lv_image_set_src(g_chg_view.dig[i], classic_digit(fam, (unsigned)d[i]));
            place(g_chg_view.dig[i], x, y);
            x += adv[d[i]];
        } else {
            place(g_chg_view.dig[i], 500, 92);
        }
    }
    if (g_chg_view.pct_img) place(g_chg_view.pct_img, cnt ? x + 3 : 500, y + (cnt == 3 ? 22 : 34));
    if (g_chg_view.bar_fg) {
        int bw = valid ? (soc * 240 + 50) / 100 : 0;
        if (valid && soc > 0 && bw < 6) bw = 6;
        uint32_t col = (soc >= 100) ? 0x46EE96u : (soc < 20 ? 0xFF6230u : 0x57E6C1u);
        n3_lv_set_size(g_chg_view.bar_fg, bw, 8);
        n3_lv_set_bg_color(g_chg_view.bar_fg, col, 255u);
    }
}

static __attribute__((noinline)) void charge_view_update(int soc, int soc_valid, int power_mode, int32_t eta_raw, int dv) {
    if (!g_chg_view.box) charge_view_init(g_ui.root);
    if (!g_chg_view.box) return;
    int entered = !g_chg_view.visible;
    if (entered) {
        g_chg_view.visible = 1;
        place(g_chg_view.box, 0, 0);
        g_chg_view.last_soc = g_chg_view.last_mode = g_chg_view.last_eta = g_chg_view.last_dv = -9;
    }

    int soc_key = soc_valid ? soc : -1;
    if (soc_key != g_chg_view.last_soc) {
        charge_view_draw_soc(soc, soc_valid);
        g_chg_view.last_soc = soc_key;
    }

    int mode = (soc_valid && soc >= 100) ? 2 : (power_mode == 2 ? 1 : 0);
    if (mode != g_chg_view.last_mode) {
        static const char *const labels[3] = { "PARKED CHARGE", "CHARGING", "FULLY CHARGED" };
        static const uint32_t cols[3] = { 0x9AD8FFu, 0x57E6C1u, 0x46EE96u };
        argb_draw_text(&chg_status_fld, labels[mode], cols[mode], 1);
        if (g_chg_view.status_img) lv_obj_invalidate(g_chg_view.status_img);
        g_chg_view.last_mode = mode;
    }

    int eta_key = (mode != 2 && charge_time_valid(eta_raw)) ? (int)eta_raw : -1;
    int dv_key = (dv >= 0) ? dv : -1;
    if (entered || eta_key != g_chg_view.last_eta || dv_key != g_chg_view.last_dv) {
        char buf[16];
        if (eta_key > 0 && eta_key != g_chg_view.last_eta) {
            charge_fmt_eta(buf, eta_key);
            argb_draw_text(&chg_eta_fld, buf, 0xDCE6F2u, 1);
            if (g_chg_view.eta_img) lv_obj_invalidate(g_chg_view.eta_img);
        }
        if (dv_key >= 0 && dv_key != g_chg_view.last_dv) {
            charge_fmt_volt(buf, dv_key);
            argb_draw_text(&chg_volt_fld, buf, voltage_tier_color(dv_key), 1);
            if (g_chg_view.volt_img) lv_obj_invalidate(g_chg_view.volt_img);
        }
        int ex = (eta_key > 0) ? (dv_key >= 0 ? 166 : 208) : 500;
        int vx = (dv_key >= 0) ? (eta_key > 0 ? 258 : 212) : 500;
        if (g_chg_view.eta_img)  place(g_chg_view.eta_img,  ex, 208);
        if (g_chg_view.volt_img) place(g_chg_view.volt_img, vx, 208);
        g_chg_view.last_eta = eta_key;
        g_chg_view.last_dv = dv_key;
    }
}

#endif /* N3_CHARGE_VIEW_HOST_TEST */
#endif /* N3_CHARGE_VIEW_H */
