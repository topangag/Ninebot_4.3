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

#ifdef N3_CHARGE_VIEW_HOST_TEST
static __attribute__((noinline)) void charge_fmt_volt(char *buf, int dv) {
    char *p = put_uint(buf, (unsigned)dv / 10u);
    *p++ = '.'; *p++ = (char)('0' + (dv % 10)); *p++ = ' '; *p++ = 'V'; *p = 0;
}
#endif

#ifndef N3_CHARGE_VIEW_HOST_TEST

/* chg_status/eta/volt_fld backed by BootHeapBlock.fld[5..7] */

typedef struct {
    lv_obj_t *box;
    lv_obj_t *ico;
    lv_obj_t *status_img;
    lv_obj_t *dig[3];
    lv_obj_t *pct_img;
    lv_obj_t *bar_bg;
    lv_obj_t *bar_fg, *spark;
    int last_phase;
    lv_obj_t *eta_img;
    lv_obj_t *volt_img;
    int visible;
    int last_soc;
    int last_mode;
    int last_eta;
    int last_dv;
} ChargeViewState;

#ifdef ASUKA_RT_HEAP
#define g_chg_view_p ((ChargeViewState *)g_rt[RT_chg_view])
#define g_chg_view (*g_chg_view_p)
#else
static ChargeViewState g_chg_view;
#endif

static __attribute__((noinline)) void charge_view_init(lv_obj_t *parent) {
    ChargeViewState *c = &g_chg_view;
    if (c->box || !parent) return;
    lv_obj_t *b = make_box(parent, 500, 0, 480, 272, 0u, 255u, 0, 0, 0, 0);
    if (!b) return;
    c->box = b;
    c->ico = make_img(b, 228, 26, aos_pfx(PATH_TT_CHARGE));
    c->status_img = make_img(b, 168, 56, &chg_status_fld);
    for (int i = 0; i < 3; i++) c->dig[i] = make_img(b, 500, 92, classic_digit(0u, 0u));
    c->pct_img = make_img(b, 500, 128, classic_digit(2u, 10u));
    c->bar_bg = mk_b(b, 120, 178, 240, 8, 0x1A222Cu, 255u, 4);
    c->bar_fg = mk_b(b, 120, 178,   0, 8, 0x46EE96u, 255u, 4);
    c->spark  = mk_b(b, 500, 179,   6, 6, 0xFFFFFFu, 225u, 3);
    c->eta_img = make_img(b, 500, 208, &chg_eta_fld);
    c->volt_img = make_img(b, 500, 208, &chg_volt_fld);
}

static __attribute__((noinline)) void charge_view_hide(void) {
    ChargeViewState *c = &g_chg_view;
    if (!c->visible) return;
    c->visible = 0;
    if (c->box) hide_obj(c->box);
}

static __attribute__((noinline)) void charge_view_draw_soc(int soc, int valid) {
    ChargeViewState *c = &g_chg_view;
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
    int x = (480 - tw) >> 1, y = (cnt == 3) ? 100 : 90;
    for (int i = 0; i < 3; i++) {
        if (!c->dig[i]) continue;
        if (i < cnt) {
            lv_image_set_src(c->dig[i], classic_digit(fam, (unsigned)d[i]));
            place(c->dig[i], x, y);
            x += adv[d[i]];
        } else {
            place(c->dig[i], 500, 92);
        }
    }
    if (c->pct_img) place(c->pct_img, cnt ? x + 3 : 500, y + (cnt == 3 ? 22 : 34));
    if (c->bar_fg) {
        int bw = valid ? (soc * 240 + 50) / 100 : 0;
        if (valid && soc > 0 && bw < 6) bw = 6;
        uint32_t col = (soc >= 100) ? 0x46EE96u : (soc < 20 ? 0xFF6230u : 0x57E6C1u);
        n3_lv_set_size(c->bar_fg, bw, 8);
        n3_lv_set_bg_color(c->bar_fg, col, 255u);
    }
}

static __attribute__((noinline)) void charge_view_update(int soc, int soc_valid, int power_mode, int32_t eta_raw, int dv) {
    ChargeViewState *c = &g_chg_view;
    if (!c->box) charge_view_init(g_ui.root);
    if (!c->box) return;
    int entered = !c->visible;
    if (entered) {
        c->visible = 1;
        place(c->box, 0, 0);
        c->last_soc = c->last_mode = c->last_eta = c->last_dv = -9;
    }

    /* Bounded 30 Hz update. Never extend the illuminated part beyond SOC. */
    int phase=(soc_valid && soc>=100)?-1:(int)((N3_RT_TICK_MS%1600u)*30u/1000u);
    if(entered || phase!=c->last_phase || c->last_soc!=(soc_valid?soc:-1)){
        c->last_phase=phase;
        int rise=phase<0?0:(phase<24?phase:48-phase)/3;
        if(c->ico)place(c->ico,228,26-rise);
        int span=(soc*240+50)/100-8;
        if(c->spark)place(c->spark,
            soc_valid && phase>=0 && span>0 ? 121+phase*span/47 : 500,179);
        wake_refresh=1;
    }
    int soc_key = soc_valid ? soc : -1;
    if (soc_key != c->last_soc) {
        charge_view_draw_soc(soc, soc_valid);
        c->last_soc = soc_key;
    }

    int mode = (soc_valid && soc >= 100) ? 2 : (power_mode == 2 ? 1 : 0);
    if (mode != c->last_mode) {
        static const char *const labels[3] = { "PARKED CHARGE", "CHARGING", "FULLY CHARGED" };
        static const uint32_t cols[3] = { 0x9AD8FFu, 0x57E6C1u, 0x46EE96u };
        argb_draw_text(&chg_status_fld, labels[mode], cols[mode], 1);
        if (c->status_img) lv_obj_invalidate(c->status_img);
        c->last_mode = mode;
    }

    int eta_key = (mode != 2 && charge_time_valid(eta_raw)) ? (int)eta_raw : -1;
    int dv_key = (dv >= 0) ? dv : -1;
    if (entered || eta_key != c->last_eta || dv_key != c->last_dv) {
        char buf[16];
        if (eta_key > 0 && eta_key != c->last_eta) {
            charge_fmt_eta(buf, eta_key);
            argb_draw_text(&chg_eta_fld, buf, 0xDCE6F2u, 1);
            if (c->eta_img) lv_obj_invalidate(c->eta_img);
        }
        if (dv_key >= 0 && dv_key != c->last_dv) {
            charge_fmt_volt(buf, dv_key);
            argb_draw_text(&chg_volt_fld, buf, voltage_tier_color(dv_key), 1);
            if (c->volt_img) lv_obj_invalidate(c->volt_img);
        }
        int ex = (eta_key > 0) ? (dv_key >= 0 ? 166 : 208) : 500;
        int vx = (dv_key >= 0) ? (eta_key > 0 ? 258 : 212) : 500;
        if (c->eta_img)  place(c->eta_img,  ex, 208);
        if (c->volt_img) place(c->volt_img, vx, 208);
        c->last_eta = eta_key;
        c->last_dv = dv_key;
    }
}

#endif /* N3_CHARGE_VIEW_HOST_TEST */
#endif /* N3_CHARGE_VIEW_H */
