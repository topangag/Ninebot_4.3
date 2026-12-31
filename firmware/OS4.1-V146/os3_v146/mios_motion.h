/*
 * Asuka OS3.9.85 (V117): Built-in MiOS Wing-B ("双翼游标" + Synchronized Lean Arcs)
 *
 * Compact table-driven RV32C implementation of design/ride-motion/wing-b.md:
 *   - Non-blocking producer freshness tap on stock 1945 exchanged_data (0x04E09C01, 0x03F07E01)
 *   - Independent per-channel validity, 2-sample startup/recovery gate, adaptive timeout
 *     max(300ms, 3*period), time-based IIR (tau_G=65ms, tau_roll=90ms), and hysteresis
 *   - Pre-rendered Wing-B G-force sprites in clipped (344, 166, 124x76)
 *   - Two lazy-heap 44x134 I4 strips (6 KiB total, freed on hide) for synchronized tilted arcs
 *     + ice-cyan lean highlight + continuous local-space 12-cell segmented speed rails
 *   - Lean angle text + 8 directional chevrons centered at (240, 198) above animated road ROI
 */
#ifndef ASUKA_OS3_MIOS_MOTION_H
#define ASUKA_OS3_MIOS_MOTION_H

#include <stdint.h>

#define MIOS_AID_ARC_L_0      189u
#define MIOS_AID_ARC_R_0      190u
#define MIOS_AID_G_SHADE      191u
#define MIOS_AID_G_SCALE      192u
#define MIOS_AID_G_NA         193u
#define MIOS_AID_G_WING_POS   194u
#define MIOS_AID_G_WING_NEG   195u
#define MIOS_AID_G_WING_ZERO  196u
#define MIOS_AID_G_DIG_BASE   197u
#define MIOS_AID_CHEV_L_BASE  210u
#define MIOS_AID_CHEV_R_BASE  215u
#define MIOS_AID_LEAN_ZERO    220u
#define MIOS_AID_LEAN_L       221u
#define MIOS_AID_LEAN_R       222u
#define MIOS_AID_LEAN_DEG     223u
#define MIOS_AID_LEAN_DIG     67u

#define MIOS_STRIP_W          44u
#define MIOS_STRIP_H          134u
#define MIOS_STRIP_STRIDE     22u
#define MIOS_STRIP_BYTES      (64u + MIOS_STRIP_STRIDE * MIOS_STRIP_H)

/* Unified LVGL object slots: 0..1=arc L/R, 2=g_box, 3=shade, 4=scale/na, 5=wing,
 * 6..10=g_dig[0..4], 11..12=chev L/R, 13..16=lean_tok[0..3] */
#define MIOS_MOT_OBJS         17u

#define MIOS_MOT_FL_PARK      1u
#define MIOS_MOT_FL_REV       2u
#define MIOS_MOT_FL_SPD_OK    4u
#define MIOS_MOT_FL_BLOCK     8u
#define MIOS_MOT_FL_SNAP      16u

typedef struct {
    volatile uint32_t seq[2];  /* 0=accel, 1=roll */
    volatile uint32_t ms[2];
    volatile int32_t  raw[2];
    uint8_t           hook_ok;
} MiosMotRxTap;

typedef struct {
    uint16_t tau_ms, enter_dz, exit_dz;
} MiosMotCfg;

typedef struct {
    uint32_t seen_seq;
    uint32_t last_rx_ms;
    uint16_t period_ms;
    uint8_t  consec, valid, in_dz, filt_init, stale, bad_code;
    int32_t  raw_val, filt_val, eff_val;
} MiosMotChan;

#define MIOS_SPD_HIST         16u
typedef struct {
    uint32_t t_ms[MIOS_SPD_HIST];
    uint16_t spd01[MIOS_SPD_HIST];
    uint8_t  head, count, zero_active, pad;
    uint32_t zero_since_ms;
    uint32_t seq;
} MiosSpdDiff;

typedef struct {
    MiosMotChan ch[2]; /* 0=acc (mG, speed diff), 1=roll (Q8 deg) */
    MiosSpdDiff spd_diff;
    uint8_t  active, tilted_active, last_arc_mode, last_shade_opa, dirty;
    uint32_t last_strip_key;
    /* Diagnostics for LOG2 pages 208 & 209 */
    int8_t   diag_raw[2];
    uint8_t  diag_gyro_st, diag_gear, diag_flags, log_dirty;
    uint16_t diag_imu_st, diag_spd01, diag_age[2];
    uint16_t redraw_strips, oom_fallbacks, peak_draw_us;
    uint32_t last_log_ms;
#if !defined(MIOS_MOTION_HOST_TEST) && !defined(N3_THEME_HOST_TEST) && !defined(ASUKA_OS3_HOST_TEST)
    lv_obj_t *o[MIOS_MOT_OBJS];
    int16_t   aid[MIOS_MOT_OBJS];
    int16_t   ox[MIOS_MOT_OBJS];
    int16_t   oy[MIOS_MOT_OBJS];
    ArgbField strip[2];
#endif
} MiosMotionState;

