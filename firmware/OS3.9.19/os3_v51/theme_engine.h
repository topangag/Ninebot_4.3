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
static const char *theme_asset_path(uint16_t id) {
    static char buf[16] = N3_THEME_PFX "a/000.png";
    _Static_assert(sizeof(N3_THEME_PFX "a/") - 1u == 4u, "theme asset prefix");
    buf[4] = (char)('0' + (id / 100u) % 10u);
    buf[5] = (char)('0' + (id / 10u) % 10u);
    buf[6] = (char)('0' + id % 10u);
    return buf;
}

static const char *theme_bg_path(uint16_t idx) {
    static char buf[16] = N3_THEME_PFX "bg/000.jpg";
    _Static_assert(sizeof(N3_THEME_PFX "bg/") - 1u == 5u, "theme bg prefix");
    buf[5] = (char)('0' + (idx / 100u) % 10u);
    buf[6] = (char)('0' + (idx / 10u) % 10u);
    buf[7] = (char)('0' + idx % 10u);
    return buf;
}

/* ---------- Pure Rule Evaluator (Shared with Host Unit Tests) ---------- */
typedef struct {
    uint8_t  vis;
    uint8_t  opa;
    int16_t  x, y;
    uint16_t asset;
    uint32_t color;
} ThemeResolvedState;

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
static uint8_t rule_head[N3_THEME_MAX_WIDGETS], rule_next[N3_THEME_MAX_RULES];
_Static_assert(TPROP_COUNT <= 31, "reserve bit 31 for time");
static uint32_t inputs[N3_THEME_MAX_WIDGETS];
static uint32_t used_inputs;
static int32_t prior_props[TPROP_COUNT];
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
        if(rules[i].action==TACT_BLINK || rules[i].action==TACT_PULSE_OPA) inputs[w]|=1u<<31;
        rule_next[i]=rule_head[w];
        rule_head[w]=(uint8_t)i;
    }
    used_inputs=0;
    for(unsigned i=0;i<h->widget_count;i++) used_inputs|=inputs[i];
}
static void theme_resolve_widget(const ThemeHeader *h, const ThemeWidgetDesc *w,
                                 uint8_t widx, const ThemeRuleDesc *rules,
                                 const int32_t props[TPROP_COUNT], uint32_t now_ms,
                                 ThemeResolvedState *out) {
    out->vis   = (w->flags & TWFLAG_VISIBLE_INIT) ? 1u : 0u;
    out->opa   = w->opa;
    out->x     = w->x;
    out->y     = w->y;
    out->asset = w->asset_base;
    out->color = theme_widget_base_color(h, w);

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
            case TACT_BLINK: {
                uint32_t period = (rd->param >= 100) ? (uint32_t)rd->param : 700u;
                out->vis = ((now_ms % period) < (period >> 1)) ? 1u : 0u;
                break;
            }
            case TACT_PULSE_OPA: {
                uint32_t period = (rd->param >= 100) ? (uint32_t)rd->param : 1000u;
                uint32_t phase = (now_ms % period) * 256u / period;
                /* Quantize to 8-step opacity to minimize LVGL alpha-blend churn */
#ifndef N3_THEME_HOST_TEST
                uint32_t wv = wave_smooth_255(phase);
#else
                uint32_t wv = (phase < 128u) ? (phase * 2u) : ((255u - phase) * 2u);
#endif
                uint32_t opa = 100u + (wv * 155u) / 255u;
                out->opa = (uint8_t)(opa & ~7u);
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
    ThemeSlot       w[N3_THEME_MAX_WIDGETS];
    ThemeDigitSlot  d[N3_THEME_MAX_DIGITS_POOL];
    uint32_t        applied_gen;
    FrameClock clock;
    uint16_t        bg_idx;
    uint8_t         live;
    uint8_t         built;
} ThemeEngine;

static ThemeEngine g_te;
/* Stock SDK has no exported move_foreground. Allocate sibling pairs in
 * paint order once. A digit consumes one rank just like an icon or bar.
 * Both objects at rank n always precede every object at rank n+1. */
static struct {lv_obj_t *img,*box;} layers[N3_THEME_MAX_WIDGETS+N3_THEME_MAX_DIGITS_POOL];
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

static __attribute__((noinline)) void theme_drop_sources(void) {
    ve_detach(g_te.bg_anim);
    ve_detach(g_te.bg_base);
    if (g_te.bg_base) { lv_image_set_src(g_te.bg_base, NULL); place(g_te.bg_base, 500, 0); }
    if (g_te.bg_anim) { lv_image_set_src(g_te.bg_anim, NULL); place(g_te.bg_anim, 500, 0); }
    for (uint32_t i = 0; i < N3_THEME_MAX_WIDGETS; i++) {
        if (g_te.w[i].obj) {
            if (g_te.w[i].kind == 1u) lv_image_set_src(g_te.w[i].obj, NULL);
            place(g_te.w[i].obj, 500, 0);
            theme_reset_slot_cache(&g_te.w[i]);
        }
    }
    for (uint32_t i = 0; i < N3_THEME_MAX_DIGITS_POOL; i++) {
        if (g_te.d[i].img) {
            lv_image_set_src(g_te.d[i].img, NULL);
            place(g_te.d[i].img, 500, 0);
            g_te.d[i].last_id = -1;
            g_te.d[i].last_x = 500;
            g_te.d[i].last_opa = -1;
        }
    }
    lv_image_cache_drop(NULL);
}

static void theme_hide(void) {
    if (!g_te.live) return;
#ifdef ASUKA_OS3_DE_DUAL_LAYER_H
    asuka_de_dual_teardown();
#endif
    g_te.live = 0u;
    if (g_te.root) place(g_te.root, 500, 0);
    theme_drop_sources();
}

static int theme_prepare_layout(void) {
    if (!g_te.root || !theme_is_active()) return 0;
    /* Drop any retained tile/asset cache entries before switching theme generation. */
    theme_drop_sources();
    if (!g_te.bg_base) g_te.bg_base = make_img(g_te.root, 500, 0, NULL);
    if (!g_te.bg_anim) g_te.bg_anim = make_img(g_te.root, 500, 0, NULL);
    if (!g_te.bg_base || !g_te.bg_anim) return 0;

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
            if (d_cursor+n>N3_THEME_MAX_DIGITS_POOL) return 0;
            s->digit_off=d_cursor;
            s->digit_cap=n;
            while(n--) {
                ThemeDigitSlot *digit=&g_te.d[d_cursor++];
                digit->img=theme_layer(rank++,0);
                if(!digit->img) return 0;
                digit->last_id=digit->last_opa=-1;
                digit->last_x=500;
            }
        } else {
            int box=ws[i].type==TWIDGET_BOX || ws[i].type==TWIDGET_BAR;
            s->kind=1+box;
            s->obj=theme_layer(rank++,box);
            if(!s->obj) return 0;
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

static void theme_set_digit_tile(ThemeDigitSlot *ds, int16_t asset_id, int16_t x, int16_t y, uint8_t opa) {
    if (!ds->img) return;
    if (asset_id < 0 || opa == 0u) {
        if (ds->last_x != 500) { place(ds->img, 500, 0); ds->last_x = 500; }
        return;
    }
    if (ds->last_id != asset_id) {
        /* V41: Retain hot digit PNGs in stock 1 MiB LVGL LRU cache; full drop still runs in theme_drop_sources(). */
        lv_image_set_src(ds->img, theme_asset_path((uint16_t)asset_id));
        ds->last_id = asset_id;
    }
    if (ds->last_x != x || ds->last_y != y) {
        place(ds->img, x, y);
        ds->last_x = x;
        ds->last_y = y;
    }
    if (ds->last_opa != (int16_t)opa) {
        lv_obj_set_local_style_prop(ds->img, AOS_STYLE_IMAGE_OPA, opa, LV_PART_MAIN);
        ds->last_opa = (int16_t)opa;
    }
}

static void theme_render_digits(ThemeSlot *s, const ThemeWidgetDesc *w,
                                const ThemeResolvedState *st, int32_t val) {
    if (s->digit_cap == 0u) return;
    if (!st->vis || st->opa == 0u) {
        for (uint8_t k = 0; k < s->digit_cap; k++) {
            theme_set_digit_tile(&g_te.d[s->digit_off + k], -1, 500, 0, 0u);
        }
        return;
    }
    int16_t toks[6];
    uint8_t cnt = 0u;
    int max_d = (w->asset_count > 4u) ? 4 : (int)w->asset_count;

    if (val < 0 && !(w->flags & TWFLAG_SHOW_SIGN)) {
        /* Invalid sentinel (e.g. -1 SOC/speed): render "--" */
        toks[cnt++] = (int16_t)(w->asset_base + 10u);
        toks[cnt++] = (int16_t)(w->asset_base + 10u);
    } else {
        int neg = (val < 0);
        uint32_t mag = neg ? (uint32_t)(-val) : (uint32_t)val;
        if (neg && (w->flags & TWFLAG_SHOW_SIGN)) {
            toks[cnt++] = (int16_t)(w->asset_base + 10u);
        }
        uint8_t tmp[5];
        int nd = 0;
        do { tmp[nd++] = (uint8_t)(mag % 10u); mag /= 10u; } while (mag && nd < max_d);
        if ((w->flags & TWFLAG_ZERO_PAD_2) && nd < 2 && max_d >= 2) tmp[nd++] = 0u;
        for (int j = nd - 1; j >= 0 && cnt < s->digit_cap; j--) {
            toks[cnt++] = (int16_t)(w->asset_base + tmp[j]);
        }
    }
    if ((w->flags & TWFLAG_SUFFIX_ASSET) && cnt < s->digit_cap) {
        toks[cnt++] = (int16_t)(w->asset_base + 11u);
    }

    int adv = (w->w > 0u) ? (int)w->w : 12;
    int total_w = (int)cnt * adv;
    int start_x = (int)st->x;
    if (w->flags & TWFLAG_ALIGN_CENTER) start_x -= total_w / 2;
    else if (w->flags & TWFLAG_ALIGN_RIGHT) start_x -= total_w;

    for (uint8_t k = 0; k < s->digit_cap; k++) {
        if (k < cnt) {
            theme_set_digit_tile(&g_te.d[s->digit_off + k], toks[k],
                                 (int16_t)(start_x + (int)k * adv), st->y, st->opa);
        } else {
            theme_set_digit_tile(&g_te.d[s->digit_off + k], -1, 500, 0, 0u);
        }
    }
}

/* Main per-frame renderer for active custom theme. Returns 1 if wallpaper frame advanced. */
static int custom_x,custom_y;
static int theme_render(uint32_t now_ms, const int32_t props[TPROP_COUNT], int force,int replace_speed) {
    if (!theme_is_active()) { theme_hide(); return 0; }
    if (!g_te.built || g_te.applied_gen != g_theme.generation) {
        if (!theme_prepare_layout()) { theme_hide(); return 0; }
        force = 1;
    }

    const ThemeHeader *h = theme_hdr();
    const ThemeWidgetDesc *ws = theme_widgets();
    const ThemeRuleDesc *rs = theme_rules();
    int wall_step = 0;
    static int last_cover;
    static int sleeping,legacy,starved;
    static unsigned logical;
    if(!g_te.live && !intro_visible)starved=0;
    if(intro_visible){
        if(!sleeping){
            ve_detach(g_te.bg_anim);ve_detach(g_te.bg_base);
            place(g_te.root,500,0);
            sleeping=1;
        }
        g_te.live=1;
        g_te.clock=(FrameClock){.last=now_ms};
        return 0;
    }
    if(sleeping){sleeping=0;force=1;}
    static unsigned retired;
    uint32_t dirty=changed_inputs(props);
    if(!g_te.live || force || replace_speed!=last_cover) {
        dirty=~0u;
        custom_x=172;custom_y=92;
    }
    last_cover=replace_speed;

    if (!g_te.live || force) {
        retired=0;
        logical=g_te.bg_idx;legacy=starved;
        place(g_te.root, 0, 0);
        n3_lv_set_bg_color(g_te.root, h->bg_color, 255u);
        if (h->bg_mode == TBG_SOLID) {
            place(g_te.bg_base, 500, 0);
            place(g_te.bg_anim, 500, 0);
        } else if (h->bg_mode == TBG_STATIC_FULL) {
            n3_lv_set_size(g_te.bg_base, 480, 272);
            if(ve_bind(g_te.bg_base,theme_bg_path(0),480,272,0)<0)
                lv_image_set_src(g_te.bg_base,theme_bg_path(0));
            place(g_te.bg_base, 0, 0);
            place(g_te.bg_anim, 500, 0);
        } else if (h->bg_mode == TBG_ANIM_FULL) {
            place(g_te.bg_base, 500, 0);
            n3_lv_set_size(g_te.bg_anim, 480, 272);
            if(legacy)lv_image_set_src(g_te.bg_anim,theme_bg_path(g_te.bg_idx));
            else if(ve_bind(g_te.bg_anim,theme_bg_path(g_te.bg_idx),
                    h->bg_mode==TBG_ANIM_FULL?480:h->bg_roi_w,
                    h->bg_mode==TBG_ANIM_FULL?272:h->bg_roi_h,reuse_tiles)<0){
                legacy=1;
                lv_image_set_src(g_te.bg_anim,theme_bg_path(g_te.bg_idx));
            }
            place(g_te.bg_anim, 0, 0);
            g_te.clock = (FrameClock){.last=now_ms};
        } else if (h->bg_mode == TBG_ANIM_ROI) {
            n3_lv_set_size(g_te.bg_base, 480, 272);
            lv_image_set_src(g_te.bg_base, N3_THEME_PFX "bg/base.jpg");
            place(g_te.bg_base, 0, 0);
            n3_lv_set_size(g_te.bg_anim, h->bg_roi_w, h->bg_roi_h);
            if(legacy)lv_image_set_src(g_te.bg_anim,theme_bg_path(g_te.bg_idx));
            else if(ve_bind(g_te.bg_anim,theme_bg_path(g_te.bg_idx),
                    h->bg_mode==TBG_ANIM_FULL?480:h->bg_roi_w,
                    h->bg_mode==TBG_ANIM_FULL?272:h->bg_roi_h,reuse_tiles)<0){
                legacy=1;
                lv_image_set_src(g_te.bg_anim,theme_bg_path(g_te.bg_idx));
            }
            place(g_te.bg_anim, h->bg_roi_x, h->bg_roi_y);
            g_te.clock = (FrameClock){.last=now_ms};
        }
        g_te.live = 1u;
    }

    /* Dynamic wallpaper cadence + optional 200ms gear-shift anti-flicker hold */
    if ((h->bg_mode == TBG_ANIM_FULL || h->bg_mode == TBG_ANIM_ROI) && h->bg_frame_count > 1u) {
        int paused = (h->flags & THFLAG_SHIFT_PAUSE) && (props[TPROP_SHIFT_HOLD] != 0);

        unsigned next=advance_wall(&g_te.clock,now_ms,h->bg_fps,theme_rate(h->bg_fps),paused,
                                   h->bg_frame_count,logical);
        logical=next;
        if(next!=g_te.bg_idx && !legacy){
            int result=ve_bind(g_te.bg_anim,theme_bg_path(next),
                    h->bg_mode==TBG_ANIM_FULL?480:h->bg_roi_w,
                    h->bg_mode==TBG_ANIM_FULL?272:h->bg_roi_h,reuse_tiles);
            if(result>0){g_te.bg_idx=next;wall_step=1;}
            else if(result<0)legacy=1;
            else if(ve_starving()){
                ve_detach(g_te.bg_anim);
                lv_image_set_src(g_te.bg_anim,theme_bg_path(g_te.bg_idx));
                legacy=starved=1;
            }
        }
        if(next!=g_te.bg_idx && legacy) {
            /* Keep the previous source in the bounded decoder LRU. Never free
             * the LVGL-owned path after set_src. Retry if assignment failed. */
            if(retired && retired!=next+1)lv_image_cache_drop(theme_bg_path(retired-1));
            retired=0;
            const char *path=theme_bg_path((uint16_t)next);
            lv_image_set_src(g_te.bg_anim,path);
            const char *bound=lv_image_get_src(g_te.bg_anim);
            if(bound && bound[5]==path[5] && bound[6]==path[6] && bound[7]==path[7]){
                if(!reuse_tiles)retired=g_te.bg_idx+1;
                g_te.bg_idx=(uint16_t)next;
                wall_step=1;
            }else lv_image_set_src(g_te.bg_anim,theme_bg_path(g_te.bg_idx));
        }
    }

    /* Widgets remain live even when the decoder is under pressure. */
    int speed_pos_set = 0;
    for (uint32_t i = 0; i < h->widget_count; i++) {
        const ThemeWidgetDesc *w = &ws[i];
        ThemeSlot *s = &g_te.w[i];
        if(!(inputs[i]&dirty)) continue;
        if(replace_speed && !speed_pos_set && w->type==TWIDGET_DIGITS && w->prop_id==TPROP_SPEED_KMH) {
            custom_x=172;custom_y=92;
        }
        ThemeResolvedState st;
        theme_resolve_widget(h, w, (uint8_t)i, rs, props, now_ms, &st);
        if((effects&1)&&w->prop_id==TPROP_TCS)st.vis=0;
        int32_t val = (w->prop_id < TPROP_COUNT) ? props[w->prop_id] : 0;

        if (w->type == TWIDGET_DIGITS) {
            if(replace_speed && w->prop_id==TPROP_SPEED_KMH && st.vis && st.opa) {
                if (!speed_pos_set) {
                    int dx=w->w*w->asset_count/2;
                    int x=st.x-68+((w->flags&TWFLAG_ALIGN_CENTER)?0:(w->flags&TWFLAG_ALIGN_RIGHT)?-dx:dx);
                    int y=st.y+w->h/2-43;
                    custom_x=x<0?0:x>344?344:x;
                    custom_y=y<30?30:y>186?186:y;
                    speed_pos_set=1;
                }
                st.vis=0;
            }
            theme_render_digits(s, w, &st, val);
            continue;
        }
        if (!s->obj) continue;
        if (!st.vis || st.opa == 0u) {
            if (s->last_x != 500) { place(s->obj, 500, 0); s->last_x = 500; }
            continue;
        }

        if (w->type == TWIDGET_ICON || w->type == TWIDGET_FRAME_GAUGE) {
            uint16_t aid = st.asset;
            if (w->type == TWIDGET_FRAME_GAUGE && w->asset_count > 1u) {
                int32_t span = (int32_t)w->max_val - (int32_t)w->min_val;
                int32_t cl = val;
                if (span > 0) {
                    if (cl < w->min_val) cl = w->min_val;
                    if (cl > w->max_val) cl = w->max_val;
                    uint32_t idx = (uint32_t)(cl - w->min_val) * (uint32_t)(w->asset_count - 1u) / (uint32_t)span;
                    aid = (uint16_t)(w->asset_base + idx);
                }
            }
            if (s->last_asset != (int16_t)aid) {
                /* V41: Retain hot icon/gauge PNGs in stock 1 MiB LVGL LRU cache; full drop still runs in theme_drop_sources(). */
                lv_image_set_src(s->obj, theme_asset_path(aid));
                s->last_asset = (int16_t)aid;
            }
            if (s->last_x != st.x || s->last_y != st.y) {
                place(s->obj, st.x, st.y);
                s->last_x = st.x; s->last_y = st.y;
            }
            if (s->last_opa != (int16_t)st.opa) {
                lv_obj_set_local_style_prop(s->obj, AOS_STYLE_IMAGE_OPA, st.opa, LV_PART_MAIN);
                s->last_opa = (int16_t)st.opa;
            }
        } else if (w->type == TWIDGET_BOX || w->type == TWIDGET_BAR) {
            int16_t rw = (int16_t)w->w;
            int16_t rh = (w->type == TWIDGET_BOX) ? (int16_t)(w->h & 0xFFu) : (int16_t)w->h;
            int16_t rx = st.x, ry = st.y;
            if (w->type == TWIDGET_BAR) {
                int32_t span = (int32_t)w->max_val - (int32_t)w->min_val;
                int32_t cl = val;
                if (span > 0) {
                    if (cl < w->min_val) cl = w->min_val;
                    if (cl > w->max_val) cl = w->max_val;
                    int32_t num = cl - w->min_val;
                    if (w->flags & TWFLAG_BAR_VERTICAL) {
                        int16_t fh = (int16_t)((num * (int32_t)rh + span / 2) / span);
                        ry = (int16_t)(st.y + (rh - fh));
                        rh = fh;
                    } else {
                        rw = (int16_t)((num * (int32_t)rw + span / 2) / span);
                    }
                }
            }
            if (rw <= 0 || rh <= 0) {
                if (s->last_x != 500) { place(s->obj, 500, 0); s->last_x = 500; }
                continue;
            }
            if (s->last_w != rw || s->last_h != rh) {
                n3_lv_set_size(s->obj, rw, rh);
                {
                    lv_obj_set_local_style_prop(s->obj, AOS_STYLE_RADIUS, w->type==TWIDGET_BOX ? (uint32_t)(w->h >> 8) : 0u, LV_PART_MAIN);
                }
                s->last_w = rw; s->last_h = rh;
            }
            if (s->last_x != rx || s->last_y != ry) {
                place(s->obj, rx, ry);
                s->last_x = rx; s->last_y = ry;
            }
            if (s->last_col != st.color || s->last_opa != (int16_t)st.opa) {
                n3_lv_set_bg_color(s->obj, st.color, st.opa);
                s->last_col = st.color; s->last_opa = (int16_t)st.opa;
            }
        }
    }
    return wall_step;
}

#endif /* !N3_THEME_HOST_TEST */
#endif /* N3_THEME_ENGINE_H */
