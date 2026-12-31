/*
 * Custom Theme Modular LVGL v9.1 Rendering Engine (Milestone 2)
 *
 * - Completely isolated clipped container `theme_root` (zero interference with Classic/Ring/OTA/CarPlay).
 * - Lazy LVGL allocation: creates zero widgets until a valid custom theme is actually loaded.
 * - Full per-widget diff caching: zero redundant LVGL invalidations or PNG decodes.
 * - Strict CMA cleanup: releases all image sources & drops cache on hide / page switch / CarPlay / OTA.
 */
#ifndef N3_THEME_ENGINE_H
#define N3_THEME_ENGINE_H

#include "theme_loader.h"
#include "cadence.h"

/* ---------- Compact Path Formatters (Zero .rodata Bloat) ---------- */
#ifdef N3_THEME_HOST_TEST
static __attribute__((noinline)) void theme_digits(char *p, unsigned id) {
    for (int i=2; i>=0; --i) {
        p[i]=(char)('0'+id%10u);
        id/=10u;
    }
}
#endif
static const char *theme_asset_path(uint16_t id) {
    static char buf[16] = N3_THEME_PFX "a/000.png";
    _Static_assert(sizeof(N3_THEME_PFX "a/") - 1u == 4u, "theme asset prefix");
    theme_digits(buf+4,id);
    return buf;
}

static const char *theme_bg_path(uint16_t idx) {
    static char buf[16] = N3_THEME_PFX "bg/000.jpg";
    _Static_assert(sizeof(N3_THEME_PFX "bg/") - 1u == 5u, "theme bg prefix");
    theme_digits(buf+5,idx);
    return buf;
}

/* ---------- Pure Rule Evaluator (Shared with Host Unit Tests) ---------- */
typedef struct {
    uint8_t  vis;
    uint8_t  opa;
    uint8_t  asset_ovr;
    int16_t  x, y;
    uint16_t asset;
    uint32_t color;
} ThemeResolvedState;

#include "mios_fx.h"

static int theme_eval_cond(int32_t val, uint8_t op, int16_t thr) {
    switch (op) {
        case TOP_ALWAYS: return 1;
        case TOP_EQ:     return val == (int32_t)thr;
        case TOP_NE:     return val != (int32_t)thr;
        case TOP_LT:     return val <  (int32_t)thr;
        case TOP_LE:     return val <= (int32_t)thr;
        case TOP_GT:     return val >  (int32_t)thr;
        case TOP_GE:     return val >= (int32_t)thr;
        case TOP_BIT:    return (val & (int32_t)(uint16_t)thr) != 0;
        default:         return 0;
    }
}

static uint32_t theme_widget_base_color(const ThemeHeader *h, const ThemeWidgetDesc *w) {
    if (w->color_idx < 7u) return h->palette[w->color_idx];
    return w->color_rgb & 0x00FFFFFFu;
}

/* Build ordered per-widget chains once, including for RAM preview themes.
 * At 48 widgets x 96 rules this visits 96 rules per pass instead of 4608. */
