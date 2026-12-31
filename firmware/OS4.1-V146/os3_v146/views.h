#include "router.h"
#include "live_sprites.h"

#ifndef ASUKA_UI_DEBUG_BOUNDS
#define ASUKA_UI_DEBUG_BOUNDS 0
#endif

static inline void asuka_menu_prep_box(lv_obj_t *obj, int is_item) {
#if ASUKA_UI_DEBUG_BOUNDS
    if (obj) n3_lv_set_border(obj, 1, is_item ? 0xFF3333u : 0x3388FFu, 255u);
#else
    (void)obj; (void)is_item;
#endif
}

typedef void (*n3_set_ctl_fun_bool_fn)(uint16_t val, uint8_t cmd, uint8_t idx);
typedef void (*n3_set_ctl_fun_bool_exp_fn)(uint16_t val, uint8_t cmd, uint16_t idx);
typedef void (*n3_set_shutdown_time_fn)(uint16_t val);
typedef void (*n3_set_sound_wave_fn)(uint32_t type, uint32_t val, uint32_t extra);

static __attribute__((noinline)) void aos_set_ctl_fun_bool(uint16_t v, uint8_t c, uint8_t i) { ((n3_set_ctl_fun_bool_fn)0x400315C4u)(v, c, i); }
static __attribute__((noinline)) void aos_set_sound_wave(uint32_t t, uint32_t v, uint32_t e) { ((n3_set_sound_wave_fn)0x40179D40u)(t, v, e); }
#define n3_set_ctl_fun_bool     aos_set_ctl_fun_bool
#define n3_set_ctl_fun_bool_exp ((n3_set_ctl_fun_bool_exp_fn)0x4003164Cu)
#define n3_set_shutdown_time    ((n3_set_shutdown_time_fn)0x40031558u)
#define n3_set_sound_wave       aos_set_sound_wave

#define V_CUSTOM_THEME (-2)
#define PANEL_SLOTS    18
#define MENU_VIS_MAX   6
#define DR_OPTS_MAX    6

enum {
    PO_RAIL = 0, PO_RAIL_DIV, PO_RAIL_DOT, PO_RAIL_HL, PO_RAIL_ACC,
    PO_GLASS, PO_HDR_DIV, PO_META_CLIP, PO_BAR, PO_BAR_ACC, PO_SB_TRK, PO_SB_TH,
    PO_DRAWER, PO_DR_DIV, PO_DR_HL, PO_DR_ACC,
    PO_RDIV0,                              /* 16..20 */
    PO_PILL0 = PO_RDIV0 + 5,               /* 21..26 */
    PO_TOG0  = PO_PILL0 + MENU_VIS_MAX,    /* 27..32 */
    PO_KNOB0 = PO_TOG0 + MENU_VIS_MAX,     /* 33..38 */
    PO_BOX_CNT = PO_KNOB0 + MENU_VIS_MAX,  /* 39 */

    PO_RAIL_HDR = PO_BOX_CNT,              /* 39 */
    PO_HDR_ICO, PO_HDR_TIT, PO_DR_HDR, PO_DR_CHK,
    PO_RICO0,                              /* 44..48 */
    PO_RTXT0 = PO_RICO0 + 5,               /* 49..53 */
    PO_RLBL0 = PO_RTXT0 + 5,               /* 54..59 */
    PO_RVAL0 = PO_RLBL0 + MENU_VIS_MAX,    /* 60..65 */
    PO_DOPT0 = PO_RVAL0 + MENU_VIS_MAX,    /* 66..70 */
    PO_CNT   = PO_DOPT0 + DR_OPTS_MAX      /* 71 */
};

enum {
    MC_RAIL_BDR = 0, MC_PANE_BDR, MC_RAIL_BG, MC_PANE_BG,
    MC_RHL_BASE, MC_RHL_BDR, MC_RHL_ACC,
    MC_BAR_BASE, MC_BAR_BDR, MC_BAR_ACC,
    MC_DR_BASE,  MC_DR_BDR,  MC_DR_ACC,
    MC_SB_TH, MC_DOT, MC_DR_FRAME, MC_META,
    MC_PILL0,
    MC_TOG_BG0  = MC_PILL0 + MENU_VIS_MAX,
    MC_TOG_BDR0 = MC_TOG_BG0 + MENU_VIS_MAX,
    MC_CNT = MC_TOG_BDR0 + MENU_VIS_MAX
};
#define MC_BDR_FLAG 0x80

/* Compact animated scalar (10 B each -> unified latch + step!) */
typedef struct { int16_t cur, from; uint32_t ms; } Anim16;

typedef struct {
    lv_obj_t *o[PO_CNT];
    lv_obj_t *slots[PANEL_SLOTS];
    lv_obj_t *meta_lbl;
    int16_t last_id[PANEL_SLOTS], sx[PANEL_SLOTS], sy[PANEL_SLOTS];
    int16_t cx[PO_CNT], cw[PO_BOX_CNT], img_id[PO_CNT - PO_BOX_CNT];
    uint8_t cy[PO_CNT], ch[PO_BOX_CNT], img_opa[PO_CNT - PO_BOX_CNT];
    uint16_t col565[MC_CNT];

    /* 0=rail_w, 1=rail_y, 2=focus_y, 3=scroll, 4=dr_p, 5=dr_hl_y, 6=morph_p */
    Anim16 a[7];
    int16_t mode, row_div_cnt, row_div_w, meta_y;
    int16_t dr_last_depth, dr_last_opt, dr_last_cur, last_group, enter_dir, prev_rcur;
    uint32_t cat_swap_ms, acc_ms, odo_ms, tog_ms, acc_cur, acc_from, tog_seen, tog_prev;
    int8_t cat_swap_dir, odo_dir, tog_id, tog_from, tog_to, morph_mode;
    uint8_t meta_font_ok;
    char meta_cache[16];

    /* Transient per-frame params */
    uint32_t f_now;
    int16_t f_pw, f_dx, f_dur, f_str, f_expand, f_rail_goal, f_mp;
    int8_t f_launch, f_root, f_in_dr, f_group, f_pcat, f_bdep, f_cp, f_cnt, f_vis, f_rcur;
} PanelMenu;

enum { AN_RW = 0, AN_RY, AN_FY, AN_SC, AN_DR, AN_DH, AN_MP };

static PanelMenu *pm_store;
static inline PanelMenu *pm_store_get(void) { return pm_store; }
#define PM_STORE_CACHE() PanelMenu *const pm_store = pm_store_get(); (void)pm_store
#define g_pm (*pm_store)
#define last_id (g_pm.last_id)
#define sx (g_pm.sx)
#define sy (g_pm.sy)
#define slots (g_pm.slots)
static lv_obj_t *panel;
static int16_t used, old_used, oldpage = -1, oldrow = -1, olddepth = -1;
static uint32_t enter_ms, next_draw;
static int16_t online, panel_anim_live;
/* ui_clock shared with home animation sampling. */
static unsigned panel_delay(unsigned now){
    if(!panel_anim_live)return 80u;
    motion_commit(&ui_clock,now,g_key_this_tick);
    return motion_wait(&ui_clock,now);
}



_Static_assert(168*16+54*13<=144*24,"voltage/alert bounds");
/* menu_crumb_fld backed by BootHeapBlock.fld[4] */
#include "cp_wait.h"
#define read_setting_word ((void (*)(uint16_t))0x40042EC0u)

#define M 500
static __attribute__((noinline)) const char *menu_path(int id) {
    if (id < M) return v_path(id);
    if(id>=M+70 && id<=M+81)return ring_p3(id<M+76?"ico":"ica",(id-M-70)%6);
    if(id==M+17)id=M+7;
    if(id==M+47)id=M+27;
    char s[8] = "m00.png";
    s[1] = (char)('0' + (id - M) / 10);
    s[2] = (char)('0' + (id - M) % 10);
    return aos_pfx(s);
}

static __attribute__((noinline)) uint16_t rgb565_tag(uint32_t c) {
    return (uint16_t)(((c >> 8) & 0xF800u) | ((c >> 5) & 0x07E0u) | ((c >> 3) & 0x1Fu));
}

