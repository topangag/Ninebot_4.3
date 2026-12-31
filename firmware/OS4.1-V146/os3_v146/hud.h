#define tile_xy original_tile_xy
#include "../os2_v35/tiles.h"
#undef tile_xy
#include "tile_positions.h"
#define tile_xy_at(id) tile_positions[tile_index[(id)]]
typedef struct { lv_obj_t *img; int16_t id,x,y,opa; } HudSlot;
#include "hud_render.h"
static inline HudRender *hud_render_get(void) { return render; }
#define HUD_RENDER_CACHE() HudRender *const render = hud_render_get(); (void)render
static lv_obj_t *hud, *wth_ico, *wth_lbl;
#define charge (render->charge)
#define hud_shade (render->hud_shade)
#define pan_bg (render->pan_bg)
#define warning_lamps    (render->warning_lamps)
#define r_card_obj       (render->r_card_obj)
#define r_card_acc       (render->r_card_acc)
#define wdg_g            (render->wdg_g)
#define sb_ico           (render->sb_ico)
#define sb_txt           (render->sb_txt)
#define pg_dot           (render->pg_dot)
#define r_dig            (render->r_dig)
#define ring_sb_txt_x    (render->ring_sb_txt_x)
#define ring_sb_txt_opa  (render->ring_sb_txt_opa)
#define sb_ico_state     (render->sb_ico_state)
#define ring_lbl_font_ok (render->ring_lbl_font_ok)
#define digit_src        (render->digit_src)
static int16_t hud_live, hud_level=-1, hud_regen=-1, hud_lamps=-1;
static WeatherSlot g_hud_wth = { -1, -127, -1, 0u, 0u };

/* Ring animation & sidebar/card/music-stage widgets */
#include "motion_clock.h"
static MotionClock morph_clock;
static int morph_render;
static int16_t ring_anim_active;
static int16_t ring_dx, ring_mus_sh;
#define ring_last_dx       (render->rc.dx)
#define ring_last_hl_y     (render->rc.hl_y)
#define ring_last_sb_w     (render->rc.sb_w)
#define ring_last_sb_h     (render->rc.sb_h)
#define ring_last_sb_x     (render->rc.sb_x)
#define ring_last_sb_opa   (render->rc.sb_opa)
#define ring_last_sb_row   (render->rc.sb_row)
#define ring_last_hl_sh    (render->rc.hl_sh)
#define ring_last_sb_nc    (render->rc.sb_nc)
#define ring_last_dot_w    (render->rc.dot_w)
#define ring_last_dot_dx   (render->rc.dot_dx)
#define ring_last_dot_dy   (render->rc.dot_dy)
#define ring_last_dot_sub  (render->rc.dot_sub)
#define ring_last_acc0     (render->rc.acc0)
#define ring_last_acc1     (render->rc.acc1)
#define ring_last_dy       (render->rc.dy)
#define ring_last_opa      (render->rc.opa)
#define ring_last_card_x0  (render->rc.card_x0)
#define ring_last_card_x1  (render->rc.card_x1)
#define ring_last_c0y      (render->rc.c0y)
#define ring_last_c1y      (render->rc.c1y)
#define ring_last_cov_opa  (render->rc.cov_opa)
#define ring_last_cov_dy   (render->rc.cov_dy)
#define ring_last_mus_p    (render->rc.mus_p)
#define ring_last_sub      (render->rc.sub)
#define mus_last_spd       (render->rc.mus_spd)
#define ring_last_edy      (render->rc.edy)
#define ring_last_cov_lg   (render->rc.cov_lg)
#define ring_last_show_cov (render->rc.show_cov)
#define ring_last_cov_gen  (render->rc.cov_gen)
/* r_card_obj: 0=nav, 1=mus, 2=tr1, 3=tr2, 4=tr_div, 5=mus_cov (protruding 51x51) */
#define sb_box (render->sb_box)
#define sb_ref (render->sb_ref)
#define sb_hl (render->sb_hl)
#define nav_unit_img (render->timg[0])
#define mus_ico (render->timg[1])
#define mus_spd_u (render->timg[2])
#define nav_ico (render->timg[3])
#define nav_road_lbl (render->lbl[0])
#define nav_sub_lbl (render->lbl[1])
#define mus_title_lbl (render->lbl[2])
#define mus_art_lbl (render->lbl[3])
#define mus_badge_lbl (render->lbl[4])
#define mus_time_lbl (render->lbl[5])
#define mus_rng_lbl (render->lbl[6])
#define mus_eq (render->mus_eq)
#define mus_bar_bg (render->mus_bar_bg)
#define mus_bar_fg (render->mus_bar_fg)
#define mus_dock (render->mus_dock)
#define mus_badge (render->mus_badge)
#define pan_end (render->pan_end)

static uint8_t nav_ico_cur, eq_frame_cur = 99u;


static uint32_t last_wdg_refract = 0xFFFFFFFFu;
#ifndef ASUKA_RT_HEAP
static LvImgDsc g_cov_dsc = {
    0x00001219u,
    OS39_COVER_W, OS39_COVER_H, OS39_COVER_W * 2u, 0u,
    OS39_COVER_BYTES,
    NULL,
    NULL
};
#endif
static void bind_cjk_font(lv_obj_t *,uint8_t *,int);
#include "panorama.h"
static __attribute__((noinline)) int mp_lerp(int a, int b) {
    return (int)ha_lerp_q10(a, b, g_ha.mus_p);
}

