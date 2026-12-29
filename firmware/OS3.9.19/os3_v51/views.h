#include "router.h"
#include "../os2_v35/sprites.h"

/* Compile-time visual layout bounds debug switch (0 = off, 1 = 1px blue container / red item borders). */
#ifndef ASUKA_UI_DEBUG_BOUNDS
#define ASUKA_UI_DEBUG_BOUNDS 0
#endif

static inline void asuka_menu_prep_box(lv_obj_t *obj, int is_item) {
    /* make_box() already calls n3_lv_set_pad_all(obj, 0); debug macro adds 1px bounds borders. */
#if ASUKA_UI_DEBUG_BOUNDS
    if (obj) n3_lv_set_border(obj, 1, is_item ? 0xFF3333u : 0x3388FFu, 255u);
#else
    (void)obj; (void)is_item;
#endif
}

/* ---------- Verified Stock VCU Configuration TX Functions ---------- */
typedef void (*n3_set_ctl_fun_bool_fn)(uint16_t val, uint8_t cmd, uint8_t idx);
typedef void (*n3_set_ctl_fun_bool_exp_fn)(uint16_t val, uint8_t cmd, uint16_t idx);
typedef void (*n3_set_shutdown_time_fn)(uint16_t val);
typedef void (*n3_set_sound_wave_fn)(uint32_t type, uint32_t val, uint32_t extra);

#define n3_set_ctl_fun_bool     ((n3_set_ctl_fun_bool_fn)0x400315C4u)
#define n3_set_ctl_fun_bool_exp ((n3_set_ctl_fun_bool_exp_fn)0x4003164Cu)
#define n3_set_shutdown_time    ((n3_set_shutdown_time_fn)0x40031558u)
#define n3_set_sound_wave       ((n3_set_sound_wave_fn)0x40179D40u)

#define V_CUSTOM_THEME (-2)

static lv_obj_t *panel,*panel_chrome[6]; /* 0=glass, 1..4=rows, 5=bar */
#define panel_glass (panel_chrome[0])
#define panel_rows  (panel_chrome + 1)
#define panel_bar   (panel_chrome[5])
static lv_obj_t *slots[20];
static int16_t last_id[20], sx[20], sy[20];
static int used, old_used, oldpage = -1, oldrow = -1, olddepth = -1;
static uint32_t enter_ms, focus_ms, next_draw;
static int focus_y, focus_from, online, prev_online = -1, panel_anim_live, enter_armed;
static int bar_drawn = -1, bar_dx = -1, last_row_cnt = -1;

/* The breadcrumb and home voltage never appear on the same page. */
/* Voltage is hidden while startup renders mark. Toast ends at pixel 2688. */
_Static_assert(168*16+54*13<=144*24,"voltage/alert bounds");
ARGB_FIELD_BUF(menu_crumb, g_px_pool.hud.crumb, 54, 13);
#include "../os2_v35/settings_props.h"
#include "cp_wait.h"
#define read_setting_word ((void (*)(uint16_t))0x40042EC0u)

/* P1 CMA Fix: Always drop previous cached image once before replacing sprite or hiding panel */
static void drop_slot_cache(int n) {
    if (!slots[n]) return;
    const void *prev = lv_image_get_src(slots[n]);
    if (prev) lv_image_cache_drop(prev);
}

static __attribute__((noinline)) void hide_glass_chrome(void) {
    for (int i = 0; i < 6; i++) place(panel_chrome[i], 500, 0);
    bar_drawn = bar_dx = -1;
    last_row_cnt = -1;
}

static void release_panel_cache(void) {
    wait_page(0, 0);
    hide_glass_chrome();
    for (int i = 0; i < 20; i++) {
        if (slots[i]) {
            lv_image_set_src(slots[i], NULL);
            place(slots[i], 500, 0);
            sx[i] = 500;
            last_id[i] = -1;
        }
    }
    old_used = 0;
    /* Flush all unlocked decoded images from LVGL CMA cache on page transition */
    lv_image_cache_drop(NULL);
}

