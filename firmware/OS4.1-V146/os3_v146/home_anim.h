/*
 * Asuka OS3.9.41 (V73): Locked Home Motion Engine (Q10 Integer, Zero Float)
 *
 * Strictly implements docs/Asuka-OS3-GE2D主页动效设计文档.md:
 *   - OPT_ANIM_FAST (0/1/2): dur 440/310/0 ms, hdur 390/280/0 ms, enterDur 462/325/0 ms
 *   - Curves: easeOutCubic (Q10), easeOutBack c1=1.15 (Q10), sin(pi*u) LUT for 32->39.5->32px stretch
 *   - Scene A (Entry): bg 1.08x->1x, ring dy +14->0 / 0.86x->1x / opa 10%->100%,
 *     sidebar +55ms dx -28->0 / h 188->206, top card +95ms, bottom card +225ms (+130ms stagger)
 *   - Scene B (Sidebar 0<->1): box w 34<->152 h 206<->208 opa 158<->209,
 *     5 rows expand 32ms/row top-down / collapse 20ms/row bottom-up,
 *     ring dx + 0.92x + 0.78 alpha, cards +0ms / +130ms stagger dx +184 + 0.85x
 *   - Scene C (Sub-page 0<->1): shared glass shell accent RGB morph,
 *     clipped vertical carousel (+0ms / +130ms), cover +165ms (dy -16, 0.78x, opa),
 *     trip bar wave (12ms/col), pagination dots continuous width & RGB morph
 *   - Scene D (Focus capsule): easeOutBack + mid-flight stretch +7.5px + icon +2px nudge
 */
#ifndef ASUKA_OS3_HOME_ANIM_H
#define ASUKA_OS3_HOME_ANIM_H

#include <stdint.h>

static uint32_t ha_dur_tbl(uint8_t kind, uint8_t fast_opt) {
    static const uint16_t t[3][3] = { {440u, 310u, 0u}, {390u, 280u, 0u}, {462u, 325u, 0u} };
    return t[kind][fast_opt > 2u ? 0u : fast_opt];
}
static inline uint32_t ha_dur_ms(uint8_t fast_opt) { return ha_dur_tbl(0u, fast_opt); }
static inline uint32_t ha_hdur_ms(uint8_t fast_opt) { return ha_dur_tbl(1u, fast_opt); }
static inline uint32_t ha_enter_dur_ms(uint8_t fast_opt) { return ha_dur_tbl(2u, fast_opt); }

/* Q10 (0..1024) easeOutCubic: 1 - (1 - u)^3 */
static inline int32_t ha_ease_out_cubic(int32_t u) {
    if (u <= 0) return 0;
    if (u >= 1024) return 1024;
    int32_t inv = 1024 - u;
    int32_t inv2 = (inv * inv) >> 10;
    int32_t inv3 = (inv2 * inv) >> 10;
    return 1024 - inv3;
}

/* Q10 (0..1024) easeOutBack with c1=1.15 (1178/1024), c3=2.15 (2202/1024) */
static inline int32_t ha_ease_out_back(int32_t u) {
    if (u <= 0) return 0;
    if (u >= 1024) return 1024;
    int32_t t = u - 1024; /* -1024..0 */
    int32_t t2 = (t * t) >> 10;
    int32_t t3 = (t2 * t) >> 10;
    return 1024 + ((2202 * t3 + 1178 * t2) >> 10);
}

/* Q8 (0..256) sin(pi * u / 1024) via 17-point LUT + linear interp */
static inline int32_t ha_sin_pi_q8(int32_t u) {
    static const uint16_t lut[17] = {
        0u, 50u, 98u, 142u, 180u, 212u, 236u, 251u, 256u,
        251u, 236u, 212u, 180u, 142u, 98u, 50u, 0u
    };
    if (u <= 0 || u >= 1024) return 0;
    uint32_t idx = (uint32_t)u >> 6;
    uint32_t frac = (uint32_t)u & 63u;
    if (idx >= 16u) return 0;
    int32_t a = (int32_t)lut[idx];
    int32_t b = (int32_t)lut[idx + 1u];
    return a + (((b - a) * (int32_t)frac) >> 6);
}

