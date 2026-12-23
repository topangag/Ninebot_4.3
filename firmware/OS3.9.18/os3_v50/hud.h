/* OS3.9.1 Ring HUD: Plan A auto-center ring + 4x supersampled sidebar with smooth focus slide +
 * PDF-exact gradient Nav/Music dual cards (24px bold digits + protruding 51x51 cover) +
 * Plan 1 EVA Tactical Neon "This Ride" cards (24px bold digits + neon bars/trend). */
#include "../os2_v35/tiles.h"
typedef struct { lv_obj_t *img; int16_t id,x,y,opa; } HudSlot;
static HudSlot hs[50];
static lv_obj_t *hud, *charge, *warning_lamps[6], *hud_shade;
static int hud_live, hud_level=-1, hud_regen=-1, hud_lamps=-1;

/* OS3.9.1 Ring animation & sidebar/card widgets */
static int ring_anim_p, ring_anim_from, ring_anim_target, ring_anim_active;
static uint32_t ring_anim_start_ms;
static int ring_dx, ring_dx_from, ring_dx_target, ring_last_dx = 999;
static uint32_t ring_dx_start_ms;
static int sb_hl_y = 4, sb_hl_from = 4, sb_hl_target = 4, ring_last_hl_y = -1;
static uint32_t sb_hl_start_ms;
static int ring_last_sb_w = -1, ring_last_sb_row = -1, ring_last_dot_sub = -1, ring_last_dot_dx = 999;

/* r_card_obj: 0=nav, 1=mus, 2=tr1, 3=tr2, 4=tr_div, 5=mus_cov (protruding 51x51) */
static lv_obj_t *r_card_obj[6], *sb_box, *sb_ref, *sb_hl, *sb_ico[5], *sb_txt[5], *pg_dot[2];
static lv_obj_t *wdg_g[4]; /* Independent spatial-tracked 256-level real-time optical hotspots */
static lv_obj_t *nav_ico, *nav_unit_img, *nav_road_lbl, *nav_sub_lbl;
static lv_obj_t *mus_ico, *mus_eq, *mus_title_lbl, *mus_art_lbl, *mus_bar_bg, *mus_bar_fg;
static lv_obj_t *r_dig[10]; /* 0..4 top card (Nav dist or Tr1 Wh/km), 5..9 bottom Tr2 km/h */
static lv_obj_t *tr_bar[TRIP_BUCKET_COUNT], *tr_spd[TRIP_BUCKET_COUNT];
static uint8_t sb_ico_state[5], nav_ico_cur, eq_frame_cur = 99u, wdg_glw_col = 99u;
static uint8_t ring_lbl_font_ok[4], ring_last_show_cov = 99u;
static uint32_t ring_last_cov_gen = 0xFFFFFFFFu;
static char ring_last_road[32], ring_last_nsub[32], ring_last_mtitle[32], ring_last_mart[24];
static uint32_t last_wdg_refract = 0xFFFFFFFFu;
static LvImgDsc g_cov_dsc = {
    0x00001219u,
    OS39_COVER_W, OS39_COVER_H, OS39_COVER_W * 2u, 0u,
    OS39_COVER_BYTES,
    g_meta.cover_rgb565,
    NULL
};

static __attribute__((noinline)) lv_obj_t *make_cjk_lbl(lv_obj_t *p, int x, int y, int w, int h, uint32_t rgb, int sz12, uint8_t *bound) {
    lv_obj_t *l = lv_label_create(p);
    if (!l) return NULL;
    n3_lv_set_pad_all(l, 0);
    n3_lv_set_pos(l, x, y);
    n3_lv_set_size(l, w, h);
    n3_lv_set_text_color(l, rgb);
    const void *fp = sz12 ? N3_MISANS_12_PTR : N3_MISANS_10_PTR;
    if (!fp) fp = sz12 ? N3_MISANS_10_PTR : N3_MISANS_12_PTR;
    if (fp) {
        lv_obj_set_local_style_prop(l, LV_STYLE_TEXT_FONT, (uint32_t)(uintptr_t)fp, LV_PART_MAIN);
        if (bound) *bound = 1u;
    } else if (bound) *bound = 0u;
    lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    lv_label_set_text(l, "");
    return l;
}

static __attribute__((noinline)) void set_cjk_lbl(lv_obj_t *l, char *cache, unsigned cap, const char *s, uint8_t *bound, int sz12) {
    if (!l || !s) return;
    if (bound && !*bound) {
        const void *fp = sz12 ? N3_MISANS_12_PTR : N3_MISANS_10_PTR;
        if (!fp) fp = sz12 ? N3_MISANS_10_PTR : N3_MISANS_12_PTR;
        if (fp) {
            lv_obj_set_local_style_prop(l, LV_STYLE_TEXT_FONT, (uint32_t)(uintptr_t)fp, LV_PART_MAIN);
            *bound = 1u;
        }
    }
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
    static char p[] = PFX "r_ico0.png";
    p[24] = t3[0]; p[25] = t3[1]; p[26] = t3[2]; p[27] = (char)('0' + idx);
    return p;
}