#ifdef ASUKA_RT_HEAP
static MiosMotionState *g_mios_mot_p;
#define g_mios_mot (*g_mios_mot_p)
#else
static MiosMotionState g_mios_mot;
#endif

static MiosMotRxTap g_mios_rx_tap;

/* Exact cubic Bezier P0=(80,76.5), P1=(96,122), P2=(96,140), P3=(80,185.5) offset from 80 in Q4 */
static const uint8_t mios_arc_dx_q4[56] = {
    192,192,192,191,191,190,189,188,187,185,184,182,180,178,176,173,
    171,168,166,163,160,156,153,150,146,143,139,135,131,127,123,119,
    115,110,106,101, 97, 92, 87, 82, 77, 72, 67, 62, 57, 52, 46, 41,
     36, 31, 25, 19, 14,  8,  3,  0
};

static const MiosMotCfg mios_mot_cfg[2] = {
    { 200u, 25u, 40u },   /* V126 G-force: tau=200ms, enter=0.025G, exit=0.040G (mG) */
    { 90u, 205u, 384u },  /* Roll:         tau=90ms,  enter=0.8deg, exit=1.5deg (Q8) */
};

/* ---------- Pure Signal Decode, Filtering, Hysteresis & Geometry (Host-Testable) ---------- */
static __attribute__((noinline)) int32_t mios_sdiv_r(int32_t num, int32_t den) {
    int32_t h = den >> 1;
    return (num + (num >= 0 ? h : -h)) / den;
}

static inline int mios_mot_status_ok(int32_t gyro_st, int32_t imu_st) {
    if (gyro_st >= 1 && gyro_st <= 254) return 0;
    if (imu_st > 0 && (uint32_t)imu_st < 0xFFFFu) return 0;
    return 1;
}

static inline int mios_mot_decode_accel_mg(int32_t raw, int32_t *out_mg) {
    if ((uint32_t)raw > 255u) return 0;
    int8_t s = (int8_t)raw;
    if (s < -120 || s > 120) return 0;
    *out_mg = mios_sdiv_r((int32_t)s * 100000, 9807);
    return 1;
}

static inline void mios_spd_diff_reset(MiosSpdDiff *h) {
    h->head = h->count = h->zero_active = 0u;
    h->zero_since_ms = 0u;
}

/* V126: Real longitudinal acceleration from N3_PROP_DISPLAY_SPEED (0.1 km/h) over 250..400ms window.
 * g_mG = dv_01kmh * 2833 / dt_ms, clamped [-1000, +1000] mG; zeroed after >=300ms at speed==0. */
static __attribute__((noinline)) int mios_mot_diff_speed_mg(
    MiosSpdDiff *h, uint32_t now_ms, int32_t speed01, int spd_ok, int32_t *out_mg
) {
    if (!h || !spd_ok || speed01 < 0 || speed01 > 2500) {
        if (h) mios_spd_diff_reset(h);
        *out_mg = 0;
        return 0;
    }
    /* Push into sliding ring at >=40ms spacing so 16 slots span ~640ms even at 60Hz */
    if (!h->count) {
        h->t_ms[0] = now_ms; h->spd01[0] = (uint16_t)speed01;
        h->head = 0u; h->count = 1u;
    } else {
        uint32_t dt_last = (uint32_t)(now_ms - h->t_ms[h->head]);
        if (dt_last > 1500u) {
            h->t_ms[0] = now_ms; h->spd01[0] = (uint16_t)speed01;
            h->head = 0u; h->count = 1u;
        } else if (dt_last >= 40u) {
            h->head = (uint8_t)((h->head + 1u) & (MIOS_SPD_HIST - 1u));
            h->t_ms[h->head] = now_ms; h->spd01[h->head] = (uint16_t)speed01;
            if (h->count < MIOS_SPD_HIST) h->count++;
        }
    }
    if (speed01 == 0) {
        if (!h->zero_active) { h->zero_active = 1u; h->zero_since_ms = now_ms; }
        if ((uint32_t)(now_ms - h->zero_since_ms) >= 300u) { *out_mg = 0; return 1; }
    } else {
        h->zero_active = 0u;
    }
    /* Pick historical sample closest to 320ms ago inside [250..600]ms (fallback >=180ms) */
    int best_idx = -1;
    uint32_t best_err = 0xFFFFFFFFu;
    int fb_idx = -1;
    uint32_t fb_dt = 0u;
    for (uint8_t i = 0u; i < h->count; i++) {
        uint8_t idx = (uint8_t)((h->head + MIOS_SPD_HIST - i) & (MIOS_SPD_HIST - 1u));
        uint32_t dt = (uint32_t)(now_ms - h->t_ms[idx]);
        if (dt >= 250u && dt <= 600u) {
            uint32_t err = (dt > 320u) ? (dt - 320u) : (320u - dt);
            if (err < best_err) { best_err = err; best_idx = (int)idx; }
        } else if (dt >= 180u && dt <= 700u && dt > fb_dt) {
            fb_dt = dt; fb_idx = (int)idx;
        }
    }
    int pick = (best_idx >= 0) ? best_idx : fb_idx;
    if (pick < 0) { *out_mg = 0; return 1; }
    uint32_t dt = (uint32_t)(now_ms - h->t_ms[pick]);
    int32_t dv = speed01 - (int32_t)h->spd01[pick];
    int32_t g = mios_sdiv_r(dv * 2833, (int32_t)dt);
    if (g > 1000) g = 1000;
    if (g < -1000) g = -1000;
    *out_mg = g;
    return 1;
}