#define M 500
static const char *menu_path(int id){
    if(id<M)return v_path(id);
    static char path[]=PFX "m00.png";
    path[23]='0'+(id-M)/10;path[24]='0'+(id-M)%10;
    return path;
}
static void sprite(int id, int x, int y) {
    if (used >= 20) return;
    int n = used++;
    if (!slots[n]) {
        slots[n] = make_img(panel, x, y, menu_path(id));
        if (!slots[n]) return;
#if ASUKA_UI_DEBUG_BOUNDS
        asuka_menu_prep_box(slots[n], 1);
#endif
        sx[n] = x;
        sy[n] = y;
        last_id[n] = id;
    } else {
        if (last_id[n] != id) {
            /* Drop previous full-screen background or changed sprite from LVGL CMA cache */
            drop_slot_cache(n);
            lv_image_set_src(slots[n], menu_path(id));
            last_id[n] = id;
        }
        if (sx[n] != x || sy[n] != y) {
            place(slots[n], x, y);
            sx[n] = x;
            sy[n] = y;
        }
    }
}

static void number(int v, int x, int y) {
    if (v == -99999) { sprite(V_num10, x, y); sprite(V_num10, x + 17, y); return; }
    if (v < 0) { sprite(V_num10, x, y); v = -v; x += 17; }
    int div = 1;
    while (v / div > 9 && div < 10000) div *= 10;
    while (div) { sprite(V_num0 + v / div % 10, x, y); x += 17; div /= 10; }
}

/* Safe validated vehicle telemetry helpers (filter -1 and unsigned sentinel 0xFF / 0xFFFF) */
static int read_valid_speed01(int *valid_out) {
    int32_t raw = n3_get_exchanged_data(N3_PROP_DISPLAY_SPEED);
    if (raw < 0 || raw > 2500) { if (valid_out) *valid_out = 0; return 0; }
    if (valid_out) *valid_out = 1;
    return (int)raw;
}

static int read_valid_soc(int *valid_out) {
    int32_t raw = n3_get_exchanged_data(N3_PROP_BATTERY_SOC);
    if (raw < 0 || raw > 100) { if (valid_out) *valid_out = 0; return 0; }
    if (valid_out) *valid_out = 1;
    return (int)raw;
}

/* Returns: -2=unsupported, -1=unknown/error, 0=OFF, 1=ON */
static int read_tcs_state(void) {
    int32_t sup = n3_get_exchanged_data(N3_PROP_TCS_SUPPORT);
    if (sup == 0) return -2;
    if (sup != 1) return -1;
    int32_t on = n3_get_exchanged_data(N3_PROP_TCS_ONOFF);
    if (on < 0 || on > 1) return -1;
    return (int)on;
}

#include "settings_tx.h"

/* Val sprite indices matching assets.py groups['val']:
 * 0=关闭 1=开启 2=动态 3=静态 4=纯黑 5=舒缓 6=快速 7=已连接 8=未连接
 * 9=在线 10=离线 11=确认恢复 12=已恢复 13=只读 14=30km/h 15=45km/h 16=60km/h
 * 17=10% 18=20% 19=30% 20=25m 21=40m 22=弱 23=强 24=暂不支持 25=未知 26=低 27=中 28=高 */
static int vcu_bool_val(int32_t sup, int32_t raw, int invert) {
    if (sup == 0) return V_val24;      /* 暂不支持 */
    if (sup < 0 || raw < 0 || raw > 1) return V_val25; /* 未知 */
    int on = invert ? !raw : !!raw;
    return on ? V_val1 : V_val0;
}