static __attribute__((noinline)) const char *ring_dig_path(char ch) {
    static char p[] = PFX "r_d0.png";
    p[25] = (ch == '.') ? 'd' : ((ch == '-') ? 'm' : ch);
    return p;
}

static __attribute__((noinline)) void draw_big_digits(int base_slot, int x, int y, const char *s, int *out_end_x) {
    int cx = x;
    for (int i = 0; i < 5; i++) {
        lv_obj_t *o = r_dig[base_slot + i];
        if (!o) continue;
        char c = s ? s[i] : '\0';
        if (c && ((c >= '0' && c <= '9') || c == '.' || c == '-')) {
            lv_image_set_src(o, ring_dig_path(c));
            place(o, cx, y);
            cx += (c == '.') ? 7 : ((c == '-') ? 10 : 13);
        } else {
            place(o, 500, 0);
            s = NULL;
        }
    }
    if (out_end_x) *out_end_x = cx;
}

static __attribute__((noinline)) void hide_ring_cards(void) {
    for (int i = 0; i < 6; i++) if (r_card_obj[i]) place(r_card_obj[i], 500, 0);
}

static __attribute__((noinline)) void ring_anim_reset(void) {
    ring_anim_p = ring_anim_from = ring_anim_target = ring_anim_active = 0;
    ring_dx = ring_dx_from = ring_dx_target = 0;
    ring_last_dx = 999;
    sb_hl_y = sb_hl_from = sb_hl_target = 4;
    ring_last_hl_y = -1;
}

static __attribute__((noinline)) int ease_step(int cur, int from, int tgt, uint32_t now, uint32_t t0, uint32_t dur, int *busy) {
    if (!dur || cur == tgt) return tgt;
    uint32_t el = now - t0;
    if (el >= dur) return tgt;
    *busy = 1;
    int u = (int)((el * 256u) / dur);
    int eq = (u * (512 - u) + 128) >> 8; /* crisp ease-out-quad, zero slow tail */
    return from + (((tgt - from) * eq) >> 8);
}

static __attribute__((noinline)) void ring_anim_tick(uint32_t now) {
    int busy = 0;
    /* OS3.9.4 crisp automotive pacing: 220/120/0 ms panel slide, 180/100/0 ms focus slide */
    uint32_t dur = (profile.opt[OPT_ANIM_FAST] == 2u) ? 0u :
                   (profile.opt[OPT_ANIM_FAST] == 1u ? 120u : 220u);
    uint32_t hdur = (profile.opt[OPT_ANIM_FAST] == 2u) ? 0u :
                    (profile.opt[OPT_ANIM_FAST] == 1u ? 100u : 180u);

    int pt = (ring_bar_active && ring_menu_open) ? 256 : 0;
    if (pt != ring_anim_target) { ring_anim_from = ring_anim_p; ring_anim_target = pt; ring_anim_start_ms = now; }
    ring_anim_p = ease_step(ring_anim_p, ring_anim_from, pt, now, ring_anim_start_ms, dur, &busy);

    int has_right = (ring_sub == 1 && g_os39_feat.trip_cards) ||
                    (ring_sub == 0 && g_os39_feat.meta_cards && (os39_meta_nav_visible() || os39_meta_music_visible()));
    int dt = !ring_bar_active ? 0 : (ring_menu_open ? 64 : (has_right ? -68 : 0));
    if (dt != ring_dx_target) { ring_dx_from = ring_dx; ring_dx_target = dt; ring_dx_start_ms = now; }
    ring_dx = ease_step(ring_dx, ring_dx_from, dt, now, ring_dx_start_ms, dur, &busy);

    int active_row = ring_menu_open ? ring_menu_cursor : (ring_sub ? 3 : 0);
    int ht = 4 + active_row * 40;
    if (ht != sb_hl_target) { sb_hl_from = sb_hl_y; sb_hl_target = ht; sb_hl_start_ms = now; }
    sb_hl_y = ease_step(sb_hl_y, sb_hl_from, ht, now, sb_hl_start_ms, hdur, &busy);

    ring_anim_active = busy;
}

static __attribute__((noinline)) void fmt_dec1(char *out, int32_t val10) {
    char *p = out;
    if (val10 < 0) { *p++ = '-'; val10 = -val10; }
    int32_t ip = val10 / 10;
    if (ip >= 100) *p++ = (char)('0' + (ip / 100) % 10);
    if (ip >= 10)  *p++ = (char)('0' + (ip / 10) % 10);
    *p++ = (char)('0' + (ip % 10));
    *p++ = '.';
    *p++ = (char)('0' + (val10 % 10));
    *p = '\0';
}

static __attribute__((noinline)) char *append_uint(char *p, uint32_t v) {
    if (v >= 1000u) *p++ = (char)('0' + (v / 1000u) % 10u);
    if (v >= 100u)  *p++ = (char)('0' + (v / 100u) % 10u);
    if (v >= 10u)   *p++ = (char)('0' + (v / 10u) % 10u);
    *p++ = (char)('0' + (v % 10u));
    return p;
}

static __attribute__((noinline)) lv_obj_t *r_bar(lv_obj_t *p, int x, int y, int w, int h, uint32_t bg, int rad) {
    return make_box(p, x, y, w, h, bg, 230u, rad, 0, 0, 0);
}