static inline int mios_mot_decode_roll_q8(int32_t raw, int32_t *out_q8) {
    if ((uint32_t)raw > 255u) return 0;
    int8_t r = (int8_t)raw;
    if (r < -90 || r > 90) return 0;
    *out_q8 = (int32_t)r << 8;
    return 1;
}

static inline int32_t mios_mot_iir_step(int32_t cur, int32_t tgt, uint32_t dt_ms, uint32_t tau_ms, int snap) {
    if (snap) return tgt;
    if (!dt_ms) return cur;
    if (dt_ms > 250u) dt_ms = 250u;
    int32_t d = tgt - cur;
    if (!d) return cur;
    int32_t step = (d * (int32_t)dt_ms) / (int32_t)(tau_ms + dt_ms);
    return cur + (step ? step : ((d > 0) ? 1 : -1));
}

static inline void mios_mot_chan_reset(MiosMotChan *c) {
    c->consec = c->valid = c->filt_init = c->stale = c->bad_code = 0u;
    c->in_dz = 1u;
    c->raw_val = c->filt_val = c->eff_val = 0;
}

/* flags_ok: bit0=raw_ok, bit1=status_ok, bit2=snap */
static __attribute__((noinline)) uint16_t mios_mot_chan_update(
    MiosMotChan *c, uint32_t now_ms, uint32_t dt_ms,
    uint32_t rx_seq, uint32_t rx_ms, int32_t decoded,
    uint32_t flags_ok, const MiosMotCfg *cfg
) {
    uint32_t age = rx_seq ? (uint32_t)(now_ms - rx_ms) : 0xFFFFu;
    if (age > 0xFFFFu) age = 0xFFFFu;
    int fresh = (rx_seq != 0u && rx_seq != c->seen_seq);
    if (fresh) {
        if (c->seen_seq) {
            uint32_t per = (uint32_t)(rx_ms - c->last_rx_ms);
            if (per >= 10u && per <= 500u)
                c->period_ms = c->period_ms ? (uint16_t)((c->period_ms * 3u + per) >> 2) : (uint16_t)per;
        }
        c->seen_seq = rx_seq;
        c->last_rx_ms = rx_ms;
    }
    uint32_t win = (c->period_ms > 100u) ? ((uint32_t)c->period_ms * 3u) : 300u;
    if (win > 1200u) win = 1200u;
    int is_stale = !rx_seq || ((uint32_t)(now_ms - c->last_rx_ms) > win);
    c->stale = (uint8_t)is_stale;
    c->bad_code = (uint8_t)((flags_ok & 3u) != 3u);
    if (is_stale || c->bad_code) {
        c->consec = c->valid = c->filt_init = 0u;
        c->in_dz = 1u;
        c->eff_val = 0;
        return (uint16_t)age;
    }
    if (fresh) {
        c->raw_val = decoded;
        if (c->consec < 255u) c->consec++;
    }
    if (c->consec < 2u) { c->valid = 0u; return (uint16_t)age; }
    c->filt_val = c->filt_init
        ? mios_mot_iir_step(c->filt_val, c->raw_val, dt_ms, cfg->tau_ms, (int)(flags_ok & 4u))
        : c->raw_val;
    c->filt_init = 1u;
    int32_t af = c->filt_val < 0 ? -c->filt_val : c->filt_val;
    if (c->in_dz ? (af > (int32_t)cfg->exit_dz) : (af < (int32_t)cfg->enter_dz)) c->in_dz ^= 1u;
    c->eff_val = c->in_dz ? 0 : c->filt_val;
    c->valid = 1u;
    return (uint16_t)age;
}