static int option_value(int n, int cp, int v) {
    /* In Settings Menu (page==4, depth==1, cat==0), never show stale unpolled cache as confirmed state! */
    if (page == 4 && depth == 1 && cat == 0 && n == setting_focus && n < OS2_VCU_ITEMS) {
        int reg = setting_index(n);
        if (reg != 0 && !setting_is_fresh(n, last_tick_ms)) {
            if (n == 0 && n3_get_exchanged_data(N3_PROP_TCS_SUPPORT) == 0) return V_val24;
            if (n == 1 && n3_get_exchanged_data(N3_PROP_ABS_SUPPORT) == 0) return V_val24;
            if (n == 3 && n3_get_exchanged_data(N3_PROP_SEAT_SUPPORT) == 0) return V_val24;
            if (n == 5 && n3_get_exchanged_data(N3_PROP_SLOPE_SUPPORT) == 0) return V_val24;
            return V_val25; /* 未知：等待实车新鲜回复 */
        }
    }
    switch (n) {
        case 0: { /* TCS: Settings menu follows stock 0x400433D0 (SCREEN_CTL_BOOL2 bit 13 inverted: 0=ON, 1=OFF) */
            if (page == 4) {
                int32_t sup = n3_get_exchanged_data(N3_PROP_TCS_SUPPORT);
                if (sup == 0) return V_val24;
                if (sup != 1) return V_val25;
                int32_t cur = n3_get_exchanged_data(N3_PROP_SCREEN_CTL_BOOL2);
                if (cur < 0 || cur >= 65535) return V_val25;
                return ((cur >> 13) & 1) ? V_val0 : V_val1;
            }
            int st = read_tcs_state();
            if (st == -2) return V_val24;
            if (st < 0) return V_val25;
            return st ? V_val1 : V_val0;
        }
        case 1: /* ABS: stock 0x40043424 (ABS_ONOFF = nb_ctl_bool4 bit 14 inverted: 0=ON, 1=OFF) */
            return vcu_bool_val(n3_get_exchanged_data(N3_PROP_ABS_SUPPORT),
                                n3_get_exchanged_data(N3_PROP_ABS_ONOFF), 1);
        case 2: { /* Energy recovery */
            int32_t part = n3_get_exchanged_data(N3_PROP_IS_PART_ENERGY);
            int32_t er = n3_get_exchanged_data(part > 0 ? N3_PROP_S_ENERGY_RECOVER : N3_PROP_ENERGY_RECOVER);
            if (er < 0 || er > 2) return V_val25;
            return (er == 0) ? V_val0 : ((er == 1) ? V_val22 : V_val23);
        }
        case 3: /* Seat sensor (app_set_disable_seat: 0=ON, 1=OFF) */
            return vcu_bool_val(n3_get_exchanged_data(N3_PROP_SEAT_SUPPORT),
                                n3_get_exchanged_data(N3_PROP_DISABLE_SEAT), 1);
        case 4: /* Side stand (app_set_disable_side: 0=ON, 1=OFF) */
            return vcu_bool_val(1, n3_get_exchanged_data(N3_PROP_DISABLE_SIDE), 1);
        case 5: /* Slope / HAC */
            return vcu_bool_val(n3_get_exchanged_data(N3_PROP_SLOPE_SUPPORT),
                                n3_get_exchanged_data(N3_PROP_SLOPE_ONOFF), 0);
        case 6: /* Auto shutdown */
            return vcu_bool_val(1, n3_get_exchanged_data(N3_PROP_AUTO_SHUTDOWN), 0);
        case 7: /* Sound wave switch */
            return vcu_bool_val(n3_get_exchanged_data(N3_PROP_BT_SPK_INSTALL),
                                n3_get_exchanged_data(N3_PROP_SOUND_SW), 0);
        case 8: { /* Sound wave level */
            if (n3_get_exchanged_data(N3_PROP_BT_SPK_INSTALL) <= 0) return V_val24;
            int32_t lvl = n3_get_exchanged_data(N3_PROP_SOUND_LVL);
            if (lvl < 0) return V_val25;
            return (lvl <= 0x21) ? V_val26 : ((lvl <= 0x43) ? V_val27 : V_val28);
        }
        case 9: return V_gear0 + map_gear_index(n3_get_exchanged_data(N3_PROP_GEAR_STATE));
        case 10: return v ? V_val14 + v - 1 : V_val0;
        case 11: return v ? V_val17 + v - 1 : V_val0;
        case 12: return (v >= (int)WALLPAPER_CUSTOM) ? M+28+v-4 : ((v == 3) ? V_ring : (V_val2 + v));
        case 13: return v==2?V_val0:V_val5+v;
        case 23:return M+18+v;
        case 24:return M+23+v;
        case 25:return M+25+v;
        case 26:case 27:case 28:case 29:return V_val0+v;
        case ITEM_GE2D: return M+47+v;
        case 30:return M+32;
        case 31:return M+32;
        case 14: case 15: case 17: return V_val0 + v;
        case 16: return V_val20 + v;
        case 18: return cp ? V_val7 : V_val8;
        case 19: return (cp == 2) ? V_val9 : V_val10;
        case 20: return online ? V_val9 : V_val10;
        case 21: return V_page0 + v;
        case 22: return V_val11;
        default: return V_val25;
    }
}

