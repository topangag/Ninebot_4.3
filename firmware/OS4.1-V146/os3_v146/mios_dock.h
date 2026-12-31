/*
 * Asuka OS3.9.89 (V121): Built-in MiOS Scheme C Horizontal Dynamic Island Dock
 *
 * Only the rounded dock is drawn. No full-width overlay.
 *   - Order: [CarPlay(1), Home(0), NowPlaying(5), Settings(4)] (4-slot default);
 *            [Radar(2), CarPlay(1), Home(0), NowPlaying(5), Settings(4)] (5-slot when Radar on).
 *   - Auto-collapses after 4s idle or immediately on urgent safety alerts.
 */
#ifndef ASUKA_OS3_MIOS_DOCK_H
#define ASUKA_OS3_MIOS_DOCK_H

#include <stdint.h>

#define MIOS_DOCK_MAX_SLOTS   5u
#define MIOS_DOCK_IDLE_MS     4000u

typedef struct {
    uint8_t  last_open, last_nc, last_cur, last_vis, anim_busy;
    int16_t  open_p, open_from, focus_q8, focus_from;
    uint32_t open_t0, focus_t0, idle_t0, last_key;
#if !defined(MIOS_DOCK_HOST_TEST) && !defined(N3_THEME_HOST_TEST) && !defined(ASUKA_OS3_HOST_TEST)
    lv_obj_t *o[9]; /* 0=damage group, 1=bar, 2=hl, 3..7=ico[0..4], 8=lbl */
    uint8_t  c_ia[MIOS_DOCK_MAX_SLOTS], c_ldest;
#endif
} MiosDockState;

#ifdef ASUKA_RT_HEAP
#define g_mios_dock_p ((MiosDockState *)g_rt[RT_mios_dock])
#define g_mios_dock (*g_mios_dock_p)
#else
static MiosDockState g_mios_dock;
#endif

static inline int mios_dock_ease_q8(uint32_t el, uint32_t dur) {
    if (el >= dur) return 256;
    int t = (el << 8) / dur;
    return (t * t * (768 - 2 * t) + 32768) >> 16;
}

static void mios_dock_reset(void) {
#ifdef ASUKA_RT_HEAP
    if (!g_mios_dock_p) return;
#endif
    MiosDockState *d = &g_mios_dock;
    d->open_p = d->open_from = 0; d->last_open = d->anim_busy = d->last_nc = 0u;
    d->last_cur = 255u; d->focus_q8 = d->focus_from = 256; d->last_key = ~0u;
}

static inline int mios_dock_anim_busy(void) {
#ifdef ASUKA_RT_HEAP
    return g_mios_dock_p ? (int)g_mios_dock.anim_busy : 0;
#else
    return (int)g_mios_dock.anim_busy;
#endif
}

static inline int md_slot_act(int i, int fq) {
    int df = i * 256 - fq;
    if (df < 0) df = -df;
    return df < 256 ? (256 - df) : 0;
}
static inline int md_slot_w(int wa, int ep) {
    return 28 + (((6 + ((62 * wa) >> 8)) * ep) >> 8);
}

static __attribute__((noinline)) void md_step_i16(int16_t *cur, int16_t from, int tgt, uint32_t el, uint32_t dur, int *busy) {
    if (*cur == tgt) return;
    int e = mios_dock_ease_q8(el, dur);
    if (e < 256) { *cur = (int16_t)(from + (((tgt - from) * e) >> 8)); *busy = 1; }
    else *cur = (int16_t)tgt;
}