static __attribute__((noinline)) void pm_pos(int idx, int x, int y) {
    PanelMenu *m = &g_pm;
    uint8_t yb = (uint8_t)(y + 16);
    if (m->o[idx] && (m->cx[idx] != x || m->cy[idx] != yb)) {
        place(m->o[idx], x, y);
        m->cx[idx] = (int16_t)x;
        m->cy[idx] = yb;
    }
}

static __attribute__((noinline)) void pm_hide(int idx) { pm_pos(idx, 500, 0); }
static __attribute__((noinline)) void pm_hide_range(int a, int b) { for (int i = a; i < b; i++) pm_hide(i); }

static __attribute__((noinline)) void pm_rect(int idx, int x, int y, int w, int h) {
    PanelMenu *m = &g_pm;
    lv_obj_t *o = m->o[idx];
    if (!o) return;
    if (m->cw[idx] != w || m->ch[idx] != (uint8_t)h) {
        n3_lv_set_size(o, w, h);
        m->cw[idx] = (int16_t)w;
        m->ch[idx] = (uint8_t)h;
    }
    pm_pos(idx, x, y);
}

static __attribute__((noinline)) void pm_col(int obj_idx, int ci_fl, uint32_t c) {
    PanelMenu *m = &g_pm;
    lv_obj_t *o = m->o[obj_idx];
    int ci = ci_fl & 0x7F;
    uint16_t tag = rgb565_tag(c);
    if (!o || m->col565[ci] == tag) return;
    if (ci_fl & MC_BDR_FLAG) n3_lv_set_border(o, 1, c, 255u);
    else n3_lv_set_bg_color(o, c, 255u);
    m->col565[ci] = tag;
}

#define PM_PILL_PK(bi, ai, cb, ay) ((uint32_t)(bi) | ((uint32_t)(ai) << 8) | ((uint32_t)(cb) << 16) | ((uint32_t)(ay) << 24))
static __attribute__((noinline)) void pm_pill(uint32_t pk, int x, int y, int w, int h,
                                              uint32_t bg, uint32_t bdr, uint32_t acc) {
    int bi = (int)(pk & 0xFFu), ai = (int)((pk >> 8) & 0xFFu);
    int cb = (int)((pk >> 16) & 0xFFu), ay = (int)((pk >> 24) & 0xFFu);
    pm_rect(bi, x, y, w, h);
    pm_rect(ai, 3, ay, 3, h - ay * 2);
    pm_col(bi, cb, bg);
    pm_col(bi, (cb + 1) | MC_BDR_FLAG, bdr);
    pm_col(ai, cb + 2, acc);
}

static __attribute__((noinline)) void pm_img(int idx, int id, int x, int y, int opa) {
    PanelMenu *m = &g_pm;
    lv_obj_t *im = m->o[idx];
    if (!im) return;
    if (id == -1 || opa <= 4) { pm_hide(idx); return; }
    int si = idx - PO_BOX_CNT;
    if (m->img_id[si] != id) {
        if (m->img_id[si] >= M + 61 && m->img_id[si] <= M + 66) {
            const void *old = lv_image_get_src(im);
            if (old) lv_image_cache_drop(old);
        }
        const char *p;
        if (id <= -10) {
            static const char k[3] = { 'o', 'a', 'h' };
            char cp[11] = "c_ico0.png";
            int e = -id - 10;
            cp[4] = k[e / 5];
            cp[5] = (char)('0' + (e % 5));
            p = aos_pfx(cp);
        } else {
            p = menu_path(id);
        }
        lv_image_set_src(im, p);
        m->img_id[si] = (int16_t)id;
    }
    pm_pos(idx, x, y);
    uint8_t op = (uint8_t)(opa > 255 ? 255 : opa);
    if (m->img_opa[si] != op) { aos_thunk_img_opa(im, op); m->img_opa[si] = op; }
}

static __attribute__((noinline)) void pm_img255(int idx, int id, int x, int y) { pm_img(idx, id, x, y, 255); }

static __attribute__((noinline)) int lerp8(int a, int b, int p) { return a + (((b - a) * p) >> 8); }
static __attribute__((noinline)) int norm_t256(unsigned ms, int dur) {
    return (dur <= 0 || ms >= (unsigned)dur) ? 256 : (int)(ms * 256u / (unsigned)dur);
}

static __attribute__((noinline)) void an_latch(int idx, int goal, int snap) {
    Anim16 *a = &g_pm.a[idx];
    if (snap) a->cur = (int16_t)goal;
    a->from = a->cur;
    a->ms = g_pm.f_now - (snap ? 0u : 16u);
}

static __attribute__((noinline)) int an_step(int idx, int goal, int dur, int back) {
    Anim16 *a = &g_pm.a[idx];
    int t = norm_t256(g_pm.f_now - a->ms, dur);
    if (t < 256) panel_anim_live = 1;
    a->cur = (int16_t)(a->from + (((goal - a->from) * (back ? ease_out_back(t) : ease_out_cubic(t))) >> 8));
    return a->cur;
}

static int glide(unsigned ms, int dur) { return ease_out_cubic(norm_t256(ms, dur)); }
static int stretch_t(int t) { return (t <= 0 || t >= 256) ? 0 : ((t * (256 - t)) >> 6); }
static int motion_ms(void) { return profile.opt[OPT_ANIM_FAST] == 2 ? 0 : profile.opt[OPT_ANIM_FAST] ? 230 : 340; }
static int is_drawer_depth(int d) { return d == OPTION_PICKER || d == 4 || d == 7; }

static void drop_slot_cache(int n) {
    if (!slots[n]) return;
    const void *prev = lv_image_get_src(slots[n]);
    if (prev) lv_image_cache_drop(prev);
}

static __attribute__((noinline)) void reset_chrome_caches(void) {
    PanelMenu *m = &g_pm;
    m->mode = m->row_div_cnt = m->row_div_w = m->meta_y = -1;
    for (int i = 0; i < PO_CNT; i++) { m->cx[i] = 500; m->cy[i] = 255u; }
    for (int i = 0; i < PO_BOX_CNT; i++) { m->cw[i] = -1; m->ch[i] = 255u; }
    for (int i = 0; i < PO_CNT - PO_BOX_CNT; i++) m->img_opa[i] = 255u;
    for (int i = 0; i < MC_CNT; i++) m->col565[i] = 0xFFFFu;
}

static __attribute__((noinline)) void hide_glass_chrome(void) {
    hide_obj(g_pm.o[PO_RAIL]);
    hide_obj(g_pm.o[PO_GLASS]);
    hide_obj(g_pm.o[PO_DRAWER]);
    reset_chrome_caches();
}

static __attribute__((noinline)) void release_panel_cache(void) {
    if(!pm_store)return;
    PanelMenu *m = &g_pm;
    wait_page(0, 0);
    hide_glass_chrome();
    if (fx && fx->scene == FX_MENU) fx_release();
    for (int i = PO_BOX_CNT; i < PO_CNT; i++) {
        if (m->o[i]) { clear_img(m->o[i]); }
        m->img_id[i - PO_BOX_CNT] = -1;
    }
    for (int i = 0; i < PANEL_SLOTS; i++) {
        if (slots[i]) {
            if (i == 0) drop_slot_cache(0);
            clear_img(slots[i]); sx[i] = 500; last_id[i] = -1;
        }
    }
    m->tog_seen = 0u; m->tog_id = -1; m->a[AN_DR].cur = m->a[AN_DR].from = 0;
    m->dr_last_depth = -1; m->last_group = -1;
    old_used = 0;
}

static __attribute__((noinline)) void sprite(int id, int x, int y) {
    PM_STORE_CACHE();
    if (used >= PANEL_SLOTS) return;
    int n = used++;
    if (!slots[n]) {
        slots[n] = make_img(panel, x, y, menu_path(id));
        if (!slots[n]) return;
#if ASUKA_UI_DEBUG_BOUNDS
        asuka_menu_prep_box(slots[n], 1);
#endif
        sx[n] = (int16_t)x; sy[n] = (int16_t)y; last_id[n] = (int16_t)id;
    } else {
        if (last_id[n] != id) {
            if (page < 4) drop_slot_cache(n);
            lv_image_set_src(slots[n], menu_path(id));
            last_id[n] = (int16_t)id;
        }
        if (sx[n] != x || sy[n] != y) { place(slots[n], x, y); sx[n] = (int16_t)x; sy[n] = (int16_t)y; }
    }
}