static int value(int n, int cp) {
    if(n==ITEM_GE2D && ge_requested){
        if(g_ge2d.disabled_by_fault || g_ge2d.ownership_paused ||
           (g_ge2d.probed && !g_ge2d.stage1.stage1_ready) ||
           (g_ge2d.stage2.ran && !g_ge2d.stage2.passed) || ge_cp_no_mem) return M+45;
        return ge_cp_gui_path()?M+46:M+44;
    }
    return option_value(n,cp,option_get(n));
}
static int item_title(int n){return n==ITEM_GE2D?M+43:n<23?V_item0+n:M+9+n-23;}


/* Crisp automotive ease-out-quad (2u - u^2): instant launch, decisive stop, zero muddy tail. */
static int glide(unsigned ms,int duration){
    if(duration<=0 || ms>=(unsigned)duration)return 256;
    int u=(int)(ms*256u/(unsigned)duration);
    return (u*(512-u)+128)>>8;
}
static int motion_ms(void){return profile.opt[OPT_ANIM_FAST]==2?0:profile.opt[OPT_ANIM_FAST]?120:200;}
static void draw_list(int view,int cp,int moving,unsigned now,int changed){
    int launch=view==5,root=!depth&&!launch;
    int count=rows(),first=cursor>2?cursor-2:0;
    if(first>count-4)first=count>4?count-4:0;
    int group=root?cursor:category_row(cat);
    int title=launch?M+6:root?M+35:depth==1?M+1+group:depth==5?item_title(option_id):
              depth==2?V_page0+edit:depth==3?V_key0+keypos:depth==6?M+7:depth==7?M+16:M+8;
    static int trail,trail_from,scroll,scroll_from,enter_dir;
    int goal=56+(cursor-first)*42;
    if(changed){
        int reset=view!=oldpage||depth!=olddepth;
        enter_dir=reset?(depth==1&&olddepth>1?-1:1):0;
        focus_from=reset?goal:focus_y;
        trail_from=reset?goal:trail;
        scroll_from=reset||cursor-oldrow>1||oldrow-cursor>1?first*42:scroll;
        focus_ms=now;
    }
    unsigned age=now-focus_ms;
    int dur=motion_ms(),p=glide(age,dur*4/5),q=glide(age,dur);
    focus_y=focus_from+(goal-focus_from)*p/256;
    trail=trail_from+(goal-trail_from)*q/256;
    scroll=scroll_from+(first*42-scroll_from)*p/256;
    if(q<256)panel_anim_live=1;
    int dx=enter_dir*28*(256-p)/256;
    if (count != last_row_cnt || view != oldpage) {
        for(int i=0;i<4;i++) place(panel_rows[i], i<count?28:500, 56+i*42);
        last_row_cnt = count;
    }
    if(panel_bar&&(bar_drawn!=focus_y||oldpage!=view||bar_dx!=dx)){place(panel_bar,28+dx/3,focus_y);bar_drawn=focus_y;bar_dx=dx;}
    sprite(title,30+dx/3,16);
    if(moving&&!launch)sprite(M+37,400,16);
    else {sprite(V_num0+(cursor+1)/10,410,18);sprite(V_num0+(cursor+1)%10,429,18);}
    int base=scroll/42;
    for(int j=base;j<count&&j<=base+4;j++){
        int y=56+j*42-scroll;
        if(y<42||y>196)continue;
        int label=0,val=-1;
        if(launch||depth==6)label=V_page0+j;
        else if(root)label=M+1+j;
        else if(depth==OPTION_PICKER){
            label=option_value(option_id,cp,j);
            if(j==option_get(option_id))val=M+31;
        }else if(depth==1){
            int id=items[cat_start[cat]+j];
            label=item_title(id);val=value(id,cp);
        }else if(depth==2){
            int k=j+(edit==4?3:0);
            label=k==OS2_KEYS?M+34:V_key0+k;
            if(k<OS2_KEYS)val=edit==1&&k==7?V_cp_select:V_act0+profile.map[edit][k];
        }else if(depth==3){label=V_act0+j;if(profile.map[edit][keypos]==j)val=M+31;}
        else label=depth==7?M+33:V_val11;
        int inset=38-(y>trail?y-trail:trail-y);
        sprite(label,42+dx+(inset>0?inset/5:0),y+4);
        if(val>=0)sprite(val,324+enter_dir*20*(256-q)/256,y+4);
    }
}
static void draw_panel(uint32_t now, int live, int cp, int l, int r, int lm, int rm, int moving) {
    int view = (page == 1 && live) ? 0 : page;
    if (!view && oldpage <= 0) return;
    if (!panel) {
        panel = make_box(g_ui.root, 500, 0, 480, 272, 0x090e16, 255, 0, 0, 0, 0);
        if (panel) {
            panel_glass = make_box(panel, 500, 12, 452, 248, 0x10151Eu, 162u, 18, 1, 0x8FA6BEu, 155u);
            if (panel_glass) {
                make_box(panel_glass, 14, 37, 424, 1, 0xFFFFFFu, 38u, 0, 0, 0u, 0u);
            }
            for (int i = 0; i < 4; i++)
                panel_rows[i] = make_box(panel, 500, 56 + i * 42, 424, 38, 0x0A0E16u, 102u, 11, 1, 0xFFFFFFu, 38u);
            panel_bar   = make_box(panel, 500, 0, 424, 38, 0xC8D8ECu, 64u, 12, 1, 0xFFFFFFu, 180u);
            slots[0]    = make_img(panel, 0, 0, NULL);
        }
        for (int i = 0; i < 20; i++) last_id[i] = -1;
    }
    if (!panel) return;
    int changed = (view != oldpage || depth != olddepth || cursor != oldrow);
    if (!changed && (int32_t)(now - next_draw) < 0) return;
    static int last_slide = 500;
    if (view != oldpage) {
        enter_ms = now;
        enter_armed = 1;
        /* P1 CMA Fix: Drop previous page's full-screen background & sprites BEFORE loading new page */
        if (old_used) release_panel_cache();
        if (!view) {
            if (last_slide != 500) { place(panel, 500, 0); last_slide = 500; }
            panel_anim_live = 0;
            enter_armed = 0;
            oldpage = 0;
            return;
        }
        /* OS3.9.17 (v49): Opaque dark-slate panel on menu/settings eliminates 480x272 ring.jpg alpha-blend flicker & frees 261KB CMA */
        n3_lv_set_bg_color(panel, view >= 4 ? 0x0B1018u : 0x090e16u, 255u);
        if (panel_glass) place(panel_glass, view >= 4 ? 14 : 500, 12);
        last_slide=500;
    } else if (enter_armed) {
        /* Latch animation t0 AFTER the first frame's PNG/JPG decode finishes so front-half frames never skip! */
        enter_ms = now;
        focus_ms = now;
        enter_armed = 0;
    }
    if (!view) { oldpage = 0; return; }

    int duration=motion_ms();
    int prog = enter_armed ? 0 : glide(now - enter_ms, duration);
    int slide = view >= 4 ? (18 * (256 - prog) / 256) : page_dir * 54 * (256 - prog) / 256;
    panel_anim_live = enter_armed || slide != 0 || (view == 2 && online && profile.opt[OPT_RADAR_SWEEP]);
    if(slide!=last_slide){place(panel,0,slide);last_slide=slide;}
    if(view<4 && (bar_drawn>=0 || oldpage>=4)) hide_glass_chrome();
    if (view == 1) {
        wait_page(1, now - enter_ms);
        if (!changed && old_used == 1 && last_id[0] == V_cp) return;
    }
    used = 0;
    if (view >= 4) {
        sprite(M + 42, 14, 230);
    } else {
        sprite(V_cp + view - 1, 0, 0);
    }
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
                int y = 92 + (m > 25 ? 25 : m) * 105 / (profile.opt[OPT_RADAR_RANGE] ? 40 : 25);
                sprite(level == 2 ? V_target : V_caution, i ? 268 + y / 18 : 188 - y / 18, y);
            }
        }
        sprite(V_val20 + profile.opt[OPT_RADAR_RANGE], 310, 243);
    }
    if (view == 3) {
        int spd_ok = 0, soc_ok = 0;
        int spd01 = read_valid_speed01(&spd_ok);
        int soc_v = read_valid_soc(&soc_ok);
        int32_t raw_pwr = n3_get_exchanged_data(N3_PROP_POWER_WATTS);
        number(spd_ok ? ((spd01 + 5) / 10) : -99999, 30, 93);
        number(soc_ok ? soc_v : -99999, 181, 93);
        int rkm = read_range_km();
        number(rkm >= 0 ? rkm : -99999, 332, 93);
        number((raw_pwr == -1) ? -99999 : (int)(int16_t)(raw_pwr & 0xFFFF), 30, 183);
        sprite(value(9, cp), 180, 186);  /* Gear */
        sprite(value(0, cp), 331, 186);  /* TCS (support + error aware!) */
    }
    if(view>=4)draw_list(view,cp,moving,now,changed);
    for (int i = used; i < old_used; i++) {
        if (slots[i]) {
            drop_slot_cache(i);
            lv_image_set_src(slots[i], NULL);
            place(slots[i], 500, 0);
            sx[i] = 500;
            last_id[i] = -1;
        }
    }
    /* OS3.9.17 (v49): Adaptive per-page refresh scheduling (60Hz only when animating, low-Hz when static) */
    uint32_t period = 16u;
    if (!panel_anim_live && !changed) {
        if (view >= 4) period = 250u;          /* Built-in menu/settings static: 4Hz */
        else if (view == 3) period = 200u;     /* Vehicle info static: 5Hz */
        else if (view == 2) period = 150u;     /* Radar offline/no-sweep: ~6.6Hz */
        else if (view == 1 && (now - enter_ms) >= 250u) period = 80u; /* CarPlay standby: 12.5Hz */
    } else if (view == 2 && !enter_armed && slide == 0) {
        period = 33u;                          /* Radar sweep active: smooth 30Hz */
    }
    next_draw = now + period;
    old_used = used;
    oldrow = cursor;
    olddepth = depth;
    oldpage = view;
}