static __attribute__((noinline)) void set_rect(lv_obj_t *o, int x, int y, int w, int h) {
    hud_size(o, w, h);
    hud_position(o, x, y);
}

static void os39_meta_detach_cover(void) {
    const void *cur = (render && r_card_obj[5]) ? lv_image_get_src(r_card_obj[5]) : NULL;
    if (cur == (const void *)&g_cov_dsc || cur == (const void *)&g_cov_lg_dsc) {
        lv_image_set_src(r_card_obj[5], aos_pfx("r_cov_def.png"));
        lv_image_cache_drop(&g_cov_dsc);
        lv_image_cache_drop(&g_cov_lg_dsc);
        ring_last_show_cov = 99u; ring_last_cov_lg = 99u;
        ring_last_cov_gen = 0xFFFFFFFFu;
    }
    fx_hide(COVER); if (render) ring_last_show_cov=99;
    g_cov_dsc.data = NULL;
    free_lg_cover_buf();
}

static __attribute__((noinline)) void bind_cjk_font(lv_obj_t *l, uint8_t *bound, int sz12) {
    const void *fp = sz12 ? N3_MISANS_12_PTR : N3_MISANS_10_PTR;
    if (!fp) fp = sz12 ? N3_MISANS_10_PTR : N3_MISANS_12_PTR;
    if (fp) {
        lv_obj_set_local_style_prop(l, LV_STYLE_TEXT_FONT, (uint32_t)(uintptr_t)fp, LV_PART_MAIN);
        if (bound) *bound = 1u;
    } else if (bound) *bound = 0u;
}

static __attribute__((noinline)) lv_obj_t *make_cjk_lbl(lv_obj_t *p, int x, int y, int w, int h, uint32_t rgb, int sz12, uint8_t *bound) {
    lv_obj_t *l = am_widget(lv_label_create(p),2);
    if (!l) return NULL;
    n3_lv_set_pad_all(l, 0);
    lv_obj_set_local_style_prop(l, LV_STYLE_ALIGN, 0u, LV_PART_MAIN);
    n3_lv_set_pos(l, x, y);
    n3_lv_set_size(l, w, h);
    n3_lv_set_text_color(l, rgb);
    bind_cjk_font(l, bound, sz12);
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_label_set_text(l, "");
    return l;
}

static __attribute__((noinline)) void set_cjk_lbl(lv_obj_t *l, char *cache, unsigned cap, const char *s, uint8_t *bound, int sz12) {
    if (!l || !s) return;
    if (bound && !*bound) bind_cjk_font(l, bound, sz12);
    unsigned i = 0u;
    int diff = 0;
    while (i + 1u < cap && s[i]) {
        if (cache[i] != s[i]) diff = 1;
        i++;
    }
    if (cache[i] != '\0') diff = 1;
    if (!diff) return;
    for (unsigned j = 0u; j < i; j++) cache[j] = s[j];
    cache[i] = '\0';
    lv_label_set_text(l, cache);
}

static __attribute__((noinline)) const char *ring_p3(const char *t3, int idx) {
    char s[11] = "r_ico0.png";
    s[2] = t3[0]; s[3] = t3[1]; s[4] = t3[2]; s[5] = (char)('0' + idx);
    return aos_pfx(s);
}

static __attribute__((noinline)) const char *ring_dig_path(char ch) {
    char s[9] = "r_d0.png";
    s[3] = (ch == '.') ? 'd' : ((ch == '-') ? 'm' : ch);
    return aos_pfx(s);
}

static __attribute__((noinline)) void draw_big_digits(int base_slot, int x, int y, const char *s, int *out_end_x) {
    int cx = x;
    for (int i = 0; i < 5; i++) {
        lv_obj_t *o = r_dig[base_slot + i];
        if (!o) continue;
        char c = s ? s[i] : '\0';
        if (c && ((c >= '0' && c <= '9') || c == '.' || c == '-')) {
            if(digit_src[base_slot+i]!=c){
                lv_image_set_src(o, ring_dig_path(c));
                digit_src[base_slot+i]=c;
            }
            hud_position(o, cx, y);
            cx += (c == '.') ? 7 : ((c == '-') ? 10 : 13);
        } else {
            hud_hide(o);
            s = NULL;
        }
    }
    if (out_end_x) *out_end_x = cx;
}

static int8_t hud_card_layout_key = -1;
static __attribute__((noinline)) void hide_mus_chrome(int all) {
    free_lg_cover_buf();
    if (all) { fx_hide(COVER); fx_hide(EQ); eq_frame_cur = 99; }
    if (!render) return;
    lv_obj_t *const objs[6] = {mus_dock,mus_badge,mus_time_lbl,pan_end,mus_spd_u,mus_rng_lbl};
    for (int i = 0; i < 6; i++) if (objs[i]) hud_hide(objs[i]);
}