_Static_assert(TPROP_COUNT <= 31, "reserve bit 31 for time");
typedef struct {
    uint32_t inputs[N3_THEME_MAX_WIDGETS];
    int32_t  prior_props[TPROP_COUNT];
    uint8_t  rule_head[N3_THEME_MAX_WIDGETS];
    uint8_t  rule_next[N3_THEME_MAX_RULES];
} ThemeRuleCache;
#if defined(N3_THEME_HOST_TEST) || defined(ASUKA_OS3_HOST_TEST)
static ThemeRuleCache g_trc_static;
static ThemeRuleCache *const g_trc = &g_trc_static;
#else
static ThemeRuleCache *g_trc;
#endif
#define inputs      (g_trc->inputs)
#define prior_props (g_trc->prior_props)
#define rule_head   (g_trc->rule_head)
#define rule_next   (g_trc->rule_next)
static uint32_t used_inputs;
static uint32_t changed_inputs(const int32_t *props) {
    uint32_t mask=1u<<31;
    for(unsigned j=0;j<TPROP_COUNT;j++) if(prior_props[j]!=props[j]){
        prior_props[j]=props[j];
        mask|=1u<<j;
    }
    return mask;
}
static void index_rules(const ThemeHeader *h,const ThemeRuleDesc *rules){
    for(unsigned i=0;i<h->widget_count;i++) {
        rule_head[i]=255;
        inputs[i]=1u<<theme_widgets()[i].prop_id;
    }
    for(unsigned i=h->rule_count;i>0;){
        unsigned w=rules[--i].widget_idx;
        inputs[w]|=1u<<rules[i].prop_id;
        if(rules[i].action>=TACT_BLINK && rules[i].action<=TACT_ANIM_CYCLE) inputs[w]|=1u<<31;
        rule_next[i]=rule_head[w];
        rule_head[w]=(uint8_t)i;
    }
    used_inputs=0;
    for(unsigned i=0;i<h->widget_count;i++) used_inputs|=inputs[i];
}
static __attribute__((noinline)) void theme_resolve_widget(const ThemeHeader *h, const ThemeWidgetDesc *w,
                                 uint8_t widx, const ThemeRuleDesc *rules,
                                 const int32_t props[TPROP_COUNT], uint32_t now_ms,
                                 ThemeResolvedState *out) {
    out->vis       = (w->flags & TWFLAG_VISIBLE_INIT) ? 1u : 0u;
    out->opa       = w->opa;
    out->asset_ovr = 0u;
    out->x         = w->x;
    out->y         = w->y;
    out->asset     = w->asset_base;
    out->color     = theme_widget_base_color(h, w);

    for (uint32_t r=rule_head[widx]; r<h->rule_count; r=rule_next[r]) {
        const ThemeRuleDesc *rd = &rules[r];
        int32_t pv = (rd->prop_id < TPROP_COUNT) ? props[rd->prop_id] : 0;
        if (!theme_eval_cond(pv, rd->op, rd->threshold)) continue;

        switch (rd->action) {
            case TACT_SHOW:
                out->vis = rd->param ? 1u : 0u;
                break;
            case TACT_SET_ASSET:
                out->asset = (uint16_t)rd->param;
                out->asset_ovr = 1u;
                break;
            case TACT_SET_OPA:
                out->opa = (uint8_t)(rd->param < 0 ? 0 : (rd->param > 255 ? 255 : rd->param));
                break;
            case TACT_SET_X:
                out->x = rd->param;
                break;
            case TACT_SET_Y:
                out->y = rd->param;
                break;
            case TACT_SET_COLOR:
                if ((uint16_t)rd->param < 7u) out->color = h->palette[rd->param];
                break;
            case TACT_BLINK:
            case TACT_PULSE_OPA:
            case TACT_ANIM_CYCLE: {
                uint32_t min_p = (rd->action == TACT_ANIM_CYCLE) ? 60u : 100u;
                uint32_t def_p = (rd->action == TACT_BLINK) ? 700u : 1000u;
                uint32_t period = ((uint32_t)rd->param >= min_p && rd->param > 0) ? (uint32_t)rd->param : def_p;
                uint32_t rem = now_ms % period;
                if (rd->action == TACT_BLINK) {
                    out->vis = (rem < (period >> 1)) ? 1u : 0u;
                } else if (rd->action == TACT_PULSE_OPA) {
                    uint32_t phase = (rem * 256u) / period;
#ifndef N3_THEME_HOST_TEST
                    uint32_t wv = wave_smooth_255(phase);
#else
                    uint32_t wv = (phase < 128u) ? (phase * 2u) : ((255u - phase) * 2u);
#endif
                    out->opa = (uint8_t)((100u + ((wv * 155u) >> 8)) & ~1u);
                } else {
                    uint32_t cnt = (w->asset_count > 1u) ? (uint32_t)w->asset_count : 1u;
                    uint32_t idx = (rem * cnt) / period;
                    if (idx >= cnt) idx = cnt - 1u;
                    out->asset = (uint16_t)(w->asset_base + idx);
                    out->asset_ovr = 1u;
                }
                break;
            }
            default:
                break;
        }
    }
}

#ifndef N3_THEME_HOST_TEST

/* ---------- Runtime LVGL Object Pool & Diff Caches ---------- */
typedef struct {
    lv_obj_t *obj;
    int16_t   last_x, last_y, last_w, last_h;
    int16_t   last_asset;
    int16_t   last_opa;
    uint32_t  last_col;
    uint8_t   kind;        /* 0=none, 1=img, 2=box */
    uint8_t   digit_off;   /* Start index in d_slots[] for TWIDGET_DIGITS */
    uint8_t   digit_cap;   /* Allocated slots in d_slots[] */
} ThemeSlot;