/* Reserved tail of IPC block (0x4067FFC0..0x4067FFFF).
 * P0-B Key Fix: Consumes AND clears hardkey_code & hardkey_status (stock 0x40048C00/0x40048C12),
 * supports right-handlebar rear custom key (code=9: click=1 -> k=7, long=4 -> k=8),
 * and preserves multimedia key IMU parking/status sync (code=6 -> stock 0x40048B3A..0x40048BC0). */
static void read_keys(int moving) {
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
        }
        open_dest(profile.opt[OPT_START_PAGE]);
        io[0] = 0u;
    }
#endif
    int32_t st = n3_get_exchanged_data(N3_PROP_KEY_STATUS);
    int32_t code = n3_get_exchanged_data(N3_PROP_KEY_CODE);
    if ((code > 0 && code < 32) || (st > 0 && st < 16)) {
        /* Stock 0x40048B3A..0x40048BC0: multimedia key (code==6) IMU parking/status side effect */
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
            /* Right-handlebar rear custom key (stock process_custom_key 0x4002FEB0/0x400300C8).
             * Only allow when explicitly unbound (== 0). Bound (> 0) or read failure (< 0) disables local action. */
            if (n3_get_exchanged_data(N3_PROP_APP_SET_CUSTOM_KEY) == 0) {
                if (st == 1) k = 7;      /* CUSTOM short */
                else if (st == 4) k = 8; /* CUSTOM long */
            }
        }
        /* ALWAYS clear hardkey_code & hardkey_status after consumption (stock 0x40048C00/0x40048C12) */
        n3_set_exchanged_data(N3_PROP_KEY_CODE, 0);
        n3_set_exchanged_data(N3_PROP_KEY_STATUS, 0);
        if (k >= 0) input(k, moving);
    }
#ifdef ASUKA_QEMU
    /* Simulator key injection: 1..11 -> k = 0..10 (includes right-rear custom key 8=short, 9=long) */
    if (io[1] && io[1] <= 11u) {
        input((int)io[1] - 1, moving);
        io[1] = 0u;
    }
    io[2] = (uint8_t)page;
    io[3] = (uint8_t)depth;
    io[4] = (uint8_t)cursor;
    io[5] = (uint8_t)cat;
    for (unsigned i = 0; i < sizeof(profile); i++) io[8 + i] = data[i];
    io[6] = 0x53u; /* 'S' = OS 2.1 (54-byte Profile with right-rear custom key) */
#endif
}