static __attribute__((noinline)) void number(int v, int x, int y) {
    if (v == -99999) { sprite(V_num10, x, y); sprite(V_num10, x + 17, y); return; }
    if (v < 0) { sprite(V_num10, x, y); v = -v; x += 17; }
    int div = 1;
    while (v / div > 9 && div < 10000) div *= 10;
    while (div) { sprite(V_num0 + v / div % 10, x, y); x += 17; div /= 10; }
}

static __attribute__((noinline)) int read_valid_speed01(int *valid_out) {
    int32_t raw = n3_get_exchanged_data(N3_PROP_DISPLAY_SPEED);
    if (raw < 0 || raw > 2500) { if (valid_out) *valid_out = 0; return 0; }
    if (valid_out) *valid_out = 1;
    return (int)raw;
}

static __attribute__((noinline)) int read_valid_soc(int *valid_out) {
    int32_t raw = n3_get_exchanged_data(N3_PROP_BATTERY_SOC);
    if (raw < 0 || raw > 100) { if (valid_out) *valid_out = 0; return 0; }
    if (valid_out) *valid_out = 1;
    return (int)raw;
}

static int read_tcs_state(void) {
    int32_t sup = n3_get_exchanged_data(N3_PROP_TCS_SUPPORT);
    if (sup == 0) return -2;
    if (sup != 1) return -1;
    int32_t on = n3_get_exchanged_data(N3_PROP_TCS_ONOFF);
    if (on < 0 || on > 1) return -1;
    return (int)on;
}

#include "settings_tx.h"

static int vcu_bool_val(int32_t sup, int32_t raw, int invert) {
    if (sup == 0) return V_val24;
    if (sup < 0 || raw < 0 || raw > 1) return V_val25;
    int on = invert ? !raw : !!raw;
    return on ? V_val1 : V_val0;
}

static int option_value(int n, int cp, int v) {
    static const struct { uint8_t id, inv; uint16_t sup, raw; } vb[6] = {
        {1, 1, (uint16_t)(AOS_PCODE(N3_PROP_ABS_SUPPORT) + 1u),    AOS_PCODE(N3_PROP_ABS_ONOFF)},
        {3, 1, (uint16_t)(AOS_PCODE(N3_PROP_SEAT_SUPPORT) + 1u),   AOS_PCODE(N3_PROP_DISABLE_SEAT)},
        {4, 1, 0u,                                                 AOS_PCODE(N3_PROP_DISABLE_SIDE)},
        {5, 0, (uint16_t)(AOS_PCODE(N3_PROP_SLOPE_SUPPORT) + 1u),  AOS_PCODE(N3_PROP_SLOPE_ONOFF)},
        {6, 0, 0u,                                                 AOS_PCODE(N3_PROP_AUTO_SHUTDOWN)},
        {7, 0, (uint16_t)(AOS_PCODE(N3_PROP_BT_SPK_INSTALL) + 1u), AOS_PCODE(N3_PROP_SOUND_SW)},
    };
    if (page == 4 && depth == 1 && cat == 0 && n == setting_focus && n < OS2_VCU_ITEMS) {
        int reg = setting_index(n);
        if (reg != 0 && !setting_is_fresh(n, last_tick_ms)) {
            uint16_t sp = (n == 0) ? (uint16_t)(AOS_PCODE(N3_PROP_TCS_SUPPORT) + 1u) : 0u;
            for (int i = 0; i < 4; i++) if (vb[i].id == n) sp = vb[i].sup;
            return (sp && aos_thunk_get_prop_c(sp - 1u) == 0) ? V_val24 : V_val25;
        }
    }
    switch (n) {
        case 0: {
            if (page == 4) {
                int32_t sup = n3_get_exchanged_data(N3_PROP_TCS_SUPPORT);
                if (sup == 0) return V_val24;
                if (sup != 1) return V_val25;
                int32_t cur = n3_get_exchanged_data(N3_PROP_SCREEN_CTL_BOOL2);
                if (cur < 0 || cur >= 65535) return V_val25;
                return ((cur >> 13) & 1) ? V_val0 : V_val1;
            }
            int st = read_tcs_state();
            return (st == -2) ? V_val24 : (st < 0 ? V_val25 : (st ? V_val1 : V_val0));
        }
        case 1: case 3: case 4: case 5: case 6: case 7: {
            for (int i = 0; i < 6; i++) if (vb[i].id == n)
                return vcu_bool_val(vb[i].sup ? aos_thunk_get_prop_c(vb[i].sup - 1u) : 1,
                                    aos_thunk_get_prop_c(vb[i].raw), vb[i].inv);
            return V_val25;
        }
        case 2: {
            int32_t part = n3_get_exchanged_data(N3_PROP_IS_PART_ENERGY);
            int32_t er = n3_get_exchanged_data(part > 0 ? N3_PROP_S_ENERGY_RECOVER : N3_PROP_ENERGY_RECOVER);
            return (er < 0 || er > 2) ? V_val25 : (er == 0 ? V_val0 : (er == 1 ? V_val22 : V_val23));
        }
        case 8: {
            if (n3_get_exchanged_data(N3_PROP_BT_SPK_INSTALL) <= 0) return V_val24;
            int32_t lvl = n3_get_exchanged_data(N3_PROP_SOUND_LVL);
            return lvl < 0 ? V_val25 : (lvl <= 0x21 ? V_val26 : (lvl <= 0x43 ? V_val27 : V_val28));
        }
        case 9: return V_gear0 + map_gear_index(n3_get_exchanged_data(N3_PROP_GEAR_STATE));
        default: break;
    }
    if (n == 12) return v == 0 ? M + 57 : v == 1 ? V_val4 : v == 2 ? V_ring : M + 28 + v - 3;
    if (n == 13) return v == 2 ? V_val0 : V_val5 + v;
    if (n == 18) return cp ? V_val7 : V_val8;
    if (n == 19) return (cp == 2) ? V_val9 : V_val10;
    if (n == 20) return online ? V_val9 : V_val10;
    if (n == 10 || n == 11) return v ? (n == 10 ? V_val14 : V_val17) + v - 1 : V_val0;
    if (n == ITEM_MEM_PROBE) return v ? (M + 83) : (M + 47);
    if (n >= 14 && n <= 33) {
        static const int16_t base[20] = {
            V_val0, V_val0, V_val20, V_val0, -1, -1, -1, V_page0,
            -V_val11, M + 18, M + 23, M + 25, V_val0, V_val0, V_val0, V_val0,
            -(M + 32), -(M + 32), M + 47, V_val0
        };
        int b = base[n - 14];
        if (b < -1) return -b;
        if (b >= 0) return b + v;
    }
    return V_val25;
}

static __attribute__((noinline)) int value(int n, int cp) {
    if (n == ITEM_GE2D && ge_requested) {
        if (g_ge2d.disabled_by_fault || g_ge2d.ownership_paused ||
            (g_ge2d.probed && !g_ge2d.stage1.stage1_ready) ||
            (g_ge2d.stage2.ran && !g_ge2d.stage2.passed) || ge_cp_no_mem) return M + 45;
        return ge_cp_gui_path() ? M + 46 : M + 44;
    }
    if (n == ITEM_MEM_PROBE && mrp_mode) {
        return g_mem_reclaim_on ? (M + 84) : (M + 85);
    }
    return option_value(n, cp, option_get(n));
}
static int item_title(int n) {
    if (n == ITEM_MEM_PROBE) return M + 82;
    if (n == ITEM_RADAR_UI) return M + 49;
    return n == ITEM_GE2D ? M + 43 : n < 23 ? V_item0 + n : M + 9 + n - 23;
}

static __attribute__((noinline)) int is_toggle_item(int id, int val, int *on_out) {
    if (id == 24 && (val == M + 23 || val == M + 24)) { *on_out = (val == M + 23); return 1; }
    if (id == ITEM_RADAR_UI && (val == V_val0 || val == V_val1)) { *on_out = (val == V_val1); return 1; }
    if (id < 32 && ((1u << id) & 0x3C02C0FBu) && (val == V_val0 || val == V_val1)) { *on_out = (val == V_val1); return 1; }
    return 0;
}