static __attribute__((noinline)) int prepare_hud(void) {
    if(!hud) return 0;
    if(!hud_shade && !(hud_shade=make_box(hud,155,78,170,96,0u,48u,48,0,0,0))) return 0;
    for(int i=0;i<50;i++) if(!hs[i].img){
        if(!(hs[i].img=make_img(hud,500,0,NULL))) return 0;
        hs[i].id=-1; hs[i].x=500; hs[i].opa=255;
    }
    if(!charge && !(charge=r_bar(hud,500,0,1,7,0xf5f8fc,1))) return 0;
    for(int i=0;i<6;i++) if(!warning_lamps[i]){
        static char sp[] = PFX "small0.png";
        sp[27] = (char)('0' + i);
        if(!(warning_lamps[i]=make_img(hud,500,0,sp))) return 0;
    }
    for(int i=0;i<2;i++) if(!pg_dot[i] && !(pg_dot[i]=r_bar(hud,500,216,4,4,0xFFFFFFu,2))) return 0;
    if(!sb_box){
        /* Real-time LVGL Liquid Glass sidebar + clean single-border liquid droplet pill */
        sb_box=make_box(hud,500,29,34,206,0x101620u,145u,15,1,0x9EB4CCu,125u);
        if(!sb_box || !(sb_ref=make_img(sb_box,6,17,ring_p3("glw",0)))) return 0;
        lv_obj_set_local_style_prop(sb_ref, AOS_STYLE_IMAGE_OPA, 120u, LV_PART_MAIN);
        if(!(sb_hl=make_box(sb_box,3,4,28,32,0xC8D8ECu,54u,15,1,0xF0F6FFu,165u))) return 0;
        for(int i=0;i<5;i++){
            sb_ico[i]=make_img(sb_box,7,10+i*40,ring_p3("ico",i));
            sb_txt[i]=make_img(sb_box,500,8+i*40,ring_p3("txt",i));
            if(!sb_ico[i] || !sb_txt[i]) return 0;
            sb_ico_state[i]=0u;
        }
    }
    if(!r_card_obj[0]){
        /* Real-time LVGL Liquid Glass widgets: neutral smoked glass at low speed,
         * continuous 256-level IMAGE_RECOLOR optical refraction on left edge ONLY at high speed! */
        static const uint32_t top_acc[4]={0x22E6B4u,0xFFAB88u,0x00F0B5u,0x52BBFFu};
        for(int i=0;i<4;i++){
            if(!(r_card_obj[i]=make_box(hud,500,(i&1)?146:34,138,83,0x0E151Eu,154u,12,1,0x7A90A8u,120u))) return 0;
            if(!make_box(r_card_obj[i],48,1,42,2,top_acc[i],235u,1,0,0u,0u)) return 0;
            if(!(wdg_g[i]=make_img(r_card_obj[i],500,2,ring_p3("glw",3)))) return 0;
            lv_obj_set_local_style_prop(wdg_g[i], AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN);
        }
        if(!make_box(r_card_obj[0],10,59,118,1,0xFFFFFFu,42u,0,0,0u,0u)) return 0;
        if(!make_box(r_card_obj[2],9,68,120,1,0x32E892u,72u,0,0,0u,0u)) return 0;
        if(!make_box(r_card_obj[3],9,74,120,1,0x52BBFFu,72u,0,0,0u,0u)) return 0;
        if(!(r_card_obj[4]=make_img(hud,500,122,PFX "r_tr_div.png"))) return 0;
        if(!(r_card_obj[5]=make_img(hud,500,136,PFX "r_cov_def.png"))) return 0;
        n3_lv_set_size(r_card_obj[5],51,51);
        static const struct { uint8_t p, x, y; const char *s; } tl[4] = {
            {2, 8, 5, PFX "r_tr_c1.png"}, {2, 88, 5, PFX "r_tr_u1.png"},
            {3, 8, 5, PFX "r_tr_c2.png"}, {3, 98, 5, PFX "r_tr_u2.png"},
        };
        for(int i=0;i<4;i++) if(!make_img(r_card_obj[tl[i].p],tl[i].x,tl[i].y,tl[i].s)) return 0;

        /* Nav children (42x42 larger arrow + native MiSans CJK UTF-8 labels) */
        nav_ico=make_img(r_card_obj[0],4,5,ring_p3("nav",1));
        nav_unit_img=make_img(r_card_obj[0],500,16,PFX "r_um.png");
        nav_road_lbl=make_cjk_lbl(r_card_obj[0],50,38,82,17,0xE8FFF9u,1,&ring_lbl_font_ok[0]);
        nav_sub_lbl=make_cjk_lbl(r_card_obj[0],9,63,120,15,0xA8E6D8u,0,&ring_lbl_font_ok[1]);
        nav_ico_cur=1u;

        /* Music children (4-frame animated equalizer + native MiSans CJK UTF-8 labels) */
        mus_ico=make_img(r_card_obj[1],10,14,PFX "r_mus.png");
        mus_eq=make_img(r_card_obj[1],10,56,ring_p3("eqf",0));
        eq_frame_cur=0u;
        mus_title_lbl=make_cjk_lbl(r_card_obj[1],50,12,82,17,0xFFF4ECu,1,&ring_lbl_font_ok[2]);
        mus_art_lbl=make_cjk_lbl(r_card_obj[1],50,32,82,15,0xD4B8C0u,0,&ring_lbl_font_ok[3]);
        mus_bar_bg=r_bar(r_card_obj[1],50,62,78,4,0x58404Au,2);
        mus_bar_fg=r_bar(r_card_obj[1],50,62,1,4,0xFFAB88u,2);

        /* Shared 24px bold digit slots: 0..4 on top card (re-parented? no, attach directly to hud so they work on BOTH Nav & Tr1!) */
        for(int i=0;i<10;i++) if(!(r_dig[i]=make_img(hud,500,0,NULL))) return 0;
        if(!nav_ico||!nav_unit_img||!nav_road_lbl||!nav_sub_lbl||!mus_ico||!mus_eq||!mus_title_lbl||!mus_art_lbl||!mus_bar_bg||!mus_bar_fg) return 0;

        for(unsigned i=0;i<TRIP_BUCKET_COUNT;i++){
            tr_bar[i]=r_bar(r_card_obj[2],500,60,5,2,0x32E892u,1);
            tr_spd[i]=r_bar(r_card_obj[3],500,66,5,4,0x52BBFFu,2);
            if(!tr_bar[i] || !tr_spd[i]) return 0;
        }
    }
    return 1;
}