/* Linear sub-window progress in Q10 (0..1024) */
static inline int32_t ha_sub_u(uint32_t elapsed_ms, uint32_t delay_ms, uint32_t dur_ms) {
    if (dur_ms == 0u) return 1024;
    if (elapsed_ms <= delay_ms) return 0;
    uint32_t dt = elapsed_ms - delay_ms;
    if (dt >= dur_ms) return 1024;
    return (int32_t)((dt * 1024u) / dur_ms);
}

static __attribute__((noinline)) int32_t ha_lerp_q10(int32_t from, int32_t to, int32_t p_q10) {
    return from + (((to - from) * p_q10) >> 10);
}

static __attribute__((noinline)) int32_t ha_sub_ease(uint32_t elapsed_ms, uint32_t delay_ms, uint32_t dur_ms) {
    return ha_ease_out_cubic(ha_sub_u(elapsed_ms, delay_ms, dur_ms));
}

static __attribute__((noinline)) int32_t ha_step_1(uint8_t *act, int32_t from, int32_t tgt, uint32_t now_ms, uint32_t t0, uint32_t dur, int *busy) {
    if (*act && dur > 0u) {
        uint32_t el = now_ms - t0;
        if (el >= dur) { *act = 0u; return tgt; }
        *busy = 1;
        return ha_lerp_q10(from, tgt, ha_sub_ease(el, 0u, dur));
    }
    return tgt;
}

static __attribute__((noinline)) uint32_t ha_lerp_rgb_q10(uint32_t c0, uint32_t c1, int32_t p_q10) {
    if (p_q10 <= 0) return c0;
    if (p_q10 >= 1024) return c1;
    uint32_t out = 0u;
    for (int s = 0; s <= 16; s += 8) {
        int32_t a = (int32_t)((c0 >> s) & 255u), b = (int32_t)((c1 >> s) & 255u);
        out |= (uint32_t)(a + (((b - a) * p_q10) >> 10)) << s;
    }
    return out;
}

typedef struct {
    /* Scene A: Home Entry */
    uint8_t  enter_active;
    uint32_t enter_t0;

    /* Scene B: Sidebar open/close */
    uint8_t  sb_target;      /* 0=collapsed, 1=expanded */
    uint8_t  sb_active;
    uint32_t sb_t0;
    int32_t  sb_p_from;      /* Q10 0..1024 */
    int32_t  sb_p;           /* Q10 0..1024 */

    /* Scene C: Sub-page morph (0=Nav/Music, 1=This Ride) */
    uint8_t  sub_inited;
    uint8_t  sub_target;
    uint8_t  sub_active;
    uint32_t sub_t0;

    /* Scene C2: Standalone Music Stage Hero Morph (sub_page == 2) */
    uint8_t  mus_target;
    uint8_t  mus_active;
    uint32_t mus_t0;
    int32_t  mus_p_from;
    int32_t  mus_p;          /* Q10 0 (Home/Ride) <-> 1024 (Music Stage) */
    uint8_t  mus_ent_active; /* V102: 60 FPS smooth slide-up for custom/black -> Now Playing */
    uint32_t mus_ent_t0;
    int16_t  mus_ent_dy;

    /* Scene D: Focus capsule */
    uint8_t  hl_inited;
    uint8_t  hl_active;
    uint32_t hl_t0;
    int32_t  hl_from_y;
    int32_t  hl_target_y;
    int32_t  hl_y;
    int32_t  hl_stretch_px;  /* 0..8 px (+7.5px peak) */

    /* Central ring horizontal shift */
    uint8_t  dx_inited;
    uint8_t  dx_active;
    uint32_t dx_t0;
    int32_t  dx_from;
    int32_t  dx_target;
    int32_t  dx;

    /* Evaluated outputs for current frame */
    uint8_t  any_active;
    int32_t  bg_scale_q10;   /* 1024=1.00x, 1106=1.08x, 942=0.92x */
    int32_t  ring_dy;        /* +14 -> 0 px on entry */
    uint8_t  ring_opa;       /* 26..255 (entry + sidebar 0.78 depth dim) */

    int32_t  sb_x;           /* 4 + enter offset (-28..0) */
    int32_t  sb_w;           /* 34..152 */
    int32_t  sb_h;           /* 188..208 */
    uint8_t  sb_bg_opa;      /* 0..209 */
    int32_t  sb_txt_dx[6];   /* -12..0 px */
    uint8_t  sb_txt_opa[6];  /* 0..255 */

    int32_t  card_x[2];      /* 319 + stagger exit/entry dx */
    int32_t  card_y_off[2];  /* vertical morph offset inside clipped glass shell */
    uint8_t  card_opa[2];    /* 0..255 */
    int32_t  card_scale_q10[2]; /* 870..1024 (0.85x..1.00x) */

    int32_t  sub_p_top;      /* Q10 0=meta, 1024=trip (top card, +0ms) */
    int32_t  sub_p_bot;      /* Q10 0=meta, 1024=trip (bot card, +130ms) */
    int32_t  cov_dy;         /* 0..-16 px (+165ms) */
    uint8_t  cov_opa;        /* 0..255 */
    int32_t  cov_scale_q10;  /* 799..1024 (0.78x..1.00x) */

    int32_t  dot0_w;         /* 4..12 px */
    int32_t  dot1_w;         /* 4..12 px */
    uint32_t dot0_rgb;
    uint32_t dot1_rgb;
    uint32_t acc_top_rgb;    /* #22E6B4 <-> #00F0B5 */
    uint32_t acc_bot_rgb;    /* #FFAB88 <-> #52BBFF */
} AsukaHomeAnim;