static __attribute__((noinline)) void fmt_panel_meta(char *out, int launch, int root, int moving, int cur, int cnt) {
    char *p = out;
    if (moving && !launch) {
        p = put_str(p, "\xE8\xA1\x8C\xE8\xBD\xA6\xE9\x94\x81\xE5\xAE\x9A");
        *p = '\0'; return;
    }
    if (root) {
        p = put_str(p, "\xE9\xA2\x84\xE8\xA7\x88 ");
        p = put_uint(p, (uint32_t)(cnt > 0 ? cnt : 0));
        p = put_str(p, "\xE9\xA1\xB9");
        *p = '\0'; return;
    }
    int c1 = cur + 1;
    if (c1 < 10) *p++ = '0';
    p = put_uint(p, (uint32_t)c1);
    p = put_str(p, " / ");
    if (cnt < 10) *p++ = '0';
    p = put_uint(p, (uint32_t)(cnt > 0 ? cnt : 1));
    *p = '\0';
}

static __attribute__((noinline)) void draw_rail(void) {
    PanelMenu *m = &g_pm;
    int rw = m->a[AN_RW].cur, root = m->f_root, grp = m->f_group, ep = m->f_expand;
    int rx = 4, ry = 6, rh = 232;
    if (m->morph_mode && m->f_mp < 256) {
        int mp = m->f_mp;
        if (m->morph_mode == 1) rx = lerp8(-126, 4, mp);
        else if (m->morph_mode == 3) { ry = lerp8(29, 6, mp); rw = lerp8(152, rw, mp); rh = lerp8(208, 232, mp); }
    }
    pm_rect(PO_RAIL, rx, ry, rw, rh);
    pm_rect(PO_RAIL_DIV, 8, 29, rw - 16, 1);
    pm_col(PO_RAIL, MC_RAIL_BDR | MC_BDR_FLAG, root ? m->acc_cur : 0x25354Au);

    int h_opa = ep > 38 ? ((ep - 38) * 255 / 218) : 0;
    if (h_opa > 8) { pm_img(PO_RAIL_HDR, M + 35, 10, 1, h_opa); pm_hide(PO_RAIL_DOT); }
    else { pm_hide(PO_RAIL_HDR); pm_pos(PO_RAIL_DOT, (rw - 6) / 2, 12); pm_col(PO_RAIL_DOT, MC_DOT, m->acc_cur); }

    int r_str = (root && m->a[AN_RY].from != m->f_rail_goal) ? ((m->f_str * 6) >> 8) : 0;
    pm_pill(PM_PILL_PK(PO_RAIL_HL, PO_RAIL_ACC, MC_RHL_BASE, 7), 4, m->a[AN_RY].cur - (r_str >> 1), rw - 10, 34 + r_str,
            root ? 0x1E3148u : 0x152132u, root ? m->acc_cur : 0x354D69u, root ? m->acc_cur : 0x1F4D99u);

    for (int i = 0; i < 5; i++) {
        int cur = (i == grp), ix_c = (rw - 18) >> 1;
        int ix = ix_c + (((12 + ((cur && root) ? 2 : 0)) - ix_c) * ep >> 8);
        pm_img255(PO_RICO0 + i, -(10 + (cur ? 5 : 0) + i), ix, 43 + i * 38);
        int tp = ep - i * 12;
        tp = tp <= 0 ? 0 : (tp >= 192 ? 255 : ((tp * 255) / 192));
        pm_img(PO_RTXT0 + i, M + 1 + i, 33 - (((255 - tp) * 10) >> 8) + ((cur && root) ? 2 : 0), 37 + i * 38, tp);
    }
}

static __attribute__((noinline)) void draw_rows(void) {
    PanelMenu *m = &g_pm;
    int sw_used = 0;
    int sc = m->a[AN_SC].cur, base = sc / 32;
    int pill_w = (m->f_bdep == 2) ? 108 : 90;
    int r_pad = (m->f_cnt > m->f_vis) ? 14 : 10;
    int pill_x = m->f_pw - r_pad - pill_w, tog_x = m->f_pw - r_pad - 36;
    int stg_dur = m->f_dur * 3 / 4;
    unsigned swap_age = m->f_now - m->cat_swap_ms;
    uint32_t pill_foc = 0x23416Au;
    uint32_t acc_hi = lerp_rgb(m->acc_cur, 0xFFFFFFu, 72);

    for (int s = 0; s < MENU_VIS_MAX; s++) {
        int j = base + s;
        if (s >= m->f_vis || j >= m->f_cnt) {
            pm_hide(PO_RLBL0 + s); pm_hide(PO_RVAL0 + s);
            pm_hide(PO_PILL0 + s); pm_hide(PO_TOG0 + s);
            continue;
        }
        int stg = 256;
        if ((m->f_root || m->f_bdep == 1) && stg_dur > 0) {
            int delay = s * 20;
            stg = ((int)swap_age <= delay) ? 0 : glide(swap_age - (unsigned)delay, stg_dur);
        }
        int sy_row = 36 + j * 32 - sc + (((256 - stg) * m->cat_swap_dir * 13) >> 8);
        int row_opa = (stg * (m->f_in_dr ? 130 : 255)) >> 8;

        int label = 0, val = -1, item_id = -1;
        if (m->f_bdep == 6) label = V_page0 + j;
        else if (m->f_root || m->f_bdep == 1) {
            item_id = items[cat_start[m->f_pcat] + j];
            label = item_title(item_id);
            val = value(item_id, m->f_cp);
        } else if (m->f_bdep == 2) {
            int k = j + (edit == 4 ? 3 : 0);
            label = k == OS2_KEYS ? M + 34 : V_key0 + k;
            if (k < OS2_KEYS) val = edit == 1 && k == 7 ? V_cp_select : V_act0 + profile.map[edit][k];
        } else if (m->f_bdep == 3) {
            label = V_act0 + j;
            if (profile.map[edit][keypos] == j) val = M + 31;
        }

        int is_foc = (!m->f_root && j == m->f_rcur);
        pm_img(PO_RLBL0 + s, label, 18 + m->f_dx + (is_foc ? 3 : 0), sy_row + 1, row_opa);

        int tog_on = 0;
        if (item_id >= 0 && is_toggle_item(item_id, val, &tog_on)) {
            uint32_t bit = 1u << (item_id == ITEM_RADAR_UI ? 31 : item_id);
            int prev_on = (m->tog_prev & bit) ? 1 : 0;
            if ((m->tog_seen & bit) && prev_on != tog_on) {
                m->tog_id = (int8_t)item_id; m->tog_from = (int8_t)prev_on; m->tog_to = (int8_t)tog_on;
                m->tog_ms = m->f_now - 16u; panel_anim_live = 1;
            }
            m->tog_seen |= bit;
            if (tog_on) m->tog_prev |= bit; else m->tog_prev &= ~bit;
            pm_hide(PO_RVAL0 + s); pm_hide(PO_PILL0 + s);

            int t_pos = tog_on ? 256 : 0, t_str = 0;
            if (m->tog_id == item_id && m->f_dur > 0) {
                int tt = norm_t256(m->f_now - m->tog_ms, m->f_dur);
                t_pos = (m->tog_from ? 256 : 0) + (m->tog_to - m->tog_from) * ease_out_back(tt);
                t_str = stretch_t(tt);
            }
            int tc = t_pos < 0 ? 0 : (t_pos > 256 ? 256 : t_pos);
            pm_pos(PO_TOG0 + s, tog_x, sy_row + 6);
            pm_col(PO_TOG0 + s, MC_TOG_BG0 + s, lerp_rgb(0x282E3Au, m->acc_cur, tc));
            pm_col(PO_TOG0 + s, (MC_TOG_BDR0 + s) | MC_BDR_FLAG, lerp_rgb(0x384152u, acc_hi, tc));

            int kw = 12 + ((t_str * 6) >> 8), kh = 12 - ((t_str * 2) >> 8);
            int kx = 8 + (t_pos >> 4) - (kw >> 1);
            if (kx < 1) kx = 1; else if (kx + kw > 31) kx = 31 - kw;
            if(m->tog_id==item_id && (unsigned)(kw-12)<=6 &&
               fx_draw(SWITCH,kw-12,tog_x+1+kx,sy_row+9,0)){pm_hide(PO_KNOB0+s);sw_used=1;}
            else pm_rect(PO_KNOB0 + s, kx, 8 - (kh >> 1), kw, kh);
        } else {
            pm_hide(PO_TOG0 + s);
            if (val >= 0 && stg > 40) {
                pm_rect(PO_PILL0 + s, pill_x, sy_row + 3, pill_w, 24);
                pm_col(PO_PILL0 + s, MC_PILL0 + s, is_foc ? pill_foc : 0x162233u);
                pm_img(PO_RVAL0 + s, val, pill_x + 6, sy_row + 1, row_opa);
            } else {
                pm_hide(PO_PILL0 + s); pm_hide(PO_RVAL0 + s);
            }
        }
    }
    if (!sw_used) fx_hide(SWITCH);
}