static inline int mios_mot_cursor_y(int32_t g_mg) {
    int32_t cl = g_mg > 1000 ? 1000 : (g_mg < -1000 ? -1000 : g_mg);
    return 204 - (int)mios_sdiv_r(28 * cl, 1000);
}
static inline int mios_mot_vis_angle_q8(int32_t roll_q8) {
    int32_t cl = roll_q8 > 12800 ? 12800 : (roll_q8 < -12800 ? -12800 : roll_q8);
    return (int)mios_sdiv_r(cl * 12, 100);
}
static inline uint8_t mios_mot_cyan_amt_q8(int32_t roll_q8) {
    int32_t a = roll_q8 < 0 ? -roll_q8 : roll_q8;
    return a >= 12800 ? 255u : (uint8_t)mios_sdiv_r(a * 255, 12800);
}
static inline uint8_t mios_mot_chev_count(int32_t roll_q8) {
    int32_t a = roll_q8 < 0 ? -roll_q8 : roll_q8;
    if (!a) return 0u;
    int c = 1 + (int)((a - 1) / 3200);
    return (uint8_t)(c > 4 ? 4 : c);
}
static inline int mios_mot_disp_deg(int32_t roll_q8) {
    return (int)mios_sdiv_r(roll_q8, 256);
}
static inline int mios_mot_disp_g_c(int32_t g_mg) {
    return (int)mios_sdiv_r(g_mg, 10);
}

/* ---------- Pure Integer I4 Inverse-Rotation Strip Rasterizer (44x134) ---------- */
static const uint32_t mios_strip_pal[16] = {
    0x00000000u, 0x40F3F8FFu, 0x80F3F8FFu, 0xC0F3F8FFu,
    0xFFF3F8FFu, 0x4077DCFFu, 0x8077DCFFu, 0xC077DCFFu,
    0xFF77DCFFu, 0xFF343945u, 0xFF565B64u, 0xFF121418u,
    0x2838BFFFu, 0x5838BFFFu, 0xFFFFFFFFu, 0x80343945u,
};

static __attribute__((noinline)) void mios_mot_raster_strip(
    uint8_t *buf, int side, int vis_ang_q8, uint8_t cyan_amt_q8, int fill_rows
) {
    static const uint8_t rail_c[8] = { 15u, 15u, 2u, 11u, 9u, 11u, 14u, 10u };
    uint32_t *wbuf = (uint32_t *)(void *)buf;
    for (unsigned i = 0u; i < 16u; i++) wbuf[i] = mios_strip_pal[i];
#ifdef ASUKA_RT_HEAP
    fx_zero(buf + 64u, MIOS_STRIP_BYTES - 64u);
#else
    for (unsigned i = 16u; i < MIOS_STRIP_BYTES / 4u; i++) wbuf[i] = 0u;
#endif
    uint8_t *px = buf + 64u;

    int32_t s_q12 = mios_sdiv_r(vis_ang_q8 * 286, 1024);
    int32_t c_q12 = 4096 - ((s_q12 * s_q12) >> 13);
    int32_t dx0 = (side < 0) ? (140 - 240) : (289 - 240);
    int32_t rx_lo = (side < 0) ? -1136 : 1072;
    int32_t rx_hi = rx_lo + 64;
    int32_t cyan_y_q4 = cyan_amt_q8 ? (880 - ((int32_t)cyan_amt_q8 * 1744) / 255) : 10000;
    int lit_ry0 = 107 - (fill_rows < 0 ? 0 : (fill_rows > 107 ? 107 : fill_rows));

    for (int j = 0; j < (int)MIOS_STRIP_H; j++) {
        int32_t dy = j - 67;
        int32_t lx_acc = dx0 * c_q12 + dy * s_q12;
        int32_t ly_acc = -dx0 * s_q12 + dy * c_q12;
        uint8_t *row = px + (unsigned)j * MIOS_STRIP_STRIDE;
        for (int i = 0; i < (int)MIOS_STRIP_W; i++) {
            int32_t lx = lx_acc >> 8, ly = ly_acc >> 8;
            lx_acc += c_q12; ly_acc -= s_q12;
            uint8_t col = 0u;
            if (lx >= rx_lo - 4 && lx < rx_hi + 4 && ly >= -848 && ly < 864) {
                int ry = (int)((ly + 848) >> 4);
                unsigned idx = ((unsigned)(lx >= rx_lo && lx < rx_hi) << 2) |
                               ((unsigned)(ry >= lit_ry0) << 1) |
                               (unsigned)(ry >= 8 && (ry % 9) == 8);
                col = rail_c[idx];
            }
            int iy = (int)(((ly < 0 ? -ly : ly) + 8) >> 4);
            if (iy <= 55) {
                int32_t dist = ((side < 0) ? -lx : lx) - (1280 + (int32_t)mios_arc_dx_q4[iy]);
                if (dist < 0) dist = -dist;
                if (cyan_amt_q8 && ly >= cyan_y_q4) {
                    if (dist <= 64)
                        col = (dist <= 28) ? (uint8_t)(dist <= 16 ? 8 : (8 - (dist - 11) / 6))
                                           : (dist <= 44 ? 13u : 12u);
                } else if (dist <= 30) {
                    col = (uint8_t)(dist <= 12 ? 4 : (4 - (dist - 7) / 6));
                }
            }
            if (col) row[i >> 1] |= (uint8_t)((i & 1) ? col : (col << 4));
        }
    }
}