#ifdef ASUKA_RT_HEAP
#define g_ha_p ((AsukaHomeAnim *)g_rt[RT_ha])
#define g_ha (*g_ha_p)
#else
static AsukaHomeAnim g_ha;
#endif

static void ha_reset(void) {
    AsukaHomeAnim *ha = &g_ha;
#ifdef ASUKA_RT_HEAP
    fx_zero(ha, sizeof(*ha));
#else
    uint8_t *p = (uint8_t *)ha;
    for (uint32_t i = 0u; i < sizeof(*ha); i++) p[i] = 0u;
#endif
    ha->bg_scale_q10 = ha->card_scale_q10[0] = ha->card_scale_q10[1] = ha->cov_scale_q10 = 1024;
    ha->ring_opa = ha->card_opa[0] = ha->card_opa[1] = ha->cov_opa = 255u;
    ha->sb_x = ha->dot1_w = ha->hl_y = ha->hl_from_y = ha->hl_target_y = 4;
    ha->sb_w = 34; ha->sb_h = 206; ha->sb_bg_opa = 145u;
    ha->card_x[0] = ha->card_x[1] = 319;
    ha->dot0_w = 12;
    ha->dot0_rgb = 0xFFFFFFu; ha->dot1_rgb = 0x6A7A8Cu;
    ha->acc_top_rgb = 0x22E6B4u; ha->acc_bot_rgb = 0xFFAB88u;
}

static void ha_trigger_enter(uint32_t now_ms, uint8_t fast_opt) {
    AsukaHomeAnim *ha = &g_ha;
    if (ha_enter_dur_ms(fast_opt) == 0u) { ha->enter_active = 0u; return; }
    ha->enter_active = 1u;
    ha->enter_t0 = now_ms;
}

static void ha_snap_all(void) {
    AsukaHomeAnim *ha = &g_ha;
    ha->enter_active = ha->sb_active = ha->sub_active = ha->mus_active = ha->hl_active = ha->dx_active = ha->any_active = 0u;
    ha->sb_p = ha->sb_target ? 1024 : 0;
    ha->mus_p = ha->mus_target ? 1024 : 0;
    ha->hl_y = ha->hl_target_y;
    ha->hl_stretch_px = 0;
    ha->dx = ha->dx_target;
}