static __attribute__((noinline)) void draw_drawer(void) {
    PanelMenu *m = &g_pm;
    int dr_p = m->a[AN_DR].cur;
    if (dr_p <= 2 || m->dr_last_depth < 0) { pm_hide(PO_DRAWER); return; }

    pm_pos(PO_DRAWER, 486 - ((208 * dr_p) >> 8), 6);
    pm_col(PO_DRAWER, MC_DR_FRAME | MC_BDR_FLAG, m->acc_cur);

    int d_dep = m->f_in_dr ? depth : m->dr_last_depth;
    int d_opt = m->f_in_dr ? option_id : m->dr_last_opt;
    int d_cur = m->f_in_dr ? cursor : m->dr_last_cur;
    int d_cnt = (d_dep == OPTION_PICKER) ? item_limits[d_opt] : 1;
    if (d_cnt > DR_OPTS_MAX) d_cnt = DR_OPTS_MAX;
    pm_img(PO_DR_HDR, (d_dep == OPTION_PICKER) ? item_title(d_opt) : (d_dep == 7 ? M + 16 : M + 8), 12, 1, 255);

    int dh_goal = 36 + d_cur * 32, dh_dur = (m->f_dur * 3) >> 2;
    int dh_y = an_step(AN_DH, dh_goal, dh_dur, 1);
    int dh_str = (m->a[AN_DH].from != dh_goal) ? ((stretch_t(norm_t256(m->f_now - m->a[AN_DH].ms, dh_dur)) * 5) >> 8) : 0;
    pm_pill(PM_PILL_PK(PO_DR_HL, PO_DR_ACC, MC_DR_BASE, 5), 8, dh_y - (dh_str >> 1), 180, 28 + dh_str, 0x21364Fu, m->acc_cur, m->acc_cur);

    int cur_saved = (d_dep == OPTION_PICKER) ? option_get(d_opt) : -1;
    for (int k = 0; k < DR_OPTS_MAX; k++) {
        int oid = (k < d_cnt) ? ((d_dep == OPTION_PICKER) ? option_value(d_opt, m->f_cp, k) : (d_dep == 7 ? M + 33 : V_val11)) : -1;
        pm_img(PO_DOPT0 + k, oid, 18 + (k == d_cur ? 3 : 0), 36 + k * 32, 255);
    }
    if (cur_saved >= 0 && cur_saved < d_cnt) pm_img(PO_DR_CHK, M + 31, 146, 36 + cur_saved * 32, 255);
    else pm_hide(PO_DR_CHK);
}

static __attribute__((noinline)) void pm_set_meta(int launch, int root, int moving, int cur, int cnt, int x, int y, int my, uint32_t mcol) {
    PanelMenu *m = &g_pm;
    if (!m->meta_lbl) return;
    char mbuf[24];
    fmt_panel_meta(mbuf, launch, root, moving, cur, cnt);
    pm_pos(PO_META_CLIP, x, y);
    if (m->meta_y != my) { place(m->meta_lbl, 0, my); m->meta_y = (int16_t)my; }
    uint16_t tag = rgb565_tag(mcol);
    if (m->col565[MC_META] != tag) { n3_lv_set_text_color(m->meta_lbl, mcol); m->col565[MC_META] = tag; }
    set_cjk_lbl(m->meta_lbl, m->meta_cache, sizeof(m->meta_cache), mbuf, &m->meta_font_ok, 1);
}

static __attribute__((noinline)) void draw_quick_menu(unsigned now, int changed) {
        /* V111 (OS3.9.79) Clean Quick Menu: Left Radial Arc + Right Sculpted 4px Metallic-Glass Stage */
        static const uint32_t d_acc[6] = { 0xE2E8F0u, 0x22D672u, 0x3DCCFFu, 0x34D399u, 0xA78BFAu, 0xFF7A48u };
        static const uint8_t ax[5] = { 118, 116, 110, 100, 86 };
        static const uint8_t ay[5] = {   0,  26,  52,  77, 100 };
        PanelMenu *m = &g_pm;
        int nc = nav_count(), dur = motion_ms();
        int cur = (cursor >= 0 && cursor < nc) ? cursor : 0;
        int dest = nav_dest_at(cur);
        m->f_now = now;
        if (changed) {
            int snap = (oldpage != 5);
            int gq8 = cur * 256;
            if (!snap) {
                int diff = gq8 - m->a[AN_FY].cur, half = nc * 128;
                if (diff > half) m->a[AN_FY].cur += (int16_t)(nc * 256);
                else if (diff < -half) m->a[AN_FY].cur -= (int16_t)(nc * 256);
            }
            an_latch(AN_FY, gq8, snap);
            m->acc_ms = now - (snap ? 0u : 16u);
            m->acc_from = snap ? (m->acc_cur = d_acc[dest]) : m->acc_cur;
        }
        if (m->mode != 5) {
            static const uint8_t h5[] = { PO_RAIL_DIV, PO_RAIL_DOT, PO_RAIL_HL, PO_RAIL_HDR,
                                          PO_HDR_DIV, PO_DRAWER, PO_SB_TRK, PO_SB_TH, PO_HDR_ICO };
            for (unsigned i = 0u; i < sizeof(h5); i++) pm_hide(h5[i]);
            pm_hide_range(PO_RDIV0, PO_TOG0 + MENU_VIS_MAX);
            pm_hide_range(PO_RICO0, PO_RTXT0 + 5);
            pm_hide_range(PO_RLBL0 + 1, PO_RVAL0 + MENU_VIS_MAX);
            if (m->o[PO_RAIL]) set_radius(m->o[PO_RAIL], 16u);
            if (m->o[PO_GLASS]) set_radius(m->o[PO_GLASS], 12u);
            m->mode = 5; m->row_div_cnt = -1;
        }
        int ent_p = glide(now - enter_ms, dur);
        if (ent_p < 256) panel_anim_live = 1;
        int f_dur = dur * 4 / 5, f_t = norm_t256(now - m->a[AN_FY].ms, f_dur);
        int arc_q8 = an_step(AN_FY, cur * 256, f_dur, 1);
        int acc_p = glide(now - m->acc_ms, dur * 3 / 4);
        if (acc_p < 256) panel_anim_live = 1;
        m->acc_cur = lerp_rgb(m->acc_from, d_acc[dest], acc_p);

        /* Left Q4 Radial Arc + Polar Rotating Icons */
        int lx = -((28 * (256 - ent_p)) >> 8);
        sprite(M + 60, lx, 20);
        for (int i = 0; i < nc; i++) {
            int d = i * 256 - arc_q8, half = nc * 128;
            while (d > half) d -= nc * 256;
            while (d < -half) d += nc * 256;
            int ad = d < 0 ? -d : d;
            int seg = ad >> 7, frac = ad & 127;
            int px = (seg >= 4) ? ax[4] : (ax[seg] + (((ax[seg + 1] - ax[seg]) * frac) >> 7));
            int py = (seg >= 4) ? ay[4] : (ay[seg] + (((ay[seg + 1] - ay[seg]) * frac) >> 7));
            sprite(M + ((i == cur) ? 76 : 70) + nav_dest_at(i), px - 10 + lx, 132 + (d < 0 ? -py : py) - 10);
        }

        /* Right Sculpted 4px Metallic-Glass Stage (PO_RAIL outer housing + PO_GLASS recessed card) */
        int rx = 158 - lx;
        pm_rect(PO_RAIL, rx - 4, 20, 320, 220);
        pm_col(PO_RAIL, MC_RAIL_BG, 0x1A2433u);
        pm_col(PO_RAIL, MC_RAIL_BDR | MC_BDR_FLAG, lerp_rgb(0x425670u, m->acc_cur, 80));
        pm_rect(PO_GLASS, rx, 24, 312, 212);
        pm_col(PO_GLASS, MC_PANE_BG, 0x0D1420u);
        pm_col(PO_GLASS, MC_PANE_BDR | MC_BDR_FLAG, lerp_rgb(0x28384Eu, m->acc_cur, 96));
        pm_set_meta(1, 0, 0, cur, nc, 250, 12, 0, lerp_rgb(0xA8BACCu, m->acc_cur, 110));
        int stage_dy = (10 * (256 - ease_out_cubic(f_t))) >> 8;
        pm_img255(PO_RLBL0, M + 61 + dest, 20, 12 + stage_dy);

        int b_str = (m->a[AN_FY].from != cur * 256) ? ((stretch_t(f_t) * 5) >> 8) : 0;
        if ((unsigned)b_str <= 5 && fx_draw(QUICK, b_str, 8, 172 - (b_str >> 1), m->acc_cur)) pm_hide(PO_BAR);
        else {
            fx_hide(QUICK);
            pm_pill(PM_PILL_PK(PO_BAR, PO_BAR_ACC, MC_BAR_BASE, 5), 8, 172 - (b_str >> 1), 296, 29 + b_str,
                    0x152031u, lerp_rgb(0x344860u, m->acc_cur, 130), m->acc_cur);
        }
        pm_img255(PO_HDR_TIT, M + 67, 88, 173);
}