typedef struct {
    lv_obj_t *img;
    int16_t   last_id, last_x, last_y, last_opa;
} ThemeDigitSlot;

typedef struct {
    lv_obj_t       *root;
    lv_obj_t       *bg_base;
    lv_obj_t       *bg_anim;
#if defined(N3_THEME_HOST_TEST) || defined(ASUKA_OS3_HOST_TEST)
    ThemeSlot       w[N3_THEME_MAX_WIDGETS];
    ThemeDigitSlot  d[N3_THEME_MAX_DIGITS_POOL];
#else
    ThemeSlot      *w;
    ThemeDigitSlot *d;
#endif
    uint32_t        applied_gen;
    FrameClock clock;
    uint16_t        bg_idx;
    uint8_t         live;
    uint8_t         built;
} ThemeEngine;

static ThemeEngine g_te;
#ifdef ASUKA_RT_HEAP
#include "mios_tiles.h"
#else
#define mios_source theme_asset_path
#endif
#include "mios_motion.h"
#include "mios_dock.h"
/* Stock SDK has no exported move_foreground. Allocate sibling pairs in
 * paint order once. A digit consumes one rank just like an icon or bar.
 * Both objects at rank n always precede every object at rank n+1. */
typedef struct {lv_obj_t *img,*box;} ThemeLayerPair;
#if defined(N3_THEME_HOST_TEST) || defined(ASUKA_OS3_HOST_TEST)
static ThemeLayerPair layers[N3_THEME_MAX_WIDGETS+N3_THEME_MAX_DIGITS_POOL];
#else
static ThemeLayerPair *layers;
#endif
static lv_obj_t *theme_layer(unsigned rank,int box) {
    if (!layers[rank].img) layers[rank].img=make_img(g_te.root,500,0,NULL);
    if (!layers[rank].img) return NULL;
    if (!layers[rank].box) layers[rank].box=make_box(g_te.root,500,0,1,1,0,0,0,0,0,0);
    if (!layers[rank].box) return NULL;
    return box ? layers[rank].box : layers[rank].img;
}

static inline int theme_is_active(void) {
    return g_theme.valid && g_theme.enabled;
}

static void theme_init(lv_obj_t *parent) {
    if (g_te.root || !parent) return;
    g_te.root = make_box(parent, 500, 0, 480, 272, 0x000000u, 255u, 0, 0, 0, 0);
    if (!g_te.root) return;
    lv_obj_set_local_style_prop(g_te.root, AOS_STYLE_CLIP_CORNER, 1u, LV_PART_MAIN);
}

static void theme_reset_slot_cache(ThemeSlot *s) {
    s->last_x = 0x7FFF;
    s->last_y = 0x7FFF;
    s->last_w = -1;
    s->last_h = -1;
    s->last_asset = -1;
    s->last_opa = -1;
    s->last_col = 0xFFFFFFFFu;
}