static void hide_hud(void){
    if(!hud_live)return;
    place(hud,500,0);
    hud_live=0;
    for(int i=0;i<50;i++)if(hs[i].id>=0){
        lv_image_set_src(hs[i].img,NULL);
        hs[i].id=-1;
    }
    for(int i=0;i<6;i++)place(warning_lamps[i],500,0);
    if(sb_box) place(sb_box,500,29);
    hide_ring_cards();
    for(int i=0;i<10;i++) if(r_dig[i]) place(r_dig[i],500,0);
    ring_dx = 0;
    ring_last_sb_w=-1; ring_last_sb_row=-1; ring_last_hl_y=-1; ring_last_dx=999;
    ring_last_dot_sub=-1; ring_last_dot_dx=999;
    ring_last_show_cov=99u; eq_frame_cur=99u; ring_last_cov_gen=0xFFFFFFFFu;
    hud_lamps=-1;
}

static void tile(int n,int id,int x,int y,int opa){
    HudSlot *s=&hs[n];
    if(id<0 || !opa){
        if(s->x!=500){place(s->img,500,0);s->x=500;s->y=0;}
        return;
    }
    if(id!=s->id){
        const void *old=lv_image_get_src(s->img);
        if(old)lv_image_cache_drop(old);
        lv_image_set_src(s->img,tile_path(id));
        s->id=id;
    }
    if(x!=s->x || y!=s->y){ place(s->img,x,y);s->x=x;s->y=y; }
    if(opa!=s->opa){
        lv_obj_set_local_style_prop(s->img,AOS_STYLE_IMAGE_OPA,opa,LV_PART_MAIN);
        s->opa=opa;
    }
}
static void fixed_tile(int n,int id,int opa){tile(n,id,tile_xy[id][0],tile_xy[id][1],opa);}
static void moved_tile(int n,int id,int dx,int opa){tile(n,id,tile_xy[id][0]+dx,tile_xy[id][1],opa);}
static void small_value(int n,int v,int x,int suffix){
    int count=v>=100?3:(v<0||v>=10?2:1);
    int div=count==3?100:count==2?10:1;
    for(int i=0;i<3;i++){
        int d=v<0?10:v/div%10;
        tile(n+i,R_num0+d,x-1,246,i<count?255:0);
        if(i<count)x+=d==10?5:8;
        if(div>1) div/=10;
    }
    tile(n+3,R_suffix0+suffix,x+(suffix?2:0),246,255);
}
static void ring_speed(int spd, int dx){
    int count=spd<0?0:spd>=100?3:spd>=10?2:1;
    int idx=count==3?10:0, w=0, d[3]={0};
    for(int i=count-1;i>=0;i--){d[i]=idx+spd%10;spd/=10;w+=advances[d[i]];}
    int left=240+dx-w/2;
    for(int i=0;i<3;i++){
        int a=advances[d[i]];
        tile(23+i,R_speed780+d[i],left+a/2-39,85,i<count?255:0);
        left+=a;
    }
}