static __attribute__((noinline)) void hide_ring_cards(void) {
    hud_card_layout_key = -1;
    if (render) for (int i = 0; i < 6; i++) if (r_card_obj[i]) hud_hide(r_card_obj[i]);
    hide_mus_chrome(1);
    if (fx && fx->scene != FX_MENU) fx_release();
    if (g_cov_lg_buf) {
        free_lg_cover_buf();
        if (render) ring_last_cov_lg = 99u;
    }
    if (render) { ring_last_mus_p = -1; mus_last_spd = -99; }
}

static __attribute__((noinline)) void hide_digs(int from, int to) {
    if (!render) return;
    for (int i = from; i < to; i++) if (r_dig[i]) hud_hide(r_dig[i]);
}

static __attribute__((noinline)) void ring_cache_reset(void) {
    ring_dx = 0; hud_card_layout_key = -1;
    if (!render) return;
    for (unsigned i = 0; i < sizeof(render->rc); i++) ((uint8_t *)&render->rc)[i] = 0xCDu;
    for (int i = 0; i < 6; i++) { ring_sb_txt_x[i] = 500; ring_sb_txt_opa[i] = -1; sb_ico_state[i] = 99u; }
}

#include "hud_motion.h"

static __attribute__((noinline)) void fmt_dec1(char *out, int32_t val10) {
    char *p = out;
    if (val10 < 0) { *p++ = '-'; val10 = -val10; }
    p = put_uint(p, (unsigned)(val10 / 10));
    *p++ = '.';
    *p++ = (char)('0' + (val10 % 10));
    *p = '\0';
}

static __attribute__((noinline)) char *append_mmss(char *p, uint32_t s) {
    uint32_t m = s / 60u, sec = s % 60u;
    if (m < 10u) *p++ = '0';
    p = put_uint(p, m);
    *p++ = ':';
    *p++ = (char)('0' + (sec / 10u));
    *p++ = (char)('0' + (sec % 10u));
    return p;
}

static __attribute__((noinline)) lv_obj_t *r_bar(lv_obj_t *p, int x, int y, int w, int h, uint32_t bg, int rad) {
    return mk_b(p, x, y, w, h, bg, 230u, (uint32_t)rad);
}