#ifdef ASUKA_RT_HEAP
#include "mios_glow.h"
#endif
static __attribute__((noinline)) void theme_drop_sources(void) {
#if !defined(N3_THEME_HOST_TEST) && !defined(ASUKA_OS3_HOST_TEST)
    asuka_home_ge_release_obj(g_te.bg_base);
#endif
    ve_detach(g_te.bg_anim);
    ve_detach(g_te.bg_base);
#ifdef V66_THEME_GE
    roi_clear();
#endif
    if (g_te.bg_base) clear_img(g_te.bg_base);
    if (g_te.bg_anim) clear_img(g_te.bg_anim);
#ifdef ASUKA_RT_HEAP
    glow_release(g_te.bg_anim);
#endif
#if !defined(N3_THEME_HOST_TEST) && !defined(ASUKA_OS3_HOST_TEST)
    mios_mot_hide();
    if (g_mios_fx_p) {
        if (g_mios_fx.wth_ico) hide_obj(g_mios_fx.wth_ico);
        if (g_mios_fx.wth_lbl) hide_obj(g_mios_fx.wth_lbl);
        g_mios_fx.wth.last_vis = -1;
        g_mios_fx.tilted_hide = 0u;
    }
    if (!g_te.w || !g_te.d) return;
#endif
    for (uint32_t i = 0; i < N3_THEME_MAX_WIDGETS; i++) {
        ThemeSlot *s = &g_te.w[i];
        if (s->obj) {
            if (s->kind == 1u) lv_image_set_src(s->obj, NULL);
            hide_obj(s->obj);
            theme_reset_slot_cache(s);
        }
    }
    for (uint32_t i = 0; i < N3_THEME_MAX_DIGITS_POOL; i++) {
        ThemeDigitSlot *ds = &g_te.d[i];
        if (ds->img) {
            lv_image_set_src(ds->img, NULL);
            hide_obj(ds->img);
            ds->last_id = ds->last_opa = -1;
            ds->last_x = ds->last_y = 0x7FFF;
        }
    }
    /* Detached immutable MiOS PNGs may stay in the bounded LRU on page changes.
     * Always flush on ROMFS close, before reusing the same filenames. */
#ifdef ASUKA_RT_HEAP
    if(!g_theme.is_builtin)
#endif
    lv_image_cache_drop(NULL);
#ifdef ASUKA_RT_HEAP
    /* All images and the shade have been detached above. */
    if (dot_bank) {
        /* Keep one immutable bank if LVGL did not detach a source. */
        for (unsigned i=0; i<5; ++i) {
            lv_obj_t *o=i==4 ? g_mios_mot_p->o[3] : g_te.w[1+i].obj;
            if (o && lv_image_get_src(o)==&dot_bank[i]) return;
        }
        PP_FREE((uintptr_t)dot_bank);
        dot_bank=NULL;
    }
#endif
}

static void theme_hide(void) {
    if (!g_te.live) return;
#ifdef ASUKA_OS3_DE_DUAL_LAYER_H
    asuka_de_dual_teardown();
#endif
    g_te.live = 0u;
    if (g_te.root) hide_obj(g_te.root);
    theme_drop_sources();
}

static __attribute__((noinline)) int theme_prepare_layout(void) {
#if !defined(N3_THEME_HOST_TEST) && !defined(ASUKA_OS3_HOST_TEST)
    if (!g_te.w) {
        uint32_t sz_w = N3_THEME_MAX_WIDGETS * sizeof(ThemeSlot);
        uint32_t sz_d = N3_THEME_MAX_DIGITS_POOL * sizeof(ThemeDigitSlot);
        uint32_t sz_l = (N3_THEME_MAX_WIDGETS + N3_THEME_MAX_DIGITS_POOL) * sizeof(ThemeLayerPair);
        uint32_t sz_c = sizeof(ThemeRuleCache);
        uint32_t tot = sz_w + sz_d + sz_l + sz_c;
        uint8_t *blk = (uint8_t *)(uintptr_t)PP_MALLOC(tot);
        if (!blk) return 0;
        fx_zero(blk, tot);
        g_te.w = (ThemeSlot *)blk;
        g_te.d = (ThemeDigitSlot *)(blk + sz_w);
        layers = (ThemeLayerPair *)(blk + sz_w + sz_d);
        g_trc  = (ThemeRuleCache *)(blk + sz_w + sz_d + sz_l);
    }
#endif
    if (!g_te.root || !theme_is_active()) return 0;
    /* Drop any retained tile/asset cache entries before switching theme generation. */
    theme_drop_sources();
    if (!g_te.bg_base) g_te.bg_base = mk_img_h(g_te.root);
    if (!g_te.bg_anim) g_te.bg_anim = mk_img_h(g_te.root);
    if (!g_te.bg_base || !g_te.bg_anim) return 0;
#if !defined(N3_THEME_HOST_TEST) && !defined(ASUKA_OS3_HOST_TEST)
    mios_mot_ensure_arcs(g_te.root);
#endif

    const ThemeHeader *h = theme_hdr();
    const ThemeWidgetDesc *ws = theme_widgets();

    n3_lv_set_bg_color(g_te.root, h->bg_color, 255u);
    index_rules(h,theme_rules());
    uint8_t d_cursor = 0u;

    unsigned rank=0;
    for (unsigned i=0;i<h->widget_count;i++) {
        ThemeSlot *s=&g_te.w[i];
        theme_reset_slot_cache(s);
        s->obj=NULL;
        s->digit_cap=0;
        if (ws[i].type==TWIDGET_DIGITS) {
            unsigned n=ws[i].asset_count+!!(ws[i].flags&TWFLAG_SHOW_SIGN)+!!(ws[i].flags&TWFLAG_SUFFIX_ASSET);
            /* Two extra digit slots for the fixed built-in odometer only. */
            if(g_theme.is_builtin && i==39u)n+=2;
            if (d_cursor+n>N3_THEME_MAX_DIGITS_POOL) return 0;
            s->digit_off=d_cursor;
            s->digit_cap=n;
            while(n--) {
                ThemeDigitSlot *digit=&g_te.d[d_cursor++];
                digit->img=theme_layer(rank++,0);
                if(!digit->img) return 0;
                digit->last_id=digit->last_opa=-1;
                digit->last_x=digit->last_y=0x7FFF;
            }
        } else {
            int box=ws[i].type==TWIDGET_BOX || ws[i].type==TWIDGET_BAR;
            s->kind=1+box;
            s->obj=theme_layer(rank++,box);
            if(!s->obj) return 0;
            if (box) lv_obj_set_local_style_prop(s->obj, AOS_STYLE_RADIUS,
                ws[i].type==TWIDGET_BOX ? (uint32_t)(ws[i].h >> 8) : 0u, LV_PART_MAIN);
        }
    }
    for(unsigned i=h->widget_count;i<N3_THEME_MAX_WIDGETS;i++) g_te.w[i].obj=NULL;
    for(unsigned i=d_cursor;i<N3_THEME_MAX_DIGITS_POOL;i++) g_te.d[i].img=NULL;
    g_te.applied_gen = g_theme.generation;
    g_te.bg_idx = 0u;
    g_te.clock = (FrameClock){0};
    g_te.built = 1u;
    return 1;
}