static __attribute__((noinline)) void draw_list(int view, int cp, int moving, unsigned now, int changed) {
    if (view == 5) { draw_quick_menu(now, changed); return; }

    #define MIOS_ACC 0x2979FFu
    PanelMenu *m = &g_pm;
    int root = !depth, in_dr = is_drawer_depth(depth);
    int group = root ? cursor : category_row(cat);
    int pcat = root ? cat_order[cursor] : cat;
    int vis_rows = 6, base_depth = in_dr ? 1 : depth;
    int count = (root || in_dr) ? cat_vis_count(pcat) : rows();
    int rcur = root ? 0 : (in_dr ? return_row : cursor);
    if (rcur >= count) rcur = count > 0 ? count - 1 : 0;
    int first = rcur > 4 ? rcur - 4 : 0;
    if (first > count - 6) first = count > 6 ? count - 6 : 0;

    int title = (root || base_depth == 1) ? M + 1 + group :
                base_depth == 2 ? V_page0 + edit : base_depth == 3 ? V_key0 + keypos : M + 7;
    int rail_goal = 34 + group * 38, goal_y = 36 + (rcur - first) * 32, dur = motion_ms();
    m->f_now = now;

    if (changed) {
        int snap = (view != oldpage);
        int was_dr = (oldpage == 4 && is_drawer_depth(olddepth));
        int reset_d = (base_depth != (was_dr ? 1 : olddepth));
        if (snap) {
            if (oldpage == 5) m->morph_mode = 1;
            else if (g_settings_from_sb) m->morph_mode = 3;
            else m->morph_mode = 0;
            g_settings_from_sb = 0u;
            an_latch(AN_MP, m->morph_mode ? 0 : 256, 1);
        }
        if (snap || ((olddepth == 0) != (depth == 0))) an_latch(AN_RW, root ? 126 : 44, snap);
        if (snap || was_dr != in_dr) {
            an_latch(AN_DR, in_dr ? 256 : 0, snap);
            if (in_dr) {
                m->dr_last_depth = (int16_t)depth; m->dr_last_opt = (int16_t)option_id; m->dr_last_cur = (int16_t)cursor;
                an_latch(AN_DH, 36 + cursor * 32, 1);
            }
        } else if (in_dr && cursor != oldrow) {
            an_latch(AN_DH, 36 + cursor * 32, 0);
            m->dr_last_cur = (int16_t)cursor;
        }
        if (snap || group != m->last_group) {
            int d = group - m->last_group;
            m->cat_swap_dir = snap ? 1 : ((d == 4 || (d < 0 && d != -4)) ? -1 : 1);
            m->cat_swap_ms = m->acc_ms = now - (snap ? 0u : 16u);
            m->acc_from = snap ? (m->acc_cur = MIOS_ACC) : m->acc_cur;
            m->last_group = (int16_t)group;
        }
        if (snap || !in_dr) {
            int jump = snap || reset_d || root;
            m->enter_dir = (snap || !reset_d) ? 0 : (int16_t)(base_depth < olddepth ? -1 : 1);
            an_latch(AN_RY, rail_goal, snap);
            an_latch(AN_FY, goal_y, jump);
            an_latch(AN_SC, first * 32, jump || rcur - m->prev_rcur > 1 || m->prev_rcur - rcur > 1);
            if (snap) m->odo_ms = now - 500u;
            else if (!jump && rcur != m->prev_rcur) { m->odo_dir = (rcur > m->prev_rcur) ? 1 : -1; m->odo_ms = now - 16u; }
            m->prev_rcur = (int16_t)rcur;
        }
    }

    int mp = an_step(AN_MP, 256, dur ? dur : 1, 0);
    if (mp >= 256) m->morph_mode = 0;
    int rw = an_step(AN_RW, root ? 126 : 44, dur, 0);
    int acc_p = glide(now - m->acc_ms, dur * 3 / 4);
    if (acc_p < 256) panel_anim_live = 1;
    m->acc_cur = lerp_rgb(m->acc_from, MIOS_ACC, acc_p);
    int dr_p = an_step(AN_DR, in_dr ? 256 : 0, dur * 4 / 5, 0);

    int f_dur = dur * 4 / 5, f_t = norm_t256(now - m->a[AN_FY].ms, f_dur);
    (void)an_step(AN_RY, rail_goal, f_dur, 1);
    int fy = an_step(AN_FY, goal_y, f_dur, 1);
    int sc = an_step(AN_SC, first * 32, f_dur, 0);

    int odo_p = glide(now - m->odo_ms, dur / 2);
    if (odo_p < 256 || (dur > 0 && (now - m->cat_swap_ms) < (unsigned)(dur * 3 / 4 + 115))) panel_anim_live = 1;
    if (m->tog_id >= 0) {
        if (dur <= 0 || (now - m->tog_ms) >= (unsigned)dur) m->tog_id = -1;
        else panel_anim_live = 1;
    }

    int gx = 10 + rw - ((dr_p * 10) >> 8), gy = 6, gw = 466 - rw, gh = 232;
    if (m->morph_mode && mp < 256) {
        gx = lerp8(m->morph_mode == 1 ? 158 : 486, gx, mp);
        if (m->morph_mode == 1) {
            gy = lerp8(24, gy, mp);
            gw = lerp8(312, gw, mp);
            gh = lerp8(212, gh, mp);
        }
    }
    int pw = gw;
    int dx_drill = (m->enter_dir * 20 * (256 - ease_out_cubic(f_t))) >> 8;
    m->f_pw = (int16_t)pw; m->f_dx = (int16_t)dx_drill; m->f_dur = (int16_t)dur;
    m->f_str = (int16_t)stretch_t(f_t); m->f_rail_goal = (int16_t)rail_goal; m->f_mp = (int16_t)mp;
    m->f_expand = (int16_t)((rw <= 44) ? 0 : ((rw >= 126) ? 256 : ((rw - 44) * 256 / 82)));
    m->f_launch = 0; m->f_root = (int8_t)root; m->f_in_dr = (int8_t)in_dr;
    m->f_group = (int8_t)group; m->f_pcat = (int8_t)pcat; m->f_bdep = (int8_t)base_depth;
    m->f_cp = (int8_t)cp; m->f_cnt = (int8_t)count; m->f_vis = (int8_t)vis_rows; m->f_rcur = (int8_t)rcur;

    if (m->mode != 4) {
        if (m->o[PO_RAIL]) set_radius(m->o[PO_RAIL], 12u);
        if (m->o[PO_GLASS]) set_radius(m->o[PO_GLASS], 12u);
        pm_col(PO_RAIL, MC_RAIL_BG, 0x0D141Fu);
        pm_col(PO_GLASS, MC_PANE_BG, 0x101722u);
        pm_col(PO_HDR_DIV, MC_DOT, 0x243449u); fx_hide(QUICK);
        m->mode = 4; m->row_div_cnt = -1;
    }

    draw_rail();
    pm_rect(PO_GLASS, gx, gy, gw, gh);
    pm_rect(PO_HDR_DIV, 10, 29, gw - 20, 1);
    pm_img255(PO_HDR_ICO, -(20 + group), 12, 7);
    pm_col(PO_GLASS, MC_PANE_BDR | MC_BDR_FLAG, (!root && !in_dr) ? m->acc_cur : 0x233246u);
    pm_img255(PO_HDR_TIT, title, 33 + dx_drill / 3, 1);

    pm_set_meta(0, root, moving, rcur, count, pw - (moving ? 68 : (root ? 70 : 54)), 7,
                (root || moving) ? 0 : ((m->odo_dir * 10 * (256 - odo_p)) >> 8),
                moving ? 0xFBBF24u : (root ? 0x6F7E94u : 0x58A6FFu));

    int shown_div = (count < 6 ? count : 6) - 1;
    if (shown_div < 0) shown_div = 0;
    int div_w = pw - 30;
    if (shown_div != m->row_div_cnt || div_w != m->row_div_w) {
        for (int i = 0; i < 5; i++) {
            if (i < shown_div) pm_rect(PO_RDIV0 + i, 14, 67 + i * 32, div_w, 1);
            else pm_hide(PO_RDIV0 + i);
        }
        m->row_div_cnt = (int16_t)shown_div; m->row_div_w = (int16_t)div_w;
    }

    fx_hide(QUICK);
    if (root) {
        pm_hide(PO_BAR);
    } else {
        int b_str = (!in_dr && m->a[AN_FY].from != goal_y) ? ((m->f_str * 5) >> 8) : 0;
        pm_pill(PM_PILL_PK(PO_BAR, PO_BAR_ACC, MC_BAR_BASE, 5), 8 + dx_drill / 3, fy - (b_str >> 1),
            pw - (count > 6 ? 22 : 16), 29 + b_str,
            in_dr ? 0x152233u : 0x1C2E43u, in_dr ? 0x33475Fu : m->acc_cur, in_dr ? 0x2A3A52u : m->acc_cur);
    }

    if (count > 6) {
        int th_h = 186 * 6 / count;
        if (th_h < 24) th_h = 24;
        int max_sc = (count - 6) * 32;
        pm_pos(PO_SB_TRK, pw - 8, 38);
        pm_rect(PO_SB_TH, pw - 8, 38 + (max_sc > 0 ? (sc * (186 - th_h) / max_sc) : 0), 3, th_h);
        pm_col(PO_SB_TH, MC_SB_TH, m->acc_cur);
    } else {
        pm_hide(PO_SB_TRK); pm_hide(PO_SB_TH);
    }

    draw_rows();
    draw_drawer();
}