static __attribute__((noinline)) void draw_ring_panels(uint32_t now, int alert_busy) {
    static uint32_t last_trip_draw_ms;
    static int last_sub = -1, last_card_x = -1;
    if (!ring_bar_active) {
        place(sb_box, 500, 29);
        place(pg_dot[0], 500, 216); place(pg_dot[1], 500, 216);
        hide_ring_cards();
        for (int i = 0; i < 10; i++) place(r_dig[i], 500, 0);
        ring_last_sb_w = -1; last_sub = -1; last_card_x = -1; ring_last_dot_sub = -1; ring_last_dot_dx = 999;
        return;
    }

    if (ring_sub != ring_last_dot_sub || ring_dx != ring_last_dot_dx) {
        int d0_w = ring_sub ? 4 : 12;
        for (int i = 0; i < 2; i++) {
            int active = (i == ring_sub);
            n3_lv_set_size(pg_dot[i], active ? 12 : 4, 4);
            n3_lv_set_bg_color(pg_dot[i], active ? 0xFFFFFFu : 0x6A7A8Cu, 220u);
            place(pg_dot[i], 230 + ring_dx + (i ? (d0_w + 5) : 0), 216);
        }
        ring_last_dot_sub = ring_sub;
        ring_last_dot_dx = ring_dx;
    }

    int bar_w = 34 + ((118 * ring_anim_p) >> 8);
    int active_row = ring_menu_open ? ring_menu_cursor : (ring_sub ? 3 : 0);
    if (bar_w != ring_last_sb_w || active_row != ring_last_sb_row || sb_hl_y != ring_last_hl_y) {
        place(sb_box, 4, 29);
        n3_lv_set_size(sb_box, bar_w, 206);
        place(sb_ref, bar_w - 28, 17);
        int pw = bar_w - 6;
        place(sb_hl, 3, sb_hl_y);
        n3_lv_set_size(sb_hl, pw, 32);
        int ix = 7 + ((6 * ring_anim_p) >> 8);
        int txt_opa = (ring_anim_p <= 96) ? 0 : ((ring_anim_p >= 224) ? 255 : (ring_anim_p - 96) * 2);
        for (int i = 0; i < 5; i++) {
            uint8_t on = (i == active_row) ? 1u : 0u;
            if (sb_ico_state[i] != on) {
                lv_image_set_src(sb_ico[i], ring_p3(on ? "ica" : "ico", i));
                sb_ico_state[i] = on;
            }
            place(sb_ico[i], ix, 10 + i * 40);
            place(sb_txt[i], txt_opa > 0 ? 43 : 500, 8 + i * 40);
            if (txt_opa > 0) lv_obj_set_local_style_prop(sb_txt[i], AOS_STYLE_IMAGE_OPA, (uint32_t)txt_opa, LV_PART_MAIN);
        }
        ring_last_sb_w = bar_w;
        ring_last_sb_row = active_row;
        ring_last_hl_y = sb_hl_y;
    }

    int card_x = 319 + ((184 * ring_anim_p) >> 8);
    if (alert_busy || card_x >= 480) {
        hide_ring_cards();
        for (int i = 0; i < 10; i++) place(r_dig[i], 500, 0);
        last_card_x = -1;
        return;
    }
    int cx_changed = (card_x != last_card_x);
    last_card_x = card_x;

    if (ring_sub == 1 && g_os39_feat.trip_cards) {
        place(r_card_obj[0], 500, 34); place(r_card_obj[1], 500, 146); place(r_card_obj[5], 500, 136);
        place(r_card_obj[2], card_x, 34); place(r_card_obj[3], card_x, 146); place(r_card_obj[4], card_x, 122);
        if (last_sub != 1 || cx_changed || (now - last_trip_draw_ms) >= 500u) {
            last_trip_draw_ms = now;
            char b1[8], b2[8];
            int32_t v = 0;
            if (trip_net_wh_per_km10(&v)) fmt_dec1(b1, v); else { b1[0]=b1[1]=b1[3]='-'; b1[2]='.'; b1[4]=0; }
            if (trip_elapsed_avg_speed01(&v)) fmt_dec1(b2, v); else { b2[0]=b2[1]=b2[3]='-'; b2[2]='.'; b2[4]=0; }
            draw_big_digits(0, card_x + 10, 56, b1, NULL);
            draw_big_digits(5, card_x + 10, 168, b2, NULL);

            unsigned cnt = g_trip.bucket_count;
            unsigned start = (cnt == TRIP_BUCKET_COUNT) ? g_trip.bucket_head : 0u;
            for (unsigned i = 0; i < TRIP_BUCKET_COUNT; i++) {
                int bx = 10 + (int)i * 7;
                const TripBucket *b = (i < cnt) ? &g_trip.buckets[(start + i) % TRIP_BUCKET_COUNT] : NULL;
                if (b && (b->valid & 2u)) {
                    int32_t wv = b->wh_km10;
                    int h = (wv >= 0 ? wv : -wv) * 18 / 400;
                    if (h < 3) h = 3;
                    if (h > 19) h = 19;
                    n3_lv_set_size(tr_bar[i], 5, h);
                    n3_lv_set_bg_color(tr_bar[i], wv >= 0 ? 0x32E892u : 0x22D3EEu, 240u);
                    place(tr_bar[i], bx, wv >= 0 ? (68 - h) : 69);
                } else place(tr_bar[i], 500, 60);
                if (b && (b->valid & 1u) && b->avg_spd01 >= 0) {
                    int h = b->avg_spd01 * 22 / 500;
                    if (h < 3) h = 3;
                    if (h > 22) h = 22;
                    n3_lv_set_size(tr_spd[i], 5, h);
                    n3_lv_set_bg_color(tr_spd[i], (i + 1u == cnt) ? 0xE6F6FFu : 0x52BBFFu, (i + 1u == cnt) ? 255u : 210u);
                    place(tr_spd[i], bx, 74 - h);
                } else place(tr_spd[i], 500, 66);
            }
        }
        last_sub = 1;
    } else {
        place(r_card_obj[2], 500, 34); place(r_card_obj[3], 500, 146); place(r_card_obj[4], 500, 122);
        for (int i = 5; i < 10; i++) place(r_dig[i], 500, 0);
        int show_nav = g_os39_feat.meta_cards && os39_meta_nav_visible();
        int show_mus = g_os39_feat.meta_cards && os39_meta_music_visible();
        /* OS3.9.18 (v50): Live 51x51 RGB565 cover from iAP2 FileTransfer with automatic r_cov_def.png fallback */
        int show_cov = show_mus && g_os39_feat.cover_art;
        uint32_t cov_sig = (g_meta.music.has_cover && g_meta.music.cover_track_id == g_meta.music.track_id)
                           ? (g_meta.cover_gen | 0x80000000u) : 0u;
        place(r_card_obj[0], show_nav ? card_x : 500, 34);
        place(r_card_obj[1], show_mus ? card_x : 500, 146);
        if (show_cov && (ring_last_show_cov != 1u || last_sub != 0 || cx_changed || ring_last_cov_gen != cov_sig)) {
            const void *cov_src = (cov_sig != 0u) ? (const void *)&g_cov_dsc : (const void *)(PFX "r_cov_def.png");
            n3_lv_set_size(r_card_obj[5], 51, 51);
            lv_image_set_src(r_card_obj[5], cov_src);
            lv_obj_set_local_style_prop(r_card_obj[5], AOS_STYLE_IMAGE_OPA, 255u, LV_PART_MAIN);
            lv_obj_invalidate(r_card_obj[5]);
            ring_last_cov_gen = cov_sig;
        }
        place(r_card_obj[5], show_cov ? (card_x - 8) : 500, 136);
        if (!show_nav) { for (int i = 0; i < 5; i++) place(r_dig[i], 500, 0); }
        if ((g_meta.dirty || last_sub != 0 || cx_changed) && (show_nav || show_mus)) {
            if (show_nav) {
                uint8_t d = g_meta.nav.dir;
                if (d >= 1u && d <= OS39_NAV_DIR_MAX && d != nav_ico_cur) {
                    lv_image_set_src(nav_ico, ring_p3("nav", d));
                    nav_ico_cur = d;
                }
                char dbuf[8];
                uint32_t m = g_meta.nav.next_dist_m;
                int is_km = (m != OS39_META_DIST_NONE && m >= 1000u);
                if (m == OS39_META_DIST_NONE) { dbuf[0]=dbuf[1]='-'; dbuf[2]=0; }
                else if (is_km) fmt_dec1(dbuf, (int32_t)((m + 50u) / 100u));
                else { char *q = append_uint(dbuf, m); *q = 0; }
                int end_x = card_x + 52;
                draw_big_digits(0, card_x + 50, 41, dbuf, &end_x);
                lv_image_set_src(nav_unit_img, is_km ? PFX "r_uk.png" : PFX "r_um.png");
                place(nav_unit_img, (m == OS39_META_DIST_NONE) ? 500 : (end_x - card_x + 3), 15);
                set_cjk_lbl(nav_road_lbl, ring_last_road, sizeof(ring_last_road),
                            g_meta.nav.road[0] ? g_meta.nav.road : "--", &ring_lbl_font_ok[0], 1);
                /* Bottom row: remaining time · total remaining distance */
                char sbuf[32]; char *sp = sbuf;
                if (g_meta.nav.rem_time_s != OS39_META_DIST_NONE) {
                    uint32_t mins = (g_meta.nav.rem_time_s + 30u) / 60u;
                    if (mins == 0u) mins = 1u;
                    sp = append_uint(sp, mins);
                    *sp++='\xE5'; *sp++='\x88'; *sp++='\x86'; /* 分 */
                } else { *sp++='-'; *sp++='-'; }
                *sp++=' '; *sp++='\xC2'; *sp++='\xB7'; *sp++=' '; /* · */
                if (g_meta.nav.rem_dist_m != OS39_META_DIST_NONE) {
                    if (g_meta.nav.rem_dist_m >= 1000u) {
                        fmt_dec1(sp, (int32_t)((g_meta.nav.rem_dist_m + 50u) / 100u));
                        while (*sp) sp++;
                        *sp++='k'; *sp++='m';
                    } else {
                        sp = append_uint(sp, g_meta.nav.rem_dist_m);
                        *sp++='m';
                    }
                } else { *sp++='-'; *sp++='-'; }
                *sp = '\0';
                set_cjk_lbl(nav_sub_lbl, ring_last_nsub, sizeof(ring_last_nsub), sbuf, &ring_lbl_font_ok[1], 0);
            }
            if (show_mus) {
                int tx = show_cov ? 50 : 28;
                int bx = show_cov ? 50 : 10;
                int bw = show_cov ? 78 : 118;
                if (ring_last_show_cov != (uint8_t)show_cov) {
                    place(mus_ico, show_cov ? 500 : 10, 14);
                    place(mus_eq, show_cov ? 10 : 500, 56);
                    place(mus_title_lbl, tx, 12);
                    n3_lv_set_size(mus_title_lbl, show_cov ? 82 : 104, 17);
                    place(mus_art_lbl, show_cov ? 50 : 10, 32);
                    n3_lv_set_size(mus_art_lbl, show_cov ? 82 : 118, 15);
                    ring_last_show_cov = (uint8_t)show_cov;
                }
                set_cjk_lbl(mus_title_lbl, ring_last_mtitle, sizeof(ring_last_mtitle),
                            g_meta.music.title[0] ? g_meta.music.title : "--", &ring_lbl_font_ok[2], 1);
                set_cjk_lbl(mus_art_lbl, ring_last_mart, sizeof(ring_last_mart),
                            g_meta.music.artist[0] ? g_meta.music.artist : "", &ring_lbl_font_ok[3], 0);
                int has_p = g_meta.music.has_duration && g_meta.music.dur_s > 0u;
                place(mus_bar_bg, has_p ? bx : 500, 62);
                place(mus_bar_fg, has_p ? bx : 500, 62);
                if (has_p) {
                    n3_lv_set_size(mus_bar_bg, bw, 4);
                    int pw = (int)((uint32_t)g_meta.music.pos_s * (uint32_t)bw / (uint32_t)g_meta.music.dur_s);
                    n3_lv_set_size(mus_bar_fg, pw < 1 ? 1 : (pw > bw ? bw : pw), 4);
                }
            }
        }
        if (show_mus && show_cov) {
            uint8_t ef = (g_meta.music.play_state == OS39_PLAY_PLAYING) ? (uint8_t)((now / 180u) & 3u) : 0u;
            if (ef != eq_frame_cur) {
                lv_image_set_src(mus_eq, ring_p3("eqf", ef));
                eq_frame_cur = ef;
            }
        }
        g_meta.dirty = 0u;
        last_sub = 0;
    }
}