static __attribute__((noinline)) int theme_place(lv_obj_t *o, int16_t *lx, int16_t *ly, int16_t x, int16_t y) {
    if (*lx == x && *ly == y) return 0;
    place(o, x, y);
    *lx = x; *ly = y;
    return 1;
}

static int theme_set_digit_tile(ThemeDigitSlot *ds, int16_t asset_id, int16_t x, int16_t y, uint8_t opa) {
    if (!ds->img) return 0;
    if (asset_id < 0 || opa == 0u)
        return theme_place(ds->img, &ds->last_x, &ds->last_y, 500, 0);
    int ch = 0;
    if (ds->last_id != asset_id) {
        /* V41: Retain hot digit PNGs in stock 1 MiB LVGL LRU cache; full drop runs at ROMFS close. */
        lv_image_set_src(ds->img, theme_asset_path((uint16_t)asset_id));
        ds->last_id = asset_id;
        ch = 1;
    }
    ch |= theme_place(ds->img, &ds->last_x, &ds->last_y, x, y);
    if (ds->last_opa != (int16_t)opa) {
        aos_thunk_img_opa(ds->img, opa);
        ds->last_opa = (int16_t)opa;
        ch = 1;
    }
    return ch;
}

static __attribute__((noinline)) int theme_render_digits(ThemeSlot *s, const ThemeWidgetDesc *w,
                               const ThemeResolvedState *st, int32_t val) {
    if (s->digit_cap == 0u) return 0;
    ThemeDigitSlot *ds = &g_te.d[s->digit_off];
    int ch = 0;
    if (!st->vis || st->opa == 0u) {
        for (uint8_t k = 0; k < s->digit_cap; k++) ch |= theme_set_digit_tile(&ds[k], -1, 500, 0, 0u);
        return ch;
    }
    int16_t toks[7];
    uint8_t cnt = 0u;
    int max_d = (s->digit_cap == 7) ? 6 : ((w->asset_count > 4u) ? 4 : (int)w->asset_count);
    uint16_t base = st->asset;

    if (val < 0 && !(w->flags & TWFLAG_SHOW_SIGN)) {
        if (cnt < s->digit_cap) toks[cnt++] = (int16_t)(base + 10u);
        if (cnt < s->digit_cap) toks[cnt++] = (int16_t)(base + 10u);
    } else {
        int neg = (val < 0);
        uint32_t mag = neg ? (uint32_t)(-val) : (uint32_t)val;
        if (neg && (w->flags & TWFLAG_SHOW_SIGN) && cnt < s->digit_cap) toks[cnt++] = (int16_t)(base + 10u);
        uint8_t tmp[6];
        int nd = 0;
        do { tmp[nd++] = (uint8_t)(mag % 10u); mag /= 10u; } while (mag && nd < max_d);
        if ((w->flags & TWFLAG_ZERO_PAD_2) && nd < 2 && max_d >= 2) tmp[nd++] = 0u;
        for (int j = nd - 1; j >= 0 && cnt < s->digit_cap; j--) toks[cnt++] = (int16_t)(base + tmp[j]);
    }
    if ((w->flags & TWFLAG_SUFFIX_ASSET) && cnt < s->digit_cap) toks[cnt++] = (int16_t)(base + 11u);

    int adv = (w->w > 0u) ? (int)w->w : 12;
    int total_w = (int)cnt * adv, start_x = (int)st->x;
    if (w->flags & TWFLAG_ALIGN_CENTER) start_x -= total_w >> 1;
    else if (w->flags & TWFLAG_ALIGN_RIGHT) start_x -= total_w;

    for (uint8_t k = 0; k < s->digit_cap; k++) {
        if (k < cnt) ch |= theme_set_digit_tile(&ds[k], toks[k], (int16_t)(start_x + (int)k * adv), st->y, st->opa);
        else ch |= theme_set_digit_tile(&ds[k], -1, 500, 0, 0u);
    }
    return ch;
}