static __attribute__((noinline)) int prepare_hud(void) {
    if (!hud) return 0;
    if (!render) {
        render = (HudRender *)(uintptr_t)PP_MALLOC(sizeof(*render));
        if (!render) return 0;
        fx_zero(render, sizeof(*render));
        ring_cache_reset();
    }
    HUD_RENDER_CACHE();
    if(!pan_bg && arena)make_group(AMM_MUSIC,hud);
    if(!pan_bg && !(pan_bg=mk_img_h(hud)))return 0;
    if (!hud_shade && !(hud_shade = mk_b(hud, 155, 78, 170, 96, 0u, 48u, 48))) return 0;
    /* Create Music page driving telemetry dock BEFORE render->hs[] so Gear/Battery/SOC/Range/Voltage draw ON TOP! */
    if (!mus_dock) {
        if (!(mus_dock = make_box(hud, 500, 224, 426, 40, 0x0D1520u, 225u, 12, 1, 0x354D69u, 190u))) return 0;
        mk_b(mus_dock, 132, 8, 1, 22, 0xFFFFFFu, 32u, 0);
        mk_b(mus_dock, 247, 8, 1, 22, 0xFFFFFFu, 32u, 0);
    }
    for (int i = 0; i < 50; i++) if (!render->hs[i].img) {
        if (!(render->hs[i].img = mk_img_h(hud))) return 0;
        render->hs[i].id = -1; render->hs[i].x = 500; render->hs[i].opa = 255;
    }
    if (!charge && !(charge = r_bar(hud, 500, 0, 1, 7, 0xf5f8fc, 1))) return 0;
    for (int i = 0; i < 6; i++) if (!warning_lamps[i]) {
        char sp[11] = "small0.png";
        sp[5] = (char)('0' + i);
        if (!(warning_lamps[i] = make_img(hud, 500, 0, aos_pfx(sp)))) return 0;
    }
    if (!wth_ico && !(wth_ico = mk_img_h(hud))) return 0;
    if (!wth_lbl && !(wth_lbl = make_cjk_lbl(hud, 500, 247, 44, 16, 0xDCE6F4u, 1, &g_hud_wth.font_ok))) return 0;
    for (int i = 0; i < 3; i++) if (!pg_dot[i] && !(pg_dot[i] = r_bar(hud, 500, 216, 4, 4, 0xFFFFFFu, 2))) return 0;

    if (!r_card_obj[0]) {
        for (int i = 0; i < 4; i++) {
            if (!(r_card_obj[i] = make_box(hud, 500, (i & 1) ? 146 : 34, 138, 83, 0x0E151Eu, 154u, 12, 1, 0x7A90A8u, 120u))) return 0;
            if (!(r_card_acc[i] = mk_b(r_card_obj[i], 48, 1, 42, 2, 0xFF7A48u, 235u, 1))) return 0;
            if (!(wdg_g[i] = mk_img0(r_card_obj[i], 500, 2, ring_p3("glw", 3)))) return 0;
        }
        static const struct { uint8_t p, x, y, w, opa, r, g, b; } divs[3] = {
            {0, 10, 59, 118, 42u, 0xFF, 0xFF, 0xFF}, {2, 9, 68, 120, 72u, 0x32, 0xE8, 0x92}, {3, 9, 74, 120, 72u, 0x52, 0xBB, 0xFF}
        };
        for (int i = 0; i < 3; i++) mk_b(r_card_obj[divs[i].p], divs[i].x, divs[i].y, divs[i].w, 1, ((uint32_t)divs[i].r<<16)|((uint32_t)divs[i].g<<8)|divs[i].b, divs[i].opa, 0);
        if (!(r_card_obj[4] = make_img(hud, 500, 122, aos_pfx("r_tr_div.png")))) return 0;

        mus_badge=make_box(r_card_obj[1],500,0,110,24,0,0,0,0,0,0);
        if(!mus_badge)return 0;
        for(int j=0;j<4;j++)if(!(pan_meter[j]=mk_b(mus_badge,j*5,4,3,11,0xffffff,255,2)))return 0;
        mus_bar_bg=mk_b(r_card_obj[1],500,0,1,6,0xffffff,66,3);
        mus_bar_fg=mk_b(r_card_obj[1],500,0,1,6,0xffffff,255,3);
        pan_end=make_cjk_lbl(r_card_obj[1],500,0,60,16,0xe8dfe9,1,NULL);
        if(!mus_bar_bg || !mus_bar_fg || !pan_end)return 0;
        lv_obj_set_local_style_prop(pan_end,94u,3u,LV_PART_MAIN);
        if (!(r_card_obj[5] = make_img(hud, 500, 136, aos_pfx("r_cov_def.png")))) return 0;
        n3_lv_set_size(r_card_obj[5], 51, 51);
        fx_obj[COVER]=mk_img_h(hud);
        fx_obj[EQ]=mk_img_h(r_card_obj[1]);
        for(int a=0;a<2;a++)fx_obj[a?SPEED_BARS:WAVE]=mk_img_h(r_card_obj[2+a]);
        static const struct { uint8_t p, xb, y, off; } tl[8] = {
            {2, 8, 5, 0}, {2, 88, 5, 12}, {3, 8, 5, 24}, {3, 98, 5, 36},
            {0, 255, 16, 48}, {1, 10, 14, 57}, {4, 255, 240, 36}, {0, 4, 5, 255},
        };
        static const char tstr[] = "r_tr_c1.png\0r_tr_u1.png\0r_tr_c2.png\0r_tr_u2.png\0r_um.png\0r_mus.png";
        for (int i = 0; i < 8; i++) {
            lv_obj_t *par = (tl[i].p == 4) ? hud : r_card_obj[tl[i].p];
            lv_obj_t *o = make_img(par, tl[i].xb == 255 ? 500 : tl[i].xb, tl[i].y, tl[i].off == 255 ? ring_p3("nav", 1) : aos_pfx(tstr + tl[i].off));
            if (!o) return 0;
            if (i >= 4) render->timg[i - 4] = o;
        }
        mus_eq = make_img(r_card_obj[1], 10, 56, ring_p3("eqf", 0));
        nav_ico_cur = 1u; eq_frame_cur = 0u;

        static const uint32_t lcol[7] = { 0xE8FFF9u, 0xA8E6D8u, 0xFFFFFFu, 0xE1D6E2u, 0xFFFFFFu, 0xE8DFE9u, 0x8AA6C4u };
        static const struct { uint8_t p, sz12, xb, y, w, h; } lb[7] = {
            {0, 1,  50,  38,  82, 17}, {0, 0,   9,  63, 120, 15},
            {1, 1,  50,  12,  82, 17}, {1, 0,  50,  32,  82, 15},
            {2, 1,  24,   2,  80, 19}, {1, 1, 255, 140, 70, 18},
            {3, 0, 255, 238,  28, 15},
        };
        for (int i = 0; i < 7; i++) {
            lv_obj_t *par = (lb[i].p == 2) ? mus_badge : ((lb[i].p == 3) ? hud : r_card_obj[lb[i].p]);
            if (par) render->lbl[i] = make_cjk_lbl(par, lb[i].xb == 255 ? 500 : lb[i].xb, lb[i].y, lb[i].w, lb[i].h, lcol[i], lb[i].sz12, &ring_lbl_font_ok[i]);
        }
        if (mus_rng_lbl) lv_label_set_text(mus_rng_lbl, "\xE7\xBB\xAD\xE8\x88\xAA"); /* 续航 */
        for (int i = 0; i < 10; i++) if (!(r_dig[i] = mk_img_h(hud))) return 0;

        for (unsigned i = 0; i < TRIP_BUCKET_COUNT; i++) {
            render->tr_bar[i] = r_bar(r_card_obj[2], 500, 60, 5, 2, 0x32E892u, 1);
            render->tr_spd[i] = r_bar(r_card_obj[3], 500, 66, 5, 4, 0x52BBFFu, 2);
            if (!render->tr_bar[i] || !render->tr_spd[i]) return 0;
        }
    }

    /* Sidebar created LAST so expanded sidebar ALWAYS floats cleanly above Music Stage & Cover! */
    if (!sb_box) {
        sb_box = make_box(hud, 500, 29, 34, 206, 0x101620u, 145u, 15, 1, 0x9EB4CCu, 125u);
        if (!sb_box || !(sb_ref = make_img(sb_box, 6, 17, ring_p3("glw", 0)))) return 0;
        aos_thunk_img_opa(sb_ref, 120u);
        if (!(sb_hl = make_box(sb_box, 3, 4, 28, 32, 0xC8D8ECu, 54u, 15, 1, 0xF0F6FFu, 165u))) return 0;
        for (int i = 0; i < 6; i++) {
            sb_ico[i] = mk_img_h(sb_box);
            sb_txt[i] = mk_img_h(sb_box);
            if (!sb_ico[i] || !sb_txt[i]) return 0;
            sb_ico_state[i] = 99u;
        }
    }
    return 1;
}