#if !defined(MIOS_MOTION_HOST_TEST) && !defined(N3_THEME_HOST_TEST) && !defined(ASUKA_OS3_HOST_TEST)

static int mios_mot_exch_hook(uint32_t pid, int32_t *val_p) {
    int k = (pid == N3_PROP_GYRO_ROLL);
    g_mios_rx_tap.raw[k] = val_p ? (*val_p & 0xFF) : -1;
    g_mios_rx_tap.ms[k]  = N3_RT_TICK_MS;
    g_mios_rx_tap.seq[k]++;
    return 0;
}

static __attribute__((noinline)) void mios_mot_install_rx_hook(void) {
    if (g_mios_rx_tap.hook_ok) return;
    volatile uint8_t *ctx = (volatile uint8_t *)0x40435340u;
    uint16_t cnt = *(volatile uint16_t *)(ctx + 164u);
    uint8_t *ents = *(uint8_t *volatile *)(ctx + 156u);
    if (!ents || cnt < 160u) return;
    uint32_t fn = (uint32_t)(uintptr_t)mios_mot_exch_hook;
    int ok = 0;
    for (int k = 0; k < 2; k++) {
        uint32_t pid = k ? N3_PROP_GYRO_ROLL : N3_PROP_VEHICLE_ACCEL;
        uint32_t idx = (pid >> 8) & 0x7FFu;
        volatile uint32_t *e = (volatile uint32_t *)(void *)(ents + idx * 24u);
        if (idx < cnt && e[1] == pid && (!e[2] || e[2] == fn)) {
            e[2] = fn;
            if (e[2] == fn) ok++;
        }
    }
    if (ok == 2) g_mios_rx_tap.hook_ok = 1u;
}

static __attribute__((noinline)) void mios_mot_reset_caches(void) {
    MiosMotionState *m = g_mios_mot_p;
    if (!m) return;
    m->active = m->tilted_active = 0u;
    m->last_arc_mode = m->last_shade_opa = 0xFFu;
    for (unsigned i = 0u; i < MIOS_MOT_OBJS; i++) { m->aid[i] = -1; m->ox[i] = m->oy[i] = 0x7FFF; }
}

static __attribute__((noinline)) void mios_mot_reset_signals(void) {
    MiosMotionState *m = g_mios_mot_p;
    if (!m) return;
    mios_spd_diff_reset(&m->spd_diff);
    for (int k = 0; k < 2; k++) mios_mot_chan_reset(&m->ch[k]);
}

static __attribute__((noinline)) void mios_mot_hide(void) {
    MiosMotionState *m = g_mios_mot_p;
    if (!m) return;
    for (unsigned i = 0u; i < MIOS_MOT_OBJS; i++) {
        if (!m->o[i]) continue;
        if (i != 2u) clear_img(m->o[i]);
        else hide_obj(m->o[i]);
    }
    for (int k = 0; k < 2; k++) {
        if (m->strip[k].data) { PP_FREE((uint32_t)(uintptr_t)m->strip[k].data); m->strip[k].data = NULL; }
    }
    mios_mot_reset_caches();
    mios_mot_reset_signals();
}

static __attribute__((noinline)) void mios_mot_ensure_arcs(lv_obj_t *root) {
    MiosMotionState *m = g_mios_mot_p;
    if (!m || !root) return;
    for (int k = 0; k < 2; k++) if (!m->o[k]) m->o[k] = mk_img_h(root);
}