static __attribute__((noinline)) void mios_dock_tick(uint32_t now_ms, uint8_t fast_opt, int allow_open, int home_mode) {
    MiosDockState *d = &g_mios_dock;
    int nc = nav_count(), don = mios_dock_on();
    if (!allow_open && ring_menu_open && don) { ring_menu_open = cp_auto_cand = 0; input_gen++; }
    int is_open = allow_open && don && ring_menu_open;
    if (is_open && d->last_open && d->last_cur == (uint8_t)ring_menu_cursor && (now_ms - d->idle_t0) >= MIOS_DOCK_IDLE_MS) {
        ring_menu_open = is_open = 0; input_gen++;
        if (cp_auto_cand) {
            cp_auto_cand = 0;
            if (home_mode && profile.opt[OPT_CP_AUTO_IN] && was_live && !manual_exit) { open_page(1); auto_live = 1; }
        }
    }
    int rs = nav_slot_of(0), cur = (is_open && (unsigned)ring_menu_cursor < (unsigned)nc) ? ring_menu_cursor : rs;
    if ((uint8_t)is_open != d->last_open) {
        d->open_from = d->open_p; d->open_t0 = now_ms - 16u; d->last_open = (uint8_t)is_open;
        if (is_open) { d->idle_t0 = now_ms; d->last_nc = 0u; }
    }
    if ((uint8_t)nc != d->last_nc) { d->last_nc = (uint8_t)nc; d->focus_from = d->focus_q8 = (int16_t)(cur * 256); d->focus_t0 = now_ms; }
    if ((uint8_t)cur != d->last_cur) { d->focus_from = d->focus_q8; d->focus_t0 = now_ms - 16u; d->last_cur = (uint8_t)cur; if (is_open) d->idle_t0 = now_ms; }

    int busy = 0;
    md_step_i16(&d->open_p, d->open_from, is_open ? 256 : 0, now_ms - d->open_t0, (fast_opt == 2u) ? 0u : (fast_opt ? 240u : 400u), &busy);
    md_step_i16(&d->focus_q8, d->focus_from, cur * 256, now_ms - d->focus_t0, (fast_opt == 2u || (!is_open && !d->open_p)) ? 0u : (fast_opt ? 192u : 320u), &busy);
    d->anim_busy = (uint8_t)busy;
}

#ifdef MIOS_DOCK_HOST_TEST
typedef struct {
    int16_t mask_y, bar_x, bar_y, bar_w, bar_h, hl_x, hl_y, hl_w, hl_h, lbl_x, lbl_y;
    int16_t ico_x[MIOS_DOCK_MAX_SLOTS], ico_y[MIOS_DOCK_MAX_SLOTS];
    uint8_t ico_act[MIOS_DOCK_MAX_SLOTS], bar_solid, hl_is_line, hl_opa, lbl_opa, hl_slot0, hl_slot1, hl_blend;
} MiosDockGeom;

static void mios_dock_layout(int ep, int fq, int nc, int rs, int home, int ent_p, MiosDockGeom *g) {
    int gap = (6 * ep) >> 8, pad = (8 * ep) >> 8, xc = pad, bi = 0, bw = -1;
    int16_t sx[MIOS_DOCK_MAX_SLOTS], sw[MIOS_DOCK_MAX_SLOTS], wa[MIOS_DOCK_MAX_SLOTS];
    if (fq < 0) fq = 0; else if (fq > (nc - 1) * 256) fq = (nc - 1) * 256;
    for (int i = 0; i < nc; i++) {
        int w = md_slot_act(i, fq);
        wa[i] = (int16_t)w; sw[i] = (int16_t)md_slot_w(w, ep);
        sx[i] = (int16_t)xc; xc += sw[i] + gap;
        if (w >= bw) { bw = w; bi = i; }
    }
    int tot = xc - gap + pad, bh = 22 + ((10 * ep) >> 8), sol = ep > 8;
    int s0 = fq >> 8, s1 = s0 + (s0 + 1 < nc), fr = fq & 255, ln = !sol && home;
    g->bar_w = (int16_t)tot; g->bar_h = (int16_t)bh; g->bar_x = (int16_t)(240 - (tot >> 1));
    g->bar_y = (int16_t)(home ? (270 - bh + ((16 * (256 - ent_p)) >> 8)) : (page == 0 ? 222 - bh : page == 1 ? 239 - bh : 272 - ((34 * ep) >> 8)));
    g->mask_y = 280;
    g->bar_solid = (uint8_t)sol; g->hl_is_line = (uint8_t)ln;
    g->hl_slot0 = (uint8_t)s0; g->hl_slot1 = (uint8_t)s1; g->hl_blend = (uint8_t)fr;
    for (int i = 0; i < nc; i++) {
        int act = sol ? (i == bi) : (i == rs), isz = act ? 18 : 16, cr = (sw[i] - isz) >> 1;
        g->ico_act[i] = (uint8_t)act;
        g->ico_x[i] = (int16_t)(sx[i] + cr + (((7 - cr) * ((wa[i] * ep) >> 8)) >> 8));
        g->ico_y[i] = (int16_t)((bh - isz) >> 1);
    }
    int trail = (fr * (256 - fr)) >> 11;
    g->hl_x = (int16_t)(ln ? (sx[rs] + 9) : sx[s0] + (((34 + gap) * fr) >> 8) - trail);
    g->hl_y = (int16_t)(ln ? (bh - 2) : 3);
    g->hl_w = (int16_t)(ln ? 10 : md_slot_w(256, ep) + 2 * trail);
    g->hl_h = (int16_t)(ln ? 2 : (bh - 6));
    g->hl_opa = (uint8_t)(ln ? (ent_p > 255 ? 255 : ent_p) : 255);
    g->lbl_x = (int16_t)(sx[bi] + 29); g->lbl_y = (int16_t)(((bh - 16) >> 1) + ((256 - ((bw * ep) >> 8)) >> 4));
    int la = ln ? 0 : ((bw * ep) >> 8);
    g->lbl_opa = (la > 192) ? (uint8_t)((la - 192) * 4 - 1) : 0u;
}
#endif