static __attribute__((noinline)) void build_panel_chrome(void) {
    static const uint32_t pal[12] = {
        0u, 0x000000u, 0x243449u, 0x2979FFu, 0x161C26u, 0x181D26u,
        0x141E2Du, 0x1A2332u, 0x1E2A3Au, 0x282E3Au, 0x384152u, 0xFFFFFFu
    };
    static const struct { uint8_t par, cr, col, y, h, step; uint16_t x, w; } bx[20] = {
        { 255, 1|(0<<3),  0x01,  6, 232,  0, 500, 126 },
        { PO_RAIL, 1|(0<<3), 0x02,  8, 216, 0, 125,   1 },
        { PO_RAIL, 1|(3<<3), 0x03, 12, 6,   0, 500, 6 },
        { PO_RAIL, 1|(10<<3), 0x34, 34, 34,  0, 4, 116 },
        { PO_RAIL_HL, 1|(2<<3), 0x03, 7, 20, 0, 3, 3 },
        { 255, 1|(0<<3),  0x01,  6, 232,  0, 500, 340 },
        { PO_GLASS, 1|(0<<3), 0x02, 29, 1,  0, 10, 320 },
        { PO_GLASS, 1|(1<<3), 0x00,  7, 16, 0, 260, 64 },
        { PO_GLASS, 1|(10<<3), 0x34, 36, 29, 0, 500, 324 },
        { PO_BAR,   1|(2<<3), 0x03,  5, 19, 0, 3, 3 },
        { PO_GLASS, 1|(2<<3), 0x05, 38, 186, 0, 500, 2 },
        { PO_GLASS, 1|(2<<3), 0x03, 38, 60,  0, 500, 2 },
        { 255, 1|(14<<3),  0x36,  6, 232,  0, 500, 196 },
        { PO_DRAWER, 1|(0<<3), 0x02, 29, 1, 0, 10, 176 },
        { PO_DRAWER, 1|(9<<3), 0x37, 36, 28, 0, 8, 180 },
        { PO_DR_HL, 1|(2<<3), 0x03,  5, 18, 0, 3, 3 },
        { PO_GLASS, 5|(0<<3), 0x08, 67, 1, 32, 500, 300 },
        { PO_GLASS, 6|(6<<3), 0x01,  0, 24, 0, 500, 90 },
        { PO_GLASS, 6|(9<<3), 0xA9, 0, 18, 0, 500, 34 },
        { PO_TOG0,  6|(6<<3), 0x0B,  2, 12, 1, 2, 12 },
    };
    static const uint8_t img_par[PO_CNT - PO_BOX_CNT] = {
        PO_RAIL, PO_GLASS, PO_GLASS, PO_DRAWER, PO_DRAWER,
        PO_RAIL, PO_RAIL, PO_RAIL, PO_RAIL, PO_RAIL,
        PO_RAIL, PO_RAIL, PO_RAIL, PO_RAIL, PO_RAIL,
        PO_GLASS, PO_GLASS, PO_GLASS, PO_GLASS, PO_GLASS, PO_GLASS,
        PO_GLASS, PO_GLASS, PO_GLASS, PO_GLASS, PO_GLASS, PO_GLASS,
        PO_DRAWER, PO_DRAWER, PO_DRAWER, PO_DRAWER, PO_DRAWER, PO_DRAWER
    };
    if(!pm_store){
        pm_store=(PanelMenu*)(uintptr_t)PP_MALLOC(sizeof(PanelMenu));
        if(!pm_store)return;
        fx_zero(pm_store,sizeof(PanelMenu));
    }
    PanelMenu *m=pm_store;
    panel = make_box(g_ui.root, 500, 0, 480, 272, 0x06090Fu, 255u, 0, 0, 0u, 0u);
    if (!panel) return;

    int dst = 0;
    for (int i = 0; i < 20; i++) {
        uint8_t bg_i = bx[i].col & 15u, bc_i = bx[i].col >> 4, cnt = bx[i].cr & 7u, r = bx[i].cr >> 3;
        for (int k = 0; k < cnt; k++) {
            int p_idx = (bx[i].step == 1) ? (bx[i].par + k) : bx[i].par;
            lv_obj_t *par = (p_idx == 255) ? panel : m->o[p_idx];
            int yy = bx[i].y + ((bx[i].step > 1) ? k * bx[i].step : 0);
            if(dst==PO_BAR)fx_obj[QUICK]=mk_img_h(par);
            m->o[dst++] = make_box(par, bx[i].x, yy, bx[i].w, bx[i].h,
                                   pal[bg_i], bg_i ? 255u : 0u, r,
                                   bc_i ? 1 : 0, pal[bc_i], bc_i ? 255u : 0u);
        }
    }
    fx_obj[SWITCH]=mk_img_h(m->o[PO_GLASS]);
    if (m->o[PO_META_CLIP])
        m->meta_lbl = make_cjk_lbl(m->o[PO_META_CLIP], 0, 0, 64, 16, 0x8CE8FFu, 1, &m->meta_font_ok);
    for (int i = 0; i < PO_CNT - PO_BOX_CNT; i++) {
        m->o[PO_BOX_CNT + i] = mk_img_h(m->o[img_par[i]]);
        m->img_id[i] = -1;
    }
    slots[0] = make_img(panel, 0, 0, NULL);
    for (int i = 0; i < PANEL_SLOTS; i++) last_id[i] = -1;
    m->tog_id = -1; m->dr_last_depth = -1; m->last_group = -1;
    reset_chrome_caches();
}