/* Column wave scale (Q10 0..1024) for This Ride bars (12ms/col stagger) */
static int32_t ha_trip_bar_q10(uint32_t now_ms, uint8_t fast_opt, int is_bot, unsigned col) {
    uint32_t dur = ha_dur_ms(fast_opt);
    if (!dur || !g_ha.sub_active || !g_ha.sub_target) return 1024;
    uint32_t delay = (is_bot ? 130u : 0u) + col * 12u;
    uint32_t bdur = (dur > 220u) ? 220u : dur;
    return ha_sub_ease(now_ms - g_ha.sub_t0, delay, bdur);
}

static __attribute__((noinline)) void ha_latch_i32(
    uint8_t *inited, uint8_t *act, int32_t *cur, int32_t *from, int32_t *tgt, uint32_t *t0, int32_t goal, uint32_t t_lead
) {
    if (!*inited) {
        *inited = 1u; *cur = *from = *tgt = goal; *act = 0u;
    } else if (goal != *tgt) {
        *from = *cur; *tgt = goal; *t0 = t_lead; *act = 1u;
    }
}

static __attribute__((noinline)) void ha_tick(
    uint32_t now_ms, uint8_t fast_opt,
    int bar_active, int menu_open, int sub_page, int active_row,
    int has_right, int alert_busy
) {
    AsukaHomeAnim *ha = &g_ha;
    uint32_t dur  = ha_dur_ms(fast_opt);
    uint32_t hdur = ha_hdur_ms(fast_opt);
    uint32_t edur = ha_enter_dur_ms(fast_opt);
    int busy = 0;

    if (!bar_active || alert_busy || dur == 0u) {
        uint8_t prev_must = ha->mus_target;
        uint8_t new_must = (uint8_t)(sub_page == 2 ? 1u : 0u);
        ha->sb_target = (uint8_t)(bar_active && menu_open ? 1u : 0u);
        ha->sub_target = (uint8_t)(sub_page == 1 ? 1u : 0u);
        ha->mus_target = new_must;
        ha->sub_inited = ha->hl_inited = ha->dx_inited = 1u;
        ha->hl_target_y = 4 + active_row * 40;
        ha->dx_target = !bar_active ? 0 : (menu_open ? 64 : (has_right ? -68 : 0));
        ha_snap_all();
        if (!bar_active && new_must && !prev_must && !alert_busy && dur > 0u) {
            ha->mus_ent_active = 1u;
            ha->mus_ent_t0 = now_ms - 16u;
        } else if (!new_must || alert_busy || dur == 0u) {
            ha->mus_ent_active = 0u;
            ha->mus_ent_dy = 0;
        }
    } else {
        ha->mus_ent_active = 0u;
        ha->mus_ent_dy = 0;
        uint32_t t_lead = now_ms - 16u;
        uint8_t sbt = menu_open ? 1u : 0u;
        if (sbt != ha->sb_target) {
            ha->sb_p_from = ha->sb_p; ha->sb_target = sbt; ha->sb_t0 = t_lead; ha->sb_active = 1u;
        }
        uint8_t subt = (sub_page == 1) ? 1u : 0u;
        uint8_t must = (sub_page == 2) ? 1u : 0u;
        if (!ha->sub_inited) {
            ha->sub_inited = 1u; ha->sub_target = subt; ha->sub_active = 0u;
            ha->mus_target = must; ha->mus_p = ha->mus_p_from = must ? 1024 : 0; ha->mus_active = 0u;
        } else {
            if (subt != ha->sub_target) { ha->sub_target = subt; ha->sub_t0 = t_lead; ha->sub_active = 1u; }
            if (must != ha->mus_target) { ha->mus_p_from = ha->mus_p; ha->mus_target = must; ha->mus_t0 = t_lead; ha->mus_active = 1u; }
        }
        ha_latch_i32(&ha->hl_inited, &ha->hl_active, &ha->hl_y, &ha->hl_from_y, &ha->hl_target_y, &ha->hl_t0, 4 + active_row * 40, t_lead);
        ha_latch_i32(&ha->dx_inited, &ha->dx_active, &ha->dx, &ha->dx_from, &ha->dx_target, &ha->dx_t0, menu_open ? 64 : (has_right ? -68 : 0), t_lead);
    }

    /* Evaluate Scene A (Entry) */
    int32_t e_bg = 1024, e_ring = 1024, e_sb = 1024, e_c0 = 1024, e_c1 = 1024;
    if (ha->enter_active && edur > 0u) {
        uint32_t el = now_ms - ha->enter_t0;
        e_bg = e_ring = ha_sub_ease(el, 0u, edur);
        e_sb   = ha_sub_ease(el, 55u,  edur);
        e_c0   = ha_sub_ease(el, 95u,  edur);
        e_c1   = ha_sub_ease(el, 225u, edur);
        if (el >= 225u + edur) ha->enter_active = 0u;
        else busy = 1;
    }

    /* Evaluate Scene B (Sidebar expand/collapse) */
    int32_t tgt = ha->sb_target ? 1024 : 0;
    int32_t sb_c0_exit = tgt, sb_c1_exit = tgt;
    int sb_run = (ha->sb_active && dur > 0u);
    uint32_t sb_el = now_ms - ha->sb_t0;
    if (sb_run) {
        ha->sb_p = ha_lerp_q10(ha->sb_p_from, tgt, ha_sub_ease(sb_el, 0u, dur));
        sb_c0_exit = ha->sb_p;
        sb_c1_exit = ha_lerp_q10(ha->sb_p_from, tgt, ha_sub_ease(sb_el, 130u, dur));
        if (sb_el >= 130u + dur) { ha->sb_active = 0u; ha->sb_p = sb_c0_exit = sb_c1_exit = tgt; }
        else busy = 1;
    } else ha->sb_p = tgt;
    uint32_t rdur = (dur > 140u) ? (dur - 120u) : dur;
    for (int i = 0; i < 6; i++) {
        int32_t vis = tgt;
        if (sb_run) {
            int32_t rp = ha_sub_ease(sb_el, ha->sb_target ? ((uint32_t)i * 28u) : ((uint32_t)(5 - i) * 18u), rdur);
            vis = ha->sb_target ? rp : (1024 - rp);
        }
        ha->sb_txt_dx[i]  = -12 + ((12 * vis) >> 10);
        ha->sb_txt_opa[i] = (uint8_t)((255 * vis) >> 10);
    }

    /* Evaluate Scene C2 & C2b */
    ha->mus_p = ha_step_1(&ha->mus_active, ha->mus_p_from, ha->mus_target ? 1024 : 0, now_ms, ha->mus_t0, dur, &busy);
    ha->mus_ent_dy = (int16_t)ha_step_1(&ha->mus_ent_active, 28, 0, now_ms, ha->mus_ent_t0, dur > 280u ? 280u : dur, &busy);

    /* Evaluate Scene C (Sub-page morph 0<->1) */
    int32_t sp0 = ha->sub_target ? 1024 : 0, sp1 = sp0, cov_vis = 1024 - sp0;
    if (ha->sub_active && dur > 0u) {
        uint32_t el = now_ms - ha->sub_t0;
        int32_t p0 = ha_sub_ease(el, 0u, dur);
        int32_t p1 = ha_sub_ease(el, 130u, dur);
        int32_t pc = ha_sub_ease(el, 165u, dur > 80u ? dur - 80u : dur);
        sp0 = ha->sub_target ? p0 : (1024 - p0);
        sp1 = ha->sub_target ? p1 : (1024 - p1);
        cov_vis = ha->sub_target ? (1024 - pc) : pc;
        uint32_t end_ms = ha->sub_target ? (130u + 16u * 12u + 220u) : (165u + dur);
        if (end_ms < 165u + dur) end_ms = 165u + dur;
        if (el >= end_ms) { ha->sub_active = 0u; sp0 = sp1 = ha->sub_target ? 1024 : 0; cov_vis = 1024 - sp0; }
        else busy = 1;
    }
    ha->sub_p_top = sp0; ha->sub_p_bot = sp1;
    ha->cov_dy = -16 + ((16 * cov_vis) >> 10);
    ha->cov_opa = (uint8_t)((255 * cov_vis) >> 10);
    ha->cov_scale_q10 = 799 + (((1024 - 799) * cov_vis) >> 10);

    /* Evaluate Scene D (Focus capsule easeOutBack + mid-flight stretch) */
    ha->hl_y = ha->hl_target_y; ha->hl_stretch_px = 0;
    if (ha->hl_active && hdur > 0u) {
        uint32_t el = now_ms - ha->hl_t0;
        if (el >= hdur) ha->hl_active = 0u;
        else {
            int32_t u = ha_sub_u(el, 0u, hdur);
            ha->hl_y = ha_lerp_q10(ha->hl_from_y, ha->hl_target_y, ha_ease_out_back(u));
            ha->hl_stretch_px = (ha_sin_pi_q8(u) * 15 + 256) >> 9;
            busy = 1;
        }
    }

    /* Evaluate Ring horizontal shift */
    ha->dx = ha_step_1(&ha->dx_active, ha->dx_from, ha->dx_target, now_ms, ha->dx_t0, dur, &busy);

    /* Compose final visual properties */
    ha->bg_scale_q10 = (ha_lerp_q10(1106, 1024, e_bg) * ha_lerp_q10(1024, 942, ha->sb_p)) >> 10;
    ha->ring_dy = ha_lerp_q10(14, 0, e_ring);
    int32_t ro_mus = (255 * (1024 - ha->mus_p)) >> 10;
    ha->ring_opa = (uint8_t)((((ha_lerp_q10(26, 255, e_ring) * ha_lerp_q10(255, 199, ha->sb_p)) / 255) * ro_mus) / 255);
    ha->sb_x = 4 + ha_lerp_q10(-28, 0, e_sb);
    ha->sb_w = 34 + ((118 * ha->sb_p) >> 10);
    ha->sb_h = ha_lerp_q10(188, 206, e_sb) + ((2 * ha->sb_p) >> 10);
    ha->sb_bg_opa = (uint8_t)((ha_lerp_q10(145, 209, ha->sb_p) * e_sb) >> 10);

    int32_t ec[2] = { e_c0, e_c1 };
    int32_t sx[2] = { sb_c0_exit, sb_c1_exit };
    int32_t sp[2] = { sp0, sp1 };
    for (int i = 0; i < 2; i++) {
        int32_t ent_dx = ha_lerp_q10(28, 0, ec[i]);
        int32_t ext_dx = (184 * sx[i]) >> 10;
        ha->card_x[i] = 319 + ent_dx + ext_dx;
        int32_t o_ent = (255 * ec[i]) >> 10;
        int32_t o_ext = (255 * (1024 - sx[i])) >> 10;
        ha->card_opa[i] = (uint8_t)((o_ent * o_ext) / 255);
        int32_t sc_ent = ha_lerp_q10(901, 1024, ec[i]);  /* 0.88x -> 1.00x */
        int32_t sc_ext = ha_lerp_q10(1024, 870, sx[i]);  /* 1.00x <-> 0.85x */
        ha->card_scale_q10[i] = (sc_ent * sc_ext) >> 10;
        /* Clipped vertical carousel offset during sub-page morph (0 at rest, slides during morph) */
        int32_t prog = ha->sub_target ? sp[i] : (1024 - sp[i]);
        ha->card_y_off[i] = ha->sub_active ? ha_lerp_q10(ha->sub_target ? 40 : -40, 0, prog) : 0;
    }

    /* Pagination dots continuous morph (total width d0_w + d1_w == 16 conserved) */
    ha->dot0_w = 12 - ((8 * sp0 + 512) >> 10);
    ha->dot1_w = 16 - ha->dot0_w;
    ha->dot0_rgb = ha_lerp_rgb_q10(0xFFFFFFu, 0x6A7A8Cu, sp0);
    ha->dot1_rgb = ha_lerp_rgb_q10(0x6A7A8Cu, 0xFFFFFFu, sp0);

    /* Shared glass shell top neon accent bar RGB morph */
    ha->acc_top_rgb = ha_lerp_rgb_q10(0x22E6B4u, 0x00F0B5u, sp0);
    ha->acc_bot_rgb = ha_lerp_rgb_q10(0xFFAB88u, 0x52BBFFu, sp1);

    ha->any_active = (uint8_t)(busy ? 1u : 0u);
}

#endif /* ASUKA_OS3_HOME_ANIM_H */
