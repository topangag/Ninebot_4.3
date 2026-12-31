#pragma once
/* Persistent HUD widgets have one GUI writer. Same-object hits can
 * omit a single axis. On collision both axes are written to LVGL.
 * No framebuffer or decoder memory is borrowed. */
typedef struct { lv_obj_t *obj; int32_t x,y; } HudPosition;
typedef struct {
    int16_t dx, hl_y, sb_w, sb_h, sb_x, sb_opa, sb_row, hl_sh, sb_nc;
    int16_t dot_w, dot_dx, dot_dy, dot_sub, dy, opa;
    int16_t card_x0, card_x1, c0y, c1y, cov_opa, cov_dy, mus_p;
    int16_t sub, mus_spd, edy;
    uint8_t cov_lg, show_cov;
    uint32_t acc0, acc1, cov_gen;
} RingCache;
typedef struct {
    lv_obj_t *lbl[7]; /* 0=nav_road,1=nav_sub,2=mus_title,3=mus_art,4=mus_badge,5=mus_time,6=mus_rng */
    lv_obj_t *timg[4]; /* 0=nav_unit,1=mus_ico,2=mus_spd_u,3=nav_ico */
    lv_obj_t *charge, *hud_shade, *pan_bg, *pan_end;
    lv_obj_t *sb_box, *sb_ref, *sb_hl;
    lv_obj_t *mus_eq, *mus_bar_bg, *mus_bar_fg, *mus_dock, *mus_badge;
    HudSlot hs[50];
    lv_obj_t *tr_bar[TRIP_BUCKET_COUNT], *tr_spd[TRIP_BUCKET_COUNT];
    lv_obj_t *warning_lamps[6], *r_card_obj[6], *r_card_acc[4], *wdg_g[4];
    lv_obj_t *sb_ico[6], *sb_txt[6], *pg_dot[3], *r_dig[10], *pan_meter[4];
    int16_t ring_sb_txt_x[6], ring_sb_txt_opa[6];
    uint8_t sb_ico_state[6], ring_lbl_font_ok[7];
    char digit_src[10];
    char ring_last_road[24], ring_last_nsub[24], ring_last_mtitle[32], ring_last_mart[32];
    char mus_last_time[30], mus_last_badge[14];
    RingCache rc;
    HudPosition positions[64], sizes[16];
} HudRender;
static HudRender *render;

_Static_assert(LV_STYLE_Y==LV_STYLE_X+1 && LV_STYLE_HEIGHT==LV_STYLE_WIDTH+1,
               "1945 LVGL geometry property order");
static __attribute__((noinline)) void hud_pair(lv_obj_t *obj,int x,int y,unsigned prop) {
    if(!obj) return;
    unsigned k=((uintptr_t)obj>>4)^((uintptr_t)obj>>10);
    HudPosition *p=prop==LV_STYLE_X ? &render->positions[k&63u] : &render->sizes[k&15u];
    int cold=p->obj!=obj;
    if(cold || p->x!=x) aos_thunk_style_prop(obj,prop,x,LV_PART_MAIN);
    if(cold || p->y!=y) aos_thunk_style_prop(obj,prop+1,y,LV_PART_MAIN);
    *p=(HudPosition){obj,x,y};
}
static __attribute__((noinline)) void hud_position(lv_obj_t *obj,int x,int y){
    hud_pair(obj,x,y,LV_STYLE_X);
}
static __attribute__((noinline)) void hud_hide(lv_obj_t *obj){
    hud_pair(obj,500,0,LV_STYLE_X);
}
#define hud_position(o, x, y) (__builtin_constant_p(x) && (x) == 500 ? hud_hide(o) : hud_position((o), (x), (y)))
static __attribute__((noinline)) void hud_size(lv_obj_t *obj,int w,int h){
    hud_pair(obj,w,h,LV_STYLE_WIDTH);
}

/* Fixed sprite slots already have coordinates and never evict one another. */
static __attribute__((noinline)) void hud_slot_move(HudSlot *s,int x,int y){
    if(s->x!=x){ aos_thunk_style_prop(s->img,LV_STYLE_X,x,LV_PART_MAIN); s->x=(int16_t)x; }
    if(s->y!=y){ aos_thunk_style_prop(s->img,LV_STYLE_Y,y,LV_PART_MAIN); s->y=(int16_t)y; }
}