static __attribute__((noinline)) void mios_mot_put(unsigned i, int a, int x, int y) {
    MiosMotionState *m = g_mios_mot_p;
    lv_obj_t *obj = m->o[i];
    if (!obj) return;
    if (a < 0) {
        if (m->ox[i] != 500) { hide_obj(obj); m->ox[i] = 500; m->dirty = 1u; }
        return;
    }
    if (a > 0 && m->aid[i] != a) { lv_image_set_src(obj, mios_source((uint16_t)a)); m->aid[i] = (int16_t)a; m->dirty = 1u; }
    if (m->ox[i] != x || m->oy[i] != y) { place(obj, x, y); m->ox[i] = (int16_t)x; m->oy[i] = (int16_t)y; m->dirty = 1u; }
}

static __attribute__((noinline)) void mios_mot_set(unsigned i, int a) {
    static const int16_t fx[13] = { 140, 289, 344, 0, 0, 5, 58, 67, 76, 81, 90, 192, 266 };
    static const uint8_t fy[13] = {  64,  64, 166, 0, 0, 0, 29, 29, 29, 29, 29, 192, 192 };
    mios_mot_put(i, a, fx[i], fy[i]);
}

static __attribute__((noinline)) void mios_mot_lean_put(unsigned i, int a, int x) {
    mios_mot_put(i, a, x, 190);
}

static __attribute__((noinline)) void mios_mot_hide_range(unsigned lo, unsigned hi) {
    for (unsigned i = lo; i <= hi; i++) mios_mot_put(i, -1, 500, 0);
}

static __attribute__((noinline)) void mios_mot_tick(
    uint32_t now_ms, uint32_t dt_ms, int gear, int speed01, uint8_t fl
) {
    MiosMotionState *m = g_mios_mot_p;
    if (!m) return;
    mios_mot_install_rx_hook();
    int allow = (!(fl & (MIOS_MOT_FL_PARK | MIOS_MOT_FL_REV | MIOS_MOT_FL_BLOCK)) &&
                 (fl & MIOS_MOT_FL_SPD_OK) && (unsigned)gear < 6u);
#ifdef AOS_PCODE
    static const uint16_t pids[4] = {
        AOS_PCODE(N3_PROP_GYRO_STATUS), AOS_PCODE(N3_PROP_IMU_STATUS),
        AOS_PCODE(N3_PROP_VEHICLE_ACCEL), AOS_PCODE(N3_PROP_GYRO_ROLL)
    };
    int32_t pv[4];
    for (int i = 0; i < 4; i++)
        pv[i] = (i >= 2 && g_mios_rx_tap.seq[i - 2]) ? g_mios_rx_tap.raw[i - 2] : aos_thunk_get_prop_c(pids[i]);
#else
    static const uint32_t pids[4] = {
        N3_PROP_GYRO_STATUS, N3_PROP_IMU_STATUS, N3_PROP_VEHICLE_ACCEL, N3_PROP_GYRO_ROLL
    };
    int32_t pv[4];
    for (int i = 0; i < 4; i++)
        pv[i] = (i >= 2 && g_mios_rx_tap.seq[i - 2]) ? g_mios_rx_tap.raw[i - 2] : n3_get_exchanged_data(pids[i]);
#endif
    uint32_t st_ok = (uint32_t)mios_mot_status_ok(pv[0], pv[1]) << 1;
    uint32_t snap  = (fl & MIOS_MOT_FL_SNAP) ? 4u : 0u;

    if (!allow) {
        if (m->active) mios_mot_reset_signals();
        m->active = m->tilted_active = 0u;
    } else {
        m->active = 1u;
        { /* ch[0]: V126 real longitudinal G-force via speed differentiation */
            int32_t dec_g = 0;
            uint32_t g_ok = (uint32_t)mios_mot_diff_speed_mg(&m->spd_diff, now_ms, speed01,
                                                             (fl & MIOS_MOT_FL_SPD_OK) != 0, &dec_g);
            if (g_ok) m->spd_diff.seq++;
            m->diag_age[0] = mios_mot_chan_update(&m->ch[0], now_ms, dt_ms,
                m->spd_diff.seq, now_ms, dec_g,
                g_ok | 2u | snap, &mios_mot_cfg[0]);
        }
        { /* ch[1]: Roll channel unchanged (0x03F07E01) */
            int32_t dec_r = 0;
            uint32_t r_ok = (uint32_t)mios_mot_decode_roll_q8(pv[3], &dec_r);
            m->diag_age[1] = mios_mot_chan_update(&m->ch[1], now_ms, dt_ms,
                g_mios_rx_tap.seq[1], g_mios_rx_tap.ms[1], dec_r,
                r_ok | st_ok | snap, &mios_mot_cfg[1]);
        }
        int want = (m->ch[1].valid && m->ch[1].eff_val != 0 && !g_mios_fx.enter_active);
        if (want) {
            for (int k = 0; k < 2; k++) if (!m->strip[k].data) {
                uint8_t *p = (uint8_t *)(uintptr_t)PP_MALLOC(MIOS_STRIP_BYTES);
                if (p) {
                    ArgbField *f = &m->strip[k];
                    f->format = 0x0919u; f->w = MIOS_STRIP_W; f->h = MIOS_STRIP_H;
                    f->stride = MIOS_STRIP_STRIDE; f->size = MIOS_STRIP_BYTES; f->data = p;
                } else if (m->oom_fallbacks < 65535u) m->oom_fallbacks++;
            }
        }
        m->tilted_active = (uint8_t)(want && m->strip[0].data && m->strip[1].data);
    }
    g_mios_fx.tilted_hide = m->tilted_active;
    m->diag_raw[0] = (int8_t)pv[2];
    m->diag_raw[1] = (int8_t)pv[3];
    m->diag_gyro_st = (uint8_t)pv[0];
    m->diag_imu_st = (uint16_t)pv[1];
    if(m->diag_gear!=gear)m->log_dirty=1u;
    m->diag_gear=(uint8_t)gear;
    m->diag_spd01 = (uint16_t)(((fl & MIOS_MOT_FL_SPD_OK) && speed01 >= 0) ? speed01 : 0xFFFFu);
    uint8_t df = (uint8_t)((g_mios_rx_tap.hook_ok << 2) | ((fl & (MIOS_MOT_FL_PARK | MIOS_MOT_FL_REV)) ? 8u : 0u));
    for (int k = 0; k < 2; k++)
        df |= (uint8_t)((m->ch[k].valid << k) | (m->ch[k].stale << (4 + k)) | (m->ch[k].bad_code << (6 + k)));
    m->diag_flags = df;
    if (allow && (g_mios_rx_tap.seq[0] || g_mios_rx_tap.seq[1])) m->log_dirty = 1u;
}