static __attribute__((noinline)) void draw_panel(uint32_t now, int live, int cp, int l, int r, int lm, int rm, int moving) {
    int view = (page == 1 && live) ? 0 : page;
    if (!view && oldpage <= 0) return;
    if (!panel) build_panel_chrome();
    if (!panel) return;
    PM_STORE_CACHE();
    int changed = (view != oldpage || depth != olddepth || cursor != oldrow);
    if (depth != olddepth && view >= 4) (void)asuka_cache_set_budget(ASUKA_CACHE_BUDGET_MENU, 2u);
    if (!changed && !g_key_this_tick && (int32_t)(now - next_draw) < 0) return;
    static int last_slide = 500;
    if (view != oldpage) {
        int morph_pair = (oldpage == 5 && view == 4) || (oldpage == 4 && view == 5);
        enter_ms = now - 16u;
        if (old_used && !morph_pair) release_panel_cache();
        if (!view) {
            if (last_slide != 500) { hide_obj(panel); last_slide = 500; }
            panel_anim_live = 0; oldpage = 0;
            return;
        }
        n3_lv_set_bg_color(panel, (view == 1 || view == 4) ? 0x000000u : (view == 5 ? 0x05080Fu : 0x090e16u), 255u);
        if (view < 4) hide_glass_chrome();
        if (!morph_pair) last_slide = 500;
    }
    if (!view) { oldpage = 0; return; }

    int duration = motion_ms();
    int prog = glide(now - enter_ms, duration);
    int no_drop = (view == 5) || (view == 4 && (g_pm.morph_mode != 0 || g_settings_from_sb));
    int slide = no_drop ? 0 : (view >= 4 ? (14 * (256 - prog) / 256) : page_dir * 44 * (256 - prog) / 256);
    panel_anim_live = slide != 0 || (view == 1 && profile.opt[OPT_ANIM_FAST] != 2) || (view == 2 && online && profile.opt[OPT_RADAR_SWEEP]);
    if (slide != last_slide) { place(panel, 0, slide); last_slide = slide; }
    if (view < 4 && (g_pm.mode >= 0 || oldpage >= 4)) hide_glass_chrome();
    if (view == 1) {
        wait_page(1, now - enter_ms);
        if (!changed && old_used == 1 && last_id[0] == V_cp) { next_draw = now + panel_delay(now); return; }
    }
    used = 0;
    if (view >= 4) sprite(M + 42, ring_menu_open ? 500 : 6, 246);
    else sprite(V_cp + view - 1, 0, 0);

    if (view == 2) {
        if (!g_toast_active) sprite(V_state0 + (!online ? 0 : (l == 2 || r == 2) ? 3 : (l || r) ? 2 : 1), 173, 12);
        if (online && profile.opt[OPT_RADAR_SWEEP]) sprite(V_sweep, 178, 92 + (int)((now % 1500u) * 135u / 1500u));
        for (int i = 0; i < 2; i++) {
            int x = i ? 367 : 22, level = i ? r : l, m = i ? rm : lm;
            number(level ? m : -99999, x, 105);
            sprite(V_unit0, x + (m < 10 && level ? 23 : 41), 113);
            number(level ? (int)(i ? AOS_IPC->right_speed_kmh : AOS_IPC->left_speed_kmh) : -99999, x, 181);
            sprite(V_unit1, x + 55, 189);
            if (level) {
                int max_m = profile.opt[OPT_RADAR_RANGE] ? 40 : 25;
                int cm = m < 0 ? 0 : (m > max_m ? max_m : m);
                int y = 92 + cm * 105 / max_m;
                sprite(level == 2 ? V_target : V_caution, i ? 268 + y / 18 : 188 - y / 18, y);
            }
        }
        sprite(V_val20 + profile.opt[OPT_RADAR_RANGE], 310, 243);
    }
    if (view >= 4) draw_list(view, cp, moving, now, changed);
    for (int i = used; i < old_used; i++) {
        if (slots[i]) {
            if (view < 4) drop_slot_cache(i);
            lv_image_set_src(slots[i], NULL);
            hide_obj(slots[i]);
            sx[i] = 500;
            last_id[i] = -1;
        }
    }
    uint32_t period = panel_anim_live ? panel_delay(now) : 16u;
    if (!panel_anim_live && !changed) {
        if (view >= 4) period = 250u;
        else if (view == 2) period = 150u;
        else if (view == 1) period = 80u;
    } else if (view == 2 && slide == 0) {
        period = 33u;
    }
    next_draw = now + period;
    old_used = used;
    oldrow = cursor;
    olddepth = depth;
    oldpage = view;
}

static __attribute__((noinline)) void read_keys(int moving) {
#ifdef ASUKA_QEMU
    volatile uint8_t *io = (volatile uint8_t *)0x4067ffc0u;
    uint8_t *data = (uint8_t *)&profile;
    if (io[0] == 0xa5u) {
        int valid = 1;
        for (unsigned i = 0; i < sizeof(profile); i++) {
            uint8_t lim = (i < OS2_PAGES * OS2_KEYS) ? OS2_ACTIONS : opt_limits[i - OS2_PAGES * OS2_KEYS];
            if (io[8 + i] >= lim) valid = 0;
        }
        if (valid) {
            for (unsigned i = 0; i < sizeof(profile); i++) data[i] = io[8 + i];
            if (profile.opt[OPT_WALLPAPER] < WALLPAPER_MIOS) profile.opt[OPT_WALLPAPER] = WALLPAPER_MIOS;
        }
        open_dest(profile.opt[OPT_START_PAGE]);
        io[0] = 0u;
    }
#endif
    int32_t st = n3_get_exchanged_data(N3_PROP_KEY_STATUS);
    int32_t code = n3_get_exchanged_data(N3_PROP_KEY_CODE);
    if ((code > 0 && code < 32) || (st > 0 && st < 16)) {
        if (code == 6) {
            if (st == 3) n3_set_exchanged_data(N3_PROP_IMU_PARKING, 1);
            else if (st == 1) n3_set_exchanged_data(N3_PROP_IMU_PARKING, 0);
            else if (st == 2) n3_set_exchanged_data(N3_PROP_IMU_STATUS, 4);
        }
        int k = -1;
        if (code == 1 || code == 2 || code == 5) {
            if (st == 1) k = (code == 5) ? 2 : (code - 1);
            else if (st == 4) k = (code == 5) ? OS2_KEY_BACK : (code + 2);
            else if (st == 2) k = (code == 5) ? OS2_KEY_MENU : (code + 4);
        } else if (code == 9) {
            if (n3_get_exchanged_data(N3_PROP_APP_SET_CUSTOM_KEY) == 0) {
                if (st == 1) k = 7;
                else if (st == 4) k = 8;
            }
        }
        n3_set_exchanged_data(N3_PROP_KEY_CODE, 0);
        n3_set_exchanged_data(N3_PROP_KEY_STATUS, 0);
        if (k >= 0) { input(k, moving); wake_refresh = 1; g_key_this_tick = 1u; }
    }
#ifdef ASUKA_QEMU
    if (io[1] && io[1] <= 11u) {
        input((int)io[1] - 1, moving);
        wake_refresh = 1;
        g_key_this_tick = 1u;
        io[1] = 0u;
    }
    io[2] = (uint8_t)page;
    io[3] = (uint8_t)depth;
    io[4] = (uint8_t)cursor;
    io[5] = (uint8_t)cat;
    for (unsigned i = 0; i < sizeof(profile); i++) io[8 + i] = data[i];
    io[6] = 0x53u;
#endif
}
#undef last_id
#undef sx
#undef sy