#if !defined(MIOS_DOCK_HOST_TEST) && !defined(N3_THEME_HOST_TEST) && !defined(ASUKA_OS3_HOST_TEST)
static void mios_dock_hide(void) {
#ifdef ASUKA_RT_HEAP
    if (!g_mios_dock_p) return;
#endif
    MiosDockState *d = &g_mios_dock;
    if (!d->last_vis) return;
    lv_obj_invalidate(d->o[0]);
    hide_obj(d->o[1]);
    d->last_vis = 0u; d->last_key = ~0u;
}

static __attribute__((noinline)) void md_box_cfg(
    lv_obj_t *o, int x, int y, int w, int h, uint32_t bg_opa, uint32_t bc
) {
    place(o, x, y); n3_lv_set_size(o, w, h); set_radius(o, (uint32_t)(h >> 1));
    n3_lv_set_bg_color(o, bg_opa & 0xFFFFFFu, (uint8_t)(bg_opa >> 24));
    n3_lv_set_border(o, bc != 0u, bc, bc ? 255u : 0u);
}

static __attribute__((noinline)) void md_set_img(lv_obj_t *o, int ch, int dest) {
    char fn[10] = "md_a0.png";
    fn[3] = (char)ch; fn[4] = (char)('0' + dest);
    lv_image_set_src(o, aos_pfx(fn));
}