static __attribute__((noinline)) void hide_hud(void) {
    HUD_RENDER_CACHE();
    if (!hud_live || !render) return;
    hide_obj(hud);
    hud_live = 0;
    for (int i = 0; i < 50; i++) if (render->hs[i].id >= 0) {
        lv_image_set_src(render->hs[i].img, NULL);
        render->hs[i].id = -1;
    }
    for (int i = 0; i < 6; i++) hide_obj(warning_lamps[i]);
    if (wth_ico) place(wth_ico, 500, 245);
    if (wth_lbl) place(wth_lbl, 500, 247);
    g_hud_wth.last_ico = -1; g_hud_wth.last_temp = -127; g_hud_wth.last_vis = -1;
    if (sb_box) hud_position(sb_box, 500, 29);
    hide_ring_cards();
    for (int i = 0; i < 10; i++) if (r_dig[i]) { digit_src[i]=0; lv_image_set_src(r_dig[i], NULL); hud_hide(r_dig[i]); }
    ring_cache_reset();
    eq_frame_cur = 99u;
    hud_lamps = -1;
    free_lg_cover_buf();
}

static __attribute__((noinline)) void tile(int n, int id, int x, int y, int opa) {
    HudSlot *s = &render->hs[n];
    if (id < 0 || !opa) {
        if (s->x != 500) hud_slot_move(s,500,0);
        return;
    }
    if (id != s->id) { lv_image_set_src(s->img, tile_path(id>=R_rimD0 && id<R_side10 ? R_rimE0+(id-R_rimE0)%14 : id)); s->id = (int16_t)id; }
    hud_slot_move(s,x,y);
    if (opa != s->opa) { aos_thunk_img_opa(s->img, (uint32_t)opa); s->opa = (int16_t)opa; }
}
static __attribute__((noinline)) void moved_tile(int n, int id, int dx, int opa) {
    int o = (g_ha.ring_opa < 255u) ? ((opa * (int)g_ha.ring_opa) >> 8) : opa;
    tile(n, id, tile_xy_at(id)[0] + dx, tile_xy_at(id)[1] + g_ha.ring_dy, o);
}
static __attribute__((noinline)) void small_value_xy(int n, int v, int x, int y, int suffix) {
    int count = v >= 100 ? 3 : (v < 0 || v >= 10 ? 2 : 1);
    int div = count == 3 ? 100 : count == 2 ? 10 : 1;
    for (int i = 0; i < 3; i++) {
        int d = v < 0 ? 10 : v / div % 10;
        tile(n + i, R_num0 + d, x - 1, y, i < count ? 255 : 0);
        if (i < count) x += d == 10 ? 5 : 8;
        if (div > 1) div /= 10;
    }
    tile(n + 3, R_suffix0 + suffix, x + (suffix ? 2 : 0), y, 255);
}
static void ring_speed(int spd, int dx) {
    int count = spd < 0 ? 0 : spd >= 100 ? 3 : spd >= 10 ? 2 : 1;
    int idx = count == 3 ? 10 : 0, w = 0, d[3] = {0};
    for (int i = count - 1; i >= 0; i--) { d[i] = idx + spd % 10; spd /= 10; w += advances[d[i]]; }
    int left = 240 + dx - (w >> 1);
    for (int i = 0; i < 3; i++) {
        int a = advances[d[i]];
        tile(23 + i, R_speed780 + d[i], left + (a >> 1) - 39, 85 + g_ha.ring_dy, i < count ? (int)g_ha.ring_opa : 0);
        left += a;
    }
}

#include "hud_sidebar.h"

#include "hud_trip.h"