static __attribute__((noinline)) int draw_hud(uint32_t now,int gear,int speed,int soc,int range,uint32_t timestamp,
                     int regen,int left,int right,int tcs,int shifted,int ready,int alert_busy){
    static const int mode[]={0,0,3,3,1,2,0};
    int color=mode[gear];
    int dx = ring_dx;
    int dx_changed = (dx != ring_last_dx);
    if (dx_changed) {
        place(hud_shade, 155 + dx, 78);
        ring_last_dx = dx;
    }
    enum { dial_max=70, silver_end=dial_max*54, color_span=dial_max*46 };
    int v=speed<0?0:speed>dial_max?dial_max:speed;
    static int last_speed=-1,last_color=-1,last_regen=-1;
    int immediate=!hud_live || dx_changed || last_color!=color || last_regen!=regen ||
        ((speed<=0)!=(last_speed<=0)) || (v==dial_max && last_speed<dial_max);
    int refresh=ring_due(now,immediate) && (v>0 || immediate);
    if(refresh){
        int silver=(v*100*8+silver_end/2)/silver_end;
        if(v && !silver)silver=1;
        int colored=v*100<=silver_end?0:((v*100-silver_end)*14+color_span/2)/color_span;
        if(v<dial_max && colored==14) colored=13;
        int pulse=175+(int)wave_smooth_255((now%1600u)*256u/1600u)*80/255;
        for(int i=0;i<8;i++)
            moved_tile(i,R_silver0+i,dx,i>=silver?0:(!colored && i==silver-1?pulse:255));
        for(int i=0;i<14;i++)
            moved_tile(8+i,R_rimE0+color*14+i,dx,i>=colored?0:(i==colored-1?pulse:255));
        last_color=color;last_speed=speed;last_regen=regen;
    }
    /* Real-time spatial optical refraction for Top (y=34..117) vs Bottom (y=146..229) right widgets:
     * Driven continuously by smooth 1/16 km/h speed (g_disp_spd_x16) so top & bottom cards react
     * independently and their left-edge light hotspots physically sweep downward with the ring arc! */
    if (r_card_obj[0]) {
        static const uint32_t ring_rgb[4]={0xDCE8F8u,0xFF9E2Cu,0xFF2A24u,0xFF223Au};
        int s16 = g_disp_spd_x16 > 0 ? g_disp_spd_x16 : (v << 4);
        if (s16 > (dial_max << 4)) s16 = dial_max << 4;
        /* Top card (adjacent to 38..58 km/h -> s16 = 608..928) */
        int top_opa = 0, top_y = -24;
        if (s16 > 608) {
            int dt = s16 - 608; /* 0..512 */
            top_opa = (dt < 272) ? (dt * 215 / 272) : (215 - (dt - 272) * 40 / 240);
            top_y = -24 + (dt > 320 ? 320 : dt) * 42 / 320; /* sweeps -24 -> +18 along top card */
        }
        /* Bottom card (adjacent to 53..70 km/h -> s16 = 848..1120): ZERO glow below 53 km/h! */
        int bot_opa = 0, bot_y = -24;
        if (s16 > 848) {
            int db = s16 - 848; /* 0..272 */
            bot_opa = db * 225 / 272;
            bot_y = -24 + db * 42 / 272; /* sweeps -24 -> +18 along bottom card */
        }
        uint32_t key = ((uint32_t)color << 24) | ((uint32_t)(top_opa >> 2) << 18) |
                       ((uint32_t)(bot_opa >> 2) << 12) | ((uint32_t)((top_y + 32) & 63) << 6) |
                       (uint32_t)((bot_y + 32) & 63);
        if (key != last_wdg_refract) {
            uint32_t rc = ring_rgb[color];
            uint8_t gi = (uint8_t)(color == 0 ? 1 : (color == 1 ? 2 : 3));
            for (int i = 0; i < 4; i++) {
                int is_bot = (i & 1);
                int opa = is_bot ? bot_opa : top_opa;
                int gy  = is_bot ? bot_y : top_y;
                if (opa > 0 && wdg_glw_col != gi) lv_image_set_src(wdg_g[i], ring_p3("glw", gi));
                place(wdg_g[i], opa > 0 ? 0 : 500, gy);
                lv_obj_set_local_style_prop(wdg_g[i], AOS_STYLE_IMAGE_OPA, (uint32_t)opa, LV_PART_MAIN);
                uint32_t bd = opa > 0 ? lerp_rgb(0x7A90A8u, rc, opa) : 0x7A90A8u;
                n3_lv_set_border(r_card_obj[i], 1, bd, (uint8_t)(120 + opa / 3));
            }
            if (top_opa > 0 || bot_opa > 0) wdg_glw_col = gi;
            last_wdg_refract = key;
        }
    }
    moved_tile(22,R_regen,dx,regen?255:0);
    ring_speed(cover_ring?-1:speed, dx);
    moved_tile(26,R_unit0+regen,dx,cover_ring?0:255);
    uint32_t age=now-g_gear_anim_ms;
    int badge=(speed>=78 && (color==2 || color==3))?R_glow0:R_mode0;
    fixed_tile(27,badge+gear,badge_id>=0?0:255);
    fixed_tile(28,R_battery,255);
    small_value(29,soc,242,0); small_value(33,range,286,1);
    char clock[8];fmt_clock(clock,timestamp);
    for(int i=0;i<5;i++){
        int d=clock[i]==':'?11:clock[i]=='-'?10:clock[i]-'0';
        tile(37+i,R_time0+d,13+i*6-(i>2?3:0),6,255);
    }
    int wifi=n3_get_exchanged_data(N3_PROP_WIFI_CONN_STATUS)==2;
    int bt=n3_get_exchanged_data(N3_PROP_BT_BLE_CONN)==1;
    tile(42,R_wifi,190,7,wifi?255:78);
    tile(43,R_bt,210,7,bt?255:78);

    tile(49,R_status0,229,9,ready?255:0);
    if(soc!=hud_level || regen!=hud_regen){
        int width=soc>0?(54*soc+50)/100:0;
        n3_lv_set_size(charge,width?width:1,7);
        n3_lv_set_bg_color(charge,regen?0x22d3ee:0xf5f8fc,255);
        place(charge,width?176:500,252);
        hud_level=soc;hud_regen=regen;
    }
    int k=shifted && !g_boot_active?rim_index(age):-1;
    for(int i=0;i<3;i++){
        int idx=k-i;
        if(idx>=0 && !left && !right) moved_tile(44+i,R_rimE0+color*14+idx,dx,240-i*72);
        else tile(44+i,-1,0,0,0);
    }
    static int previous_turns;
    static uint32_t blink_start;
    int turns = (int)asuka_get_turn_signal_mask();
    if(turns!=previous_turns || !hud_live) blink_start=now;
    previous_turns=turns;
    int base_lamps = lamp_mask < 0 ? 0 : (lamp_mask & 0x0F);
    int bits = base_lamps | ((now-blink_start)%700u<350u ? turns<<4 : 0);
    if(hud_lamps!=bits){
        static const int x[6]={388,409,430,451,166,296};
        for(int i=0;i<6;i++)if(hud_lamps<0 || ((hud_lamps^bits)&(1<<i)))
            place(warning_lamps[i],(bits&(1<<i))?x[i]:500,i<4?246:6);
        hud_lamps=bits;
    }
    if(tcs>=0){
        int id=47+tcs;
        if(hs[id].id==-1){
            lv_image_set_src(hs[id].img,tcs?PATH_TCS_ON:PATH_TCS_OFF);
            hs[id].id=999;
        }
        if(hs[id].x!=59){place(hs[id].img,59,248);hs[id].x=59;hs[id].y=248;}
    }
    for(int i=0;i<2;i++)if(i!=tcs)tile(47+i,-1,0,0,0);
    int meta_was_dirty = (g_meta.dirty != 0u);
    draw_ring_panels(now, alert_busy);
    int was_live = hud_live;
    if(!hud_live){place(hud,0,0);hud_live=1;}
    int eq_anim = ring_bar_active && ring_sub == 0 && !ring_menu_open && os39_meta_music_visible() && g_meta.music.play_state == OS39_PLAY_PLAYING;
    return (refresh && v>0) || !was_live || dx_changed || meta_was_dirty || ring_anim_active || eq_anim;
}