/* Main per-frame renderer for active custom theme. Returns 1 if wallpaper or any widget updated. */
static int g_theme_spd_x16;
static __attribute__((noinline)) void theme_bind_base(const ThemeHeader *h) {
    if (!g_theme.bg_yuv420_ok) {
        lv_image_set_src(g_te.bg_base, NULL);
        hide_obj(g_te.bg_base);
        return;
    }
    const char *p = (h->bg_mode == TBG_ANIM_ROI) ? (N3_THEME_PFX "bg/base.jpg") : theme_bg_path(0);
#if !defined(N3_THEME_HOST_TEST) && !defined(ASUKA_OS3_HOST_TEST)
    if (asuka_home_ge_prepare_wallpaper(g_te.bg_base, p)) return;
#endif
    if (h->bg_mode == TBG_STATIC_FULL && ve_bind(g_te.bg_base, p, 480, 272, 0) >= 0) return;
    lv_image_set_src(g_te.bg_base, p);
}
static __attribute__((noinline)) int32_t theme_scaled_num(const ThemeWidgetDesc *w, int32_t val, int32_t *out_span) {
    int s16 = (w->prop_id == TPROP_SPEED_KMH && g_theme_spd_x16 >= 0);
    int32_t mn = s16 ? ((int32_t)w->min_val << 4) : (int32_t)w->min_val;
    int32_t mx = s16 ? ((int32_t)w->max_val << 4) : (int32_t)w->max_val;
    int32_t cl = s16 ? (int32_t)g_theme_spd_x16 : val;
    *out_span = mx - mn;
    if (cl < mn) cl = mn;
    if (cl > mx) cl = mx;
    return cl - mn;
}
static __attribute__((noinline)) int theme_render(uint32_t now_ms, const int32_t props[TPROP_COUNT], int force) {
    if (!theme_is_active()) { theme_hide(); return 0; }
    int builtin = g_theme.is_builtin;
    if (!g_te.built || g_te.applied_gen != g_theme.generation) {
        if (!theme_prepare_layout()) { theme_hide(); return 0; }
        force = 1;
    }

    const ThemeHeader *h = theme_hdr();
    const ThemeWidgetDesc *ws = theme_widgets();
    const ThemeRuleDesc *rs = theme_rules();
#ifdef V66_THEME_GE
    if(roi_count && (!v66_window || v66_stopped))roi_clear();
#endif
    int any_dirty = 0;
    static uint8_t legacy, last_tilted;
    static int16_t last_spd_x16 = -2;
    static uint16_t logical, retired;
    uint32_t dirty=changed_inputs(props);
    if (!g_te.live || force || (builtin && (g_mios_fx.any_active || g_mios_fx.tilted_hide != last_tilted))) {
        last_spd_x16 = g_theme_spd_x16;
        last_tilted = builtin ? g_mios_fx.tilted_hide : 0u;
        dirty = ~0u;
    } else if (g_theme_spd_x16 != last_spd_x16) { last_spd_x16 = g_theme_spd_x16; dirty |= (1u << TPROP_SPEED_KMH); }

    uint16_t bw = (h->bg_mode == TBG_ANIM_FULL) ? 480u : h->bg_roi_w;
    uint16_t bh = (h->bg_mode == TBG_ANIM_FULL) ? 272u : h->bg_roi_h;
    int has_base = g_theme.bg_yuv420_ok && (h->bg_mode == TBG_STATIC_FULL || h->bg_mode == TBG_ANIM_ROI);

#ifdef ASUKA_RT_HEAP
    int glow=builtin && h->bg_mode==TBG_ANIM_ROI && bw==160 && bh==48 &&
             h->bg_roi_x==160 && h->bg_roi_y==192 && h->bg_frame_count==24;
#endif
    if (!g_te.live || force) {
        retired = 0; logical = g_te.bg_idx; legacy = 0;
        place(g_te.root, 0, 0);
        n3_lv_set_bg_color(g_te.root, h->bg_color, 255u);
        if (has_base) {
            n3_lv_set_size(g_te.bg_base, 480, 272);
            theme_bind_base(h);
            place(g_te.bg_base, 0, 0);
        } else hide_obj(g_te.bg_base);
        if (h->bg_mode >= TBG_ANIM_FULL) {
            n3_lv_set_size(g_te.bg_anim, bw, bh);
#ifdef ASUKA_RT_HEAP
            if(glow){
                if(glow_bind(g_te.bg_anim,g_te.bg_idx))place(g_te.bg_anim,160,192);
                else hide_obj(g_te.bg_anim); /* static skirt remains visible */
            }else
#endif
            {
            const char *bp = theme_bg_path(g_te.bg_idx);
            if(ve_bind(g_te.bg_anim,bp,bw,bh,reuse_tiles)<0){ legacy=1; lv_image_set_src(g_te.bg_anim,bp); }
            place(g_te.bg_anim, h->bg_mode == TBG_ANIM_ROI ? h->bg_roi_x : 0,
                               h->bg_mode == TBG_ANIM_ROI ? h->bg_roi_y : 0);
            }
            g_te.clock = (FrameClock){.last=now_ms};
        } else hide_obj(g_te.bg_anim);
#ifdef ASUKA_RT_HEAP
        if (!g_te.live && builtin) dots_load();
#endif
        g_te.live = 1u;
        any_dirty = 1;
    } else if (has_base && g_te.bg_base && !lv_image_get_src(g_te.bg_base)) {
        theme_bind_base(h);
        any_dirty = 1;
    }

    if (h->bg_mode >= TBG_ANIM_FULL && h->bg_frame_count > 1u) {
        int paused = (h->flags & THFLAG_SHIFT_PAUSE) && (props[TPROP_SHIFT_HOLD] != 0);
        unsigned next=advance_wall(&g_te.clock,now_ms,h->bg_fps,theme_rate(h->bg_fps),paused,h->bg_frame_count,logical);
        logical=next;
#ifdef ASUKA_RT_HEAP
        if(glow){
            if(next!=g_te.bg_idx && glow_raw && glow_bind(g_te.bg_anim,next)){
                g_te.bg_idx=next;
                place(g_te.bg_anim,160,192);
                any_dirty=1;
            }
        }else
#endif
        if(next!=g_te.bg_idx && !legacy){
            int result;
#ifdef V66_THEME_GE
            if(h->bg_mode==TBG_ANIM_ROI && !reuse_tiles)
                result=roi_bind(g_te.bg_anim,theme_bg_path(next),bw,bh,g_theme.generation,next);
            else
#endif
            result=ve_bind(g_te.bg_anim,theme_bg_path(next),bw,bh,reuse_tiles);
            if(result>0){g_te.bg_idx=next;any_dirty=1;}
            else if(result<0)legacy=1;
        }
        if(next!=g_te.bg_idx && legacy) {
            if(retired && retired!=next+1)lv_image_cache_drop(theme_bg_path(retired-1));
            retired=0;
            const char *path=theme_bg_path((uint16_t)next);
            lv_image_set_src(g_te.bg_anim,path);
            const char *bound=lv_image_get_src(g_te.bg_anim);
            if(bound && bound[5]==path[5] && bound[6]==path[6] && bound[7]==path[7]){
                if(!reuse_tiles)retired=g_te.bg_idx+1;
                g_te.bg_idx=(uint16_t)next;
                any_dirty=1;
            }else lv_image_set_src(g_te.bg_anim,theme_bg_path(g_te.bg_idx));
        }
    }

    for (uint32_t i = 0; i < h->widget_count; i++) {
        const ThemeWidgetDesc *w = &ws[i];
        ThemeSlot *s = &g_te.w[i];
        if(!(inputs[i]&dirty)) continue;
        ThemeResolvedState st;
        theme_resolve_widget(h, w, (uint8_t)i, rs, props, now_ms, &st);
        if (builtin) mios_fx_apply(i, &st, now_ms, (uint8_t)profile.opt[OPT_ANIM_FAST]);
        if((effects&1)&&w->prop_id==TPROP_TCS)st.vis=0;
        int32_t val = (w->prop_id < TPROP_COUNT) ? props[w->prop_id] : 0;

        if (w->type == TWIDGET_DIGITS) { any_dirty |= theme_render_digits(s, w, &st, val); continue; }
        if (!s->obj) continue;
        if (!st.vis || st.opa == 0u) goto hide_w;

        if (w->type == TWIDGET_ICON || w->type == TWIDGET_FRAME_GAUGE) {
            uint16_t aid = st.asset;
            if (w->type == TWIDGET_FRAME_GAUGE && !st.asset_ovr && w->asset_count > 1u) {
                int32_t span, num = theme_scaled_num(w, val, &span);
                if (span > 0) aid = (uint16_t)(w->asset_base + ((uint32_t)num * (uint32_t)(w->asset_count - 1u)) / (uint32_t)span);
            }
            if (s->last_asset != (int16_t)aid) {
                int16_t prev = s->last_asset;
                lv_image_set_src(s->obj, mios_source(aid));
                if (w->type == TWIDGET_FRAME_GAUGE && w->asset_count > 16u && prev >= 0)
                    lv_image_cache_drop(theme_asset_path((uint16_t)prev));
                s->last_asset = (int16_t)aid; any_dirty = 1;
            }
            any_dirty |= theme_place(s->obj, &s->last_x, &s->last_y, st.x, st.y);
            if (s->last_opa != (int16_t)st.opa) { aos_thunk_img_opa(s->obj, st.opa); s->last_opa = (int16_t)st.opa; any_dirty = 1; }
        } else if (w->type == TWIDGET_BOX || w->type == TWIDGET_BAR) {
            int16_t rw = (int16_t)w->w;
            int16_t rh = (w->type == TWIDGET_BOX) ? (int16_t)(w->h & 0xFFu) : (int16_t)w->h;
            int16_t rx = st.x, ry = st.y;
            if (w->type == TWIDGET_BAR) {
                int32_t span, num = theme_scaled_num(w, val, &span);
                if (builtin && w->prop_id==TPROP_POWER_W && val<0) num = -val > span ? span : -val;
                if (span > 0) {
                    if (w->flags & TWFLAG_BAR_VERTICAL) {
                        int16_t fh = (int16_t)((num * (int32_t)rh + (span >> 1)) / span);
                        ry = (int16_t)(st.y + (rh - fh)); rh = fh;
                    } else rw = (int16_t)((num * (int32_t)rw + (span >> 1)) / span);
                }
            }
            if (rw <= 0 || rh <= 0) goto hide_w;
            if (s->last_w != rw || s->last_h != rh) { n3_lv_set_size(s->obj, rw, rh); s->last_w = rw; s->last_h = rh; any_dirty = 1; }
            any_dirty |= theme_place(s->obj, &s->last_x, &s->last_y, rx, ry);
            if (s->last_col != st.color || s->last_opa != (int16_t)st.opa) {
                n3_lv_set_bg_color(s->obj, st.color, st.opa); s->last_col = st.color; s->last_opa = (int16_t)st.opa; any_dirty = 1;
            }
        }
        continue;
hide_w:
        any_dirty |= theme_place(s->obj, &s->last_x, &s->last_y, 500, 0);
    }
    return any_dirty;
}

#endif /* !N3_THEME_HOST_TEST */
#endif /* N3_THEME_ENGINE_H */