static __attribute__((noinline)) void draw_nav_meta(int card_x0, int c0y) {
    HUD_RENDER_CACHE();
    const Os39NavMeta *nav = &g_meta.nav;
    uint8_t d = nav->dir;
    if (d >= 1u && d <= OS39_NAV_DIR_MAX && d != nav_ico_cur) {
        lv_image_set_src(nav_ico, ring_p3("nav", d));
        nav_ico_cur = d;
    }
    char dbuf[8];
    uint32_t m = nav->next_dist_m;
    int is_km = (m != OS39_META_DIST_NONE && m >= 1000u);
    if (m == OS39_META_DIST_NONE) { dbuf[0]=dbuf[1]='-'; dbuf[2]=0; }
    else if (is_km) fmt_dec1(dbuf, (int32_t)((m + 50u) / 100u));
    else *put_uint(dbuf, m) = 0;
    int end_x = card_x0 + 52;
    draw_big_digits(0, card_x0 + 50, c0y + 7, dbuf, &end_x);
    lv_image_set_src(nav_unit_img, aos_pfx(is_km ? "r_uk.png" : "r_um.png"));
    hud_position(nav_unit_img, (m == OS39_META_DIST_NONE) ? 500 : (end_x - card_x0 + 3), 15);
    set_cjk_lbl(nav_road_lbl, render->ring_last_road, sizeof(render->ring_last_road),
                nav->road[0] ? nav->road : "--", &ring_lbl_font_ok[0], 1);
    char sbuf[32]; char *sp = sbuf;
    if (nav->rem_time_s != OS39_META_DIST_NONE) {
        uint32_t mins = (nav->rem_time_s + 30u) / 60u;
        if (mins == 0u) mins = 1u;
        sp = put_str(put_uint(sp, mins), "\xE5\x88\x86");
    } else sp = put_str(sp, "--");
    sp = put_str(sp, " \xC2\xB7 ");
    if (nav->rem_dist_m != OS39_META_DIST_NONE) {
        if (nav->rem_dist_m >= 1000u) {
            fmt_dec1(sp, (int32_t)((nav->rem_dist_m + 50u) / 100u));
            while (*sp) sp++;
            sp = put_str(sp, "km");
        } else { sp = put_uint(sp, nav->rem_dist_m); *sp++='m'; }
    } else sp = put_str(sp, "--");
    *sp = '\0';
    set_cjk_lbl(nav_sub_lbl, render->ring_last_nsub, sizeof(render->ring_last_nsub), sbuf, &ring_lbl_font_ok[1], 0);
}

#include "hud_music.h"

#include "hud_cards.h"

static __attribute__((noinline)) int update_weather_slot(
    WeatherSlot *ws, lv_obj_t *ico, lv_obj_t *lbl, uint32_t now,
    int vis, int force, int ix, int iy, int lx, int ly
) {
    int dirty = 0;
    if (!vis) {
        if (ws->last_vis != 0) {
            if (ico) place(ico, 500, iy);
            if (lbl) place(lbl, 500, ly);
            ws->last_vis = 0;
            dirty = 1;
        }
        return dirty;
    }
    if (ws->last_vis != 1) {
        if (ico) place(ico, ix, iy);
        if (lbl) place(lbl, lx, ly);
        ws->last_vis = 1;
        dirty = 1;
    }
    if (force || ws->last_ico < 0 || (now - ws->last_poll_ms) >= 500u) {
        ws->last_poll_ms = now;
        uint8_t wico = 0u;
        int8_t wtmp = -128;
        int wok = asuka_weather_decode(
            n3_get_exchanged_data(N3_PROP_WEATHER_SIGN),
            n3_get_exchanged_data(N3_PROP_WEATHER_DAY_NIGHT),
            n3_get_exchanged_data(N3_PROP_WEATHER_TEMP),
            &wico, &wtmp);
        if (ico && (int8_t)wico != ws->last_ico) {
            char wp[8] = "w00.png";
            wp[1] = (char)('0' + (wico / 10u));
            wp[2] = (char)('0' + (wico % 10u));
            lv_image_set_src(ico, aos_pfx(wp));
            ws->last_ico = (int8_t)wico;
            dirty = 1;
        }
        int8_t tkey = wok ? wtmp : (int8_t)-128;
        if (lbl && tkey != ws->last_temp) {
            char tb[10];
            char *q = tb;
            if (wok) {
                int tv = (int)wtmp;
                if (tv < 0) { *q++ = '-'; tv = -tv; }
                q = put_uint(q, (uint32_t)tv);
            } else { *q++ = '-'; *q++ = '-'; }
            *q++ = '\xC2'; *q++ = '\xB0'; *q = '\0';
            n3_lv_set_text_color(lbl, wok ? 0xDCE8F6u : 0x7E92A8u);
            bind_cjk_font(lbl, &ws->font_ok, 1);
            lv_label_set_text(lbl, tb);
            ws->last_temp = tkey;
            dirty = 1;
        }
    }
    return dirty;
}