static inline int mios_mot_is_anim_busy(void) {
    MiosMotionState *m = g_mios_mot_p;
    if (!m || !m->active) return 0;
    return (m->ch[0].valid && m->ch[0].filt_val != m->ch[0].raw_val) ||
           (m->ch[1].valid && m->ch[1].filt_val != m->ch[1].raw_val);
}

static __attribute__((noinline)) int mios_mot_render(int spd_x16, int force) {
    MiosMotionState *m = g_mios_mot_p;
    if (!m || !g_te.root || !g_theme.is_builtin) return 0;
    m->dirty = 0u;
    mios_mot_ensure_arcs(g_te.root);
    int enter_hide = (g_mios_fx.enter_active != 0u);

    /* 1. Arcs & synchronized speed rails */
    if (!enter_hide && m->tilted_active) {
        int32_t rv = m->ch[1].eff_val;
        int ang_q4 = (int)mios_sdiv_r(mios_mot_vis_angle_q8(rv), 16);
        uint8_t amt = mios_mot_cyan_amt_q8(rv);
        uint8_t cy0 = rv < 0 ? amt : 0u, cy1 = rv > 0 ? amt : 0u;
        int fr = spd_x16 > 0 ? (int)mios_sdiv_r(spd_x16 * 107, 1600) : 0;
        if (fr > 107) fr = 107;
        uint32_t key = (uint32_t)(uint8_t)ang_q4 | ((uint32_t)cy0 << 8) |
                       ((uint32_t)cy1 << 16) | ((uint32_t)fr << 24);
        if (force || m->last_arc_mode != 2u || m->last_strip_key != key) {
            uint32_t t0 = N3_RT_TICK_MS;
            for (int k = 0; k < 2; k++) {
                mios_mot_raster_strip(m->strip[k].data, k ? 1 : -1, ang_q4 << 4, k ? cy1 : cy0, fr);
                if (m->last_arc_mode != 2u || force) {
                    lv_image_set_src(m->o[k], &m->strip[k]);
                    m->aid[k] = -1;
                    int x = k ? 289 : 140;
                    place(m->o[k], x, 64);
                    m->ox[k] = (int16_t)x; m->oy[k] = 64;
                } else lv_obj_invalidate(m->o[k]);
            }
            uint32_t dt_ms = N3_RT_TICK_MS - t0;
            if (dt_ms > 65u) dt_ms = 65u;
            uint16_t dt_us = (uint16_t)(dt_ms * 1000u);
            if (dt_us > m->peak_draw_us) m->peak_draw_us = dt_us;
            m->redraw_strips++;
            m->last_arc_mode = 2u; m->last_strip_key = key; m->dirty = 1u;
        }
    } else if (force || m->last_arc_mode != 1u) {
        mios_mot_set(0u, MIOS_AID_ARC_L_0);
        mios_mot_set(1u, MIOS_AID_ARC_R_0);
        m->last_arc_mode = 1u;
    }

    /* 2. Foreground Wing-B G-force widget & lean angle */
    if (!m->active || enter_hide) {
        mios_mot_hide_range(2u, MIOS_MOT_OBJS - 1u);
        return m->dirty;
    }
    if (!m->o[2]) {
        lv_obj_t *b = mk_b(g_te.root, 500, 166, 124, 76, 0u, 0u, 0u);
        if (!b) return m->dirty;
        lv_obj_set_local_style_prop(b, AOS_STYLE_CLIP_CORNER, 1u, LV_PART_MAIN);
        m->o[2] = b;
        for (unsigned i = 3u; i < MIOS_MOT_OBJS; i++)
            m->o[i] = mk_img_h(i <= 10u ? b : g_te.root);
    }

    /* 2a. G-Force widget in clipped (344, 166, 124x76) */
    mios_mot_set(2u, 0);
    uint8_t sopa = (g_mios_fx.dot_env > 4u) ? g_mios_fx.dot_env : 0u;
    mios_mot_set(3u, sopa ? (int)MIOS_AID_G_SHADE : -1);
    if (sopa && (force || m->last_shade_opa != sopa)) { aos_thunk_img_opa(m->o[3], sopa); m->dirty = 1u; }
    m->last_shade_opa = sopa;

    if (!m->ch[0].valid) {
        mios_mot_set(4u, MIOS_AID_G_NA);
        mios_mot_hide_range(5u, 10u);
    } else {
        int32_t eg = m->ch[0].eff_val;
        int cg = mios_mot_disp_g_c(eg), acg = cg < 0 ? -cg : cg;
        if (acg > 999) acg = 999;
        int sgn = (cg > 0) ? 0 : (cg < 0 ? 1 : 2);
        int t = acg / 10;
        mios_mot_set(4u, MIOS_AID_G_SCALE);
        mios_mot_put(5u, (int)MIOS_AID_G_WING_POS + sgn, 5, mios_mot_cursor_y(eg) - 176);
        int dg[5] = { sgn < 2 ? (int)(MIOS_AID_G_DIG_BASE + 10 + sgn) : -1,
                      (int)MIOS_AID_G_DIG_BASE + t / 10, (int)(MIOS_AID_G_DIG_BASE + 12u),
                      (int)MIOS_AID_G_DIG_BASE + t % 10, (int)MIOS_AID_G_DIG_BASE + acg % 10 };
        for (unsigned i = 0u; i < 5u; i++) mios_mot_set(6u + i, dg[i]);
    }

    /* 2b. Lean angle & 8 chevrons centered at (240, 198) */
    if (!m->ch[1].valid) { mios_mot_hide_range(11u, 16u); return m->dirty; }
    int32_t rv = m->ch[1].eff_val;
    int deg = mios_mot_disp_deg(rv);
    uint8_t nc = mios_mot_chev_count(rv);
    mios_mot_set(11u, (int)MIOS_AID_CHEV_L_BASE + (rv < 0 ? nc : 0));
    mios_mot_set(12u, (int)MIOS_AID_CHEV_R_BASE + (rv > 0 ? nc : 0));
    if (deg == 0) {
        mios_mot_lean_put(13u, MIOS_AID_LEAN_ZERO, 229);
        mios_mot_hide_range(14u, 16u);
    } else {
        int ad = deg < 0 ? -deg : deg; if (ad > 99) ad = 99;
        int two = (ad >= 10), sx = two ? 221 : 225;
        mios_mot_lean_put(13u, deg < 0 ? MIOS_AID_LEAN_L : MIOS_AID_LEAN_R, sx); sx += 15;
        if (two) { mios_mot_lean_put(14u, (int)MIOS_AID_LEAN_DIG + ad / 10, sx); sx += 8; }
        mios_mot_lean_put(two ? 15u : 14u, (int)MIOS_AID_LEAN_DIG + ad % 10, sx);
        mios_mot_lean_put(two ? 16u : 15u, MIOS_AID_LEAN_DEG, sx + 8);
        if (!two) mios_mot_put(16u, -1, 500, 0);
    }
    return m->dirty;
}
#endif /* !HOST_TEST */
#endif /* ASUKA_OS3_MIOS_MOTION_H */