static __attribute__((noinline)) int mios_dock_step(uint32_t now_ms, int allow_vis, int home_mode, int enter_p) {
    static const uint32_t acc[6] = { 0x2B8CFFu, 0x22D672u, 0x38BDF8u, 0x34D399u, 0xA78BFAu, 0xFF7A48u };
    MiosDockState *d = &g_mios_dock;
    /* Do not mutate the LVGL tree on backend-only ticks. Keep urgent hides immediate. */
    /* Do not pay another UI timer interval after a completed VSYNC. */
    static uint32_t dock_flip, dock_ts;
    unsigned elapsed=now_ms-dock_ts;
    if (allow_vis && d->anim_busy && ui_clock.last != now_ms &&
        (dock_flip==g_lv_vsync_flushes || elapsed<15u) && motion_wait(&ui_clock, now_ms)) return 0;
    if(allow_vis && d->anim_busy && elapsed>24u && elapsed<160u){
        if(d->open_p!=d->last_open*256)d->open_t0+=elapsed-24u;
        if(d->focus_q8!=d->last_cur*256)d->focus_t0+=elapsed-24u;
    }
    dock_flip=g_lv_vsync_flushes;dock_ts=now_ms;
    mios_dock_tick(now_ms, (uint8_t)profile.opt[OPT_ANIM_FAST], allow_vis, home_mode);
    int ep = d->open_p;
    if (!(allow_vis && mios_dock_on() && (home_mode ? (enter_p > 8) : (ep > 0)))) {
        int was = d->last_vis; mios_dock_hide(); return was;
    }
    int nc = d->last_nc, rs = nc - 3, fq = d->focus_q8;
    /* Tick snaps to a valid slot on count changes. Interpolation is bounded. */
    uint32_t key = (uint32_t)ep | ((uint32_t)fq << 9) | ((uint32_t)nc << 20) |
                   ((uint32_t)home_mode << 23) | ((uint32_t)(home_mode ? enter_p >> 1 : page) << 24);
    if (d->last_vis && d->last_key == key) return 0;

    if (!d->o[8]) {
        lv_obj_t *top = lv_display_get_layer_top(NULL);
        if (!top) return 0;
        /* Both 4/5-slot layouts and the glow fit in this fixed, transparent
         * parent. Its 96px left edge and 288px width align to 32-byte lines.
         * One damage region covers the old positions before child mutations. */
        if(!d->o[0])d->o[0]=mk_b(top,96,184,288,88,0u,0u,0);
        if(!d->o[0])return 0;
        for (int i = 1; i < 9; i++) {
            if (!d->o[i]) d->o[i] = (i < 3) ? mk_b(i < 2 ? d->o[0] : d->o[1], 500, 280, 1, 1, 0u, 255u, 0) : mk_img_h(d->o[1]);
            if (!d->o[i]) return 0;
        }
        for (int i = 0; i < (int)MIOS_DOCK_MAX_SLOTS; i++) d->c_ia[i] = 250u;
        d->c_ldest = 250u;
    }

    int gap = (6 * ep) >> 8, pad = (8 * ep) >> 8, xc = pad, bh = 22 + ((10 * ep) >> 8);
    int sol = ep > 8, ln = !sol && home_mode;
    int s0 = fq >> 8, s1 = s0 + (s0 + 1 < nc), fr = fq & 255, bi = (fq + 128) >> 8, wa_bi = 0;
    int16_t sx[MIOS_DOCK_MAX_SLOTS];
    lv_obj_invalidate(d->o[0]);
    d->last_vis = 1u; d->last_key = key;

    for (int i = 0; i < (int)MIOS_DOCK_MAX_SLOTS; i++) {
        lv_obj_t *oi = d->o[3 + i];
        if (i >= nc) { hide_obj(oi); continue; }
        int wa = md_slot_act(i, fq), w = md_slot_w(wa, ep), dest = nav_dest_at(i);
        sx[i] = (int16_t)xc;
        if (i == bi) wa_bi = wa;
        int act = sol ? (i == bi) : (i == rs), isz = act ? 18 : 16, cr = (w - isz) >> 1;
        uint8_t tag = (uint8_t)((dest << 1) | act);
        if (d->c_ia[i] != tag) { md_set_img(oi, act ? 'a' : 'i', dest); d->c_ia[i] = tag; }
        place(oi, xc + cr + (((7 - cr) * ((wa * ep) >> 8)) >> 8), (bh - isz) >> 1);
        xc += w + gap;
    }
    int tot = xc - gap + pad;

    md_box_cfg(d->o[1], 144 - (tot >> 1),
               -184 + (home_mode ? (270 - bh + ((16 * (256 - enter_p)) >> 8)) : (page == 0 ? 222 - bh : page == 1 ? 239 - bh : 272 - ((34 * ep) >> 8))),
               tot, bh, 0x0E141Eu | (sol ? 0xFF000000u : 0u), sol ? 0x3D5574u : 0u);

    int hx = sx[rs] + 9, hy = bh - 2, hw = 10, hh = 2;
    uint32_t hbg = 0xFFFFFFu | ((uint32_t)(enter_p > 255 ? 255 : enter_p) << 24), hbc = 0u;
    if (!ln) {
        hbc = lerp_rgb(acc[nav_dest_at(s0)], acc[nav_dest_at(s1)], fr);
        /* Keep the capsule over both icons at handover. Each edge extends up to 8 px. */
        int trail = (fr * (256 - fr)) >> 11;
        hx = sx[s0] + (((34 + gap) * fr) >> 8) - trail;
        hy = 3; hw = md_slot_w(256, ep) + 2 * trail; hh = bh - 6;
        hbg = 0xFF080A10u | ((hbc >> 2) & 0x3F3F3Fu);
    }
    md_box_cfg(d->o[2], hx, hy, hw, hh, hbg, hbc);

    int la = ln ? 0 : ((wa_bi * ep) >> 8);
    lv_obj_t *ol = d->o[8];
    if (la > 192) {
        int op = (la - 192) * 4 - 1, db = nav_dest_at(bi);
        if (d->c_ldest != (uint8_t)db) { md_set_img(ol, 't', db); d->c_ldest = (uint8_t)db; }
        place(ol, sx[bi] + 29, ((bh - 16) >> 1) + ((256 - la) >> 4));
        aos_thunk_img_opa(ol, (uint32_t)op);
    } else hide_obj(ol);
    return 1;
}
#endif /* !HOST_TEST */

#endif /* ASUKA_OS3_MIOS_DOCK_H */