static __attribute__((noinline)) int draw_hud(uint32_t now, int gear, int speed, int soc, int range, uint32_t timestamp,
                     int regen, int left, int right, int tcs, int shifted, int ready, int alert_busy) {
    HUD_RENDER_CACHE();
    static const uint8_t mode[7] = {0, 0, 3, 3, 1, 2, 0};
    AsukaHomeAnim *ha = &g_ha;
    RingCache *rc = &render->rc;
    int color = mode[gear], dx = ring_dx, mp = (int)ha->mus_p, edy = (int)ha->mus_ent_dy, sb_sh = ring_mus_sh;
    static int16_t dial_mp, dial_edy;
    int dx_changed = (dx != rc->dx || ha->ring_dy != rc->dy || (int)ha->ring_opa != rc->opa || mp != dial_mp || edy != dial_edy);
    dial_mp = (int16_t)mp; dial_edy = (int16_t)edy;
    if (dx_changed) {
        if (dx != rc->dx || ha->ring_dy != rc->dy)
            hud_position(hud_shade, mp > 768 ? 500 : (155 + dx), 78 + ha->ring_dy);
        rc->dx = (int16_t)dx; rc->dy = (int16_t)ha->ring_dy; rc->opa = (int16_t)ha->ring_opa;
    }
    enum { dial_max = 70, silver_end = dial_max * 54, color_span = dial_max * 46 };
    int v = speed < 0 ? 0 : speed > dial_max ? dial_max : speed;
    static int16_t last_speed = -1, last_color = -1, last_regen = -1;
    int immediate = !hud_live || dx_changed || last_color != color || last_regen != regen ||
        ((speed <= 0) != (last_speed <= 0)) || (v == dial_max && last_speed < dial_max);
    int refresh = ring_due(now, immediate) && (v > 0 || immediate);
    /* The first transition to zero still clears every lit segment. */
    if (refresh && (v || last_speed>0)) {
        int silver = (v * 100 * 8 + (silver_end >> 1)) / silver_end;
        if (v && !silver) silver = 1;
        int colored = v * 100 <= silver_end ? 0 : ((v * 100 - silver_end) * 14 + (color_span >> 1)) / color_span;
        if (v < dial_max && colored == 14) colored = 13;
        int pulse = 175 + (((int)wave_smooth_255(((now % 1600u) << 8) / 1600u) * 80) >> 8);
        for (int i = 0; i < 8; i++)
            moved_tile(i, R_silver0 + i, dx, i >= silver ? 0 : (!colored && i == silver - 1 ? pulse : 255));
        for (int i = 0; i < 14; i++)
            moved_tile(8 + i, R_rimS0 + i, dx, i >= colored ? 0 : (i == colored - 1 ? pulse : 255));
    }
    if(refresh){ last_color=color; last_speed=speed; last_regen=regen; }
    if (r_card_obj[0] && mp == 0) {
        int s16 = g_disp_spd_x16 > 0 ? g_disp_spd_x16 : (v << 4);
        if (s16 > (dial_max << 4)) s16 = dial_max << 4;
        int top_opa = 0, top_y = -24;
        if (s16 > 608) {
            int dt = s16 - 608;
            top_opa = (dt < 272) ? (dt * 215 / 272) : (215 - (dt - 272) * 40 / 240);
            top_y = -24 + (dt > 320 ? 320 : dt) * 42 / 320;
        }
        int bot_opa = 0, bot_y = -24;
        if (s16 > 848) {
            int db = s16 - 848;
            bot_opa = db * 225 / 272;
            bot_y = -24 + db * 42 / 272;
        }
        uint32_t key = ((uint32_t)color << 24) | ((uint32_t)(top_opa >> 2) << 18) |
                       ((uint32_t)(bot_opa >> 2) << 12) | ((uint32_t)((top_y + 32) & 63) << 6) |
                       (uint32_t)((bot_y + 32) & 63);
        if (key != last_wdg_refract) {
            for (int i = 0; i < 4; i++) {
                int opa = (i & 1) ? bot_opa : top_opa;
                int gy  = (i & 1) ? bot_y : top_y;
                hud_position(wdg_g[i], opa > 0 ? 0 : 500, gy);
                aos_thunk_img_opa(wdg_g[i], (uint32_t)opa);
                n3_lv_set_border(r_card_obj[i], 1, opa > 0 ? lerp_rgb(0x7A90A8u, 0xFF541Eu, opa) : 0x7A90A8u, (uint8_t)(120 + opa / 3));
            }
            last_wdg_refract = key;
        }
    } else if (mp > 0 && last_wdg_refract != 0xFFFFFFFEu) {
        for (int i = 0; i < 4; i++) { hud_hide(wdg_g[i]); aos_thunk_img_opa(wdg_g[i], 0u); }
        last_wdg_refract = 0xFFFFFFFEu;
    }

    moved_tile(22, R_regen, dx, regen ? 255 : 0);
    ring_speed(cover_ring ? -1 : speed, dx);
    moved_tile(26, R_unit0 + regen, dx, cover_ring ? 0 : 255);

    /* TRUE SHARED-ELEMENT HERO GLIDES: Gear, Battery, Charge Bar, SOC, 续航(Range), TCS
     * interpolate pixel-by-pixel from their Home positions into the Music Page Telemetry Dock! */
    uint32_t age = now - g_gear_anim_ms;
    int badge = (speed >= 78 && (color == 2 || color == 3)) ? R_glow0 : R_mode0;
    int b_id = badge + gear;
    tile(27, b_id, mp_lerp(tile_xy_at(b_id)[0], 130 + (tile_xy_at(b_id)[0] - tile_xy_at(R_mode0)[0]) + sb_sh),
                   mp_lerp(tile_xy_at(b_id)[1], 231 + edy + (tile_xy_at(b_id)[1] - tile_xy_at(R_mode0)[1])), badge_id >= 0 ? 0 : 255);
    tile(28, R_battery, mp_lerp(tile_xy_at(R_battery)[0], 184 + sb_sh), mp_lerp(tile_xy_at(R_battery)[1], 236 + edy), 255);
    small_value_xy(29, soc,   mp_lerp(242, 252 + sb_sh), mp_lerp(246, 236 + edy), 0);
    small_value_xy(33, range, mp_lerp(286, 326 + sb_sh), mp_lerp(246, 236 + edy), 1);

    static uint32_t hud_last_min = 0xFFFFFFFFu;
    uint32_t cur_min = (timestamp == 0u || timestamp == 0xFFFFFFFFu) ? 0xFFFFFFFEu : (timestamp / 60u);
    if (!hud_live || cur_min != hud_last_min) {
        char clock[8]; fmt_clock(clock, timestamp);
        for (int i = 0; i < 5; i++) {
            int d = clock[i] == ':' ? 11 : clock[i] == '-' ? 10 : clock[i] - '0';
            tile(37 + i, R_time0 + d, 13 + i * 6 - (i > 2 ? 3 : 0), 6, 255);
        }
        hud_last_min = cur_min;
    }
    int wifi = n3_get_exchanged_data(N3_PROP_WIFI_CONN_STATUS) == 2;
    int bt = n3_get_exchanged_data(N3_PROP_BT_BLE_CONN) == 1;
    static int8_t hud_last_stat = -1;
    int8_t cur_stat = (int8_t)((wifi ? 1 : 0) | (bt ? 2 : 0) | (ready ? 4 : 0));
    if (!hud_live || cur_stat != hud_last_stat) {
        tile(42, R_wifi, 190, 7, wifi ? 255 : 78);
        tile(43, R_bt, 210, 7, bt ? 255 : 78);
        tile(49, R_status0, 229, 9, ready ? 255 : 0);
        hud_last_stat = cur_stat;
    }

    int chg_x = mp_lerp(176, 189 + sb_sh);
    int chg_y = mp_lerp(252, 241 + edy);
    if (soc != hud_level || regen != hud_regen || dx_changed) {
        int width = soc > 0 ? (54 * soc + 50) / 100 : 0;
        if(soc != hud_level) n3_lv_set_size(charge, width ? width : 1, 7);
        if(regen != hud_regen) n3_lv_set_bg_color(charge, regen ? 0x22d3ee : 0xf5f8fc, 255);
        place(charge, width ? chg_x : 500, chg_y);
        hud_level = (int16_t)soc; hud_regen = (int16_t)regen;
    }

    int k = shifted && !g_boot_active ? rim_index(age) : -1;
    for (int i = 0; i < 3; i++) {
        int idx = k - i;
        if (idx >= 0 && !left && !right) moved_tile(44 + i, R_rimE0 + color * 14 + idx, dx, 240 - i * 72);
        else tile(44 + i, -1, 0, 0, 0);
    }
    static uint8_t previous_turns;
    static uint32_t blink_start;
    uint8_t turns = (uint8_t)asuka_get_turn_signal_mask();
    if (turns != previous_turns || !hud_live) blink_start = now;
    previous_turns = turns;
    int base_lamps = lamp_mask < 0 ? 0 : (lamp_mask & 0x0F);
    int bits = base_lamps | ((now - blink_start) % 700u < 350u ? turns << 4 : 0);
    /* Include dock visibility in the cache so unchanged lamps move too. */
    if (mp) bits |= 64;
    if (hud_lamps != bits) {
        static const uint16_t x[6] = {388, 409, 430, 451, 166, 296};
        for (int i = 0; i < 6; i++) if (hud_lamps < 0 || ((hud_lamps ^ bits) & ((1 << i) | 64)))
            place(warning_lamps[i], (bits & (1 << i)) ? x[i] : 500, i < 4 ? (mp ? 4 : 246) : 6);
        hud_lamps = (int16_t)bits;
    }
    if (tcs >= 0) {
        int id = 47 + tcs;
        if (render->hs[id].id == -1) { lv_image_set_src(render->hs[id].img, aos_pfx(tcs ? PATH_TCS_ON : PATH_TCS_OFF)); render->hs[id].id = 999; }
        int tx = mp_lerp(59, 401 + sb_sh), ty = mp_lerp(248, 237 + edy);
        hud_slot_move(&render->hs[id],tx,ty);
    }
    for (int i = 0; i < 2; i++) if (i != tcs) tile(47 + i, -1, 0, 0, 0);

    /* Bottom-left corner weather (stock 1945 protocol: 0x04F89F01 / 0x0500A001 / 0x0508A101). */
    int wth_dirty = update_weather_slot(&g_hud_wth, wth_ico, wth_lbl, now,
                                        mp == 0, !hud_live, 12, 247, 32, 247);

    int meta_was_dirty = (g_meta.dirty != 0u);
    draw_ring_panels(now, alert_busy, speed);
    int was_live = hud_live;
    if (!hud_live) { place(hud, 0, 0); hud_live = 1; }
    int eq_anim = (ring_bar_active || ring_sub == 2) && (ring_sub == 0 || ring_sub == 2) && !ring_menu_open &&
                  (ring_sub == 2 || os39_meta_music_visible()) && g_meta.music.valid && g_meta.music.title[0] &&
                  g_meta.music.play_state == OS39_PLAY_PLAYING;
    return (refresh && v > 0) || !was_live || dx_changed || meta_was_dirty || ring_anim_active || eq_anim || wth_dirty;
}
