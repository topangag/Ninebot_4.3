/*
 * ASUKA-OS3-V20: Safe Post-Boot Custom Intro Animation + Built-in ASUKA Fallback
 *
 * CRITICAL STABILITY GUARANTEES:
 *   1. Runs ONLY inside update_cockpit() AFTER low-level SPL/RT-Thread/ROMFS/VCU/OTA
 *      init is completely up and running. NEVER blocks or delays low-level boot.
 *   2. 100% backward compatible: if no custom theme is loaded OR the loaded .nbtheme
 *      has no custom boot animation (g_theme.boot_frames == 0), plays the exact
 *      built-in ASUKA vector wordmark intro.
 *   3. Keep the previous frame through the source change. Evict older entries
 *      on the next advance. Decoded surfaces remain subject to the stock LRU.
 *   4. Instant safety preemption: any movement, key press, turn signal, fault,
 *      radar alert, charging, boot password, or OTA immediately stops the animation
 *      and frees its cached frame.
 */
ARGB_FIELD_BUF(mark, g_px_pool.mark, 144, 24);
static lv_obj_t *curtain, *wordmark, *rail_l, *rail_r, *boot_img;
static uint32_t intro_t0;
static int waiting_speed;
static int intro_started, intro_visible, intro_ready;
static int intro_custom_mode, intro_boot_idx;
static int boot_legacy;

static const char *theme_boot_path(uint16_t idx) {
    static char buf[18] = N3_THEME_PFX "boot/000.jpg";
    buf[7] = (char)('0' + (idx / 100u) % 10u);
    buf[8] = (char)('0' + (idx / 10u) % 10u);
    buf[9] = (char)('0' + idx % 10u);
    return buf;
}

static void intro_rasterize(void) {
    argb_clear(&mark_fld);
    uint32_t *pal = (uint32_t *)(void *)mark_fld.data;
    pal[1] = 0xfff4f6f8u;
    pal[2] = 0xffff5434u;
    uint8_t *px = mark_fld.data + 64u;
    for (int y=0; y<24; ++y) {
        for (int x=0; x<144; ++x) {
            int u=x-(23-y)/6;
            if (u<0) continue;
            int glyph=u/29, a=u%29;
            if (a>=23) continue;
            int edge=(a<11 ? 11-a : a-11);
            int ink=0;
            if (glyph==0 || glyph==4) {
                int d=2*edge-y*3/4;
                ink=(d>=-4 && d<=4) || (y>=15 && y<=18 && edge<6);
            } else if (glyph==1) {
                ink=(y<4 || y>=20 || (y>=10 && y<14) ||
                     (a<5 && y<12) || (a>=18 && y>=12));
                if ((a<2 && (y<2 || (y>=12 && y<14))) ||
                    (a>=21 && (y>=22 || (y>=10 && y<12)))) ink=0;
            } else if (glyph==2) {
                ink=(a<5 || a>=18 || y>=20) && (edge+y<32);
            } else if (glyph==3) {
                int v=y<12 ? 11-y : y-12;
                int d=a-6-v;
                ink=a<5 || (d>=-3 && d<=3);
            }
            if (ink) {
                uint8_t idx = (glyph==4 ? 2u : 1u);
                uint8_t *cell = &px[y * 72 + (x >> 1)];
                if ((x & 1) == 0) *cell = (uint8_t)((idx << 4) | (*cell & 0x0Fu));
                else *cell = (uint8_t)((*cell & 0xF0u) | idx);
            }
        }
    }
    if (wordmark) lv_obj_invalidate(wordmark);
}

static void intro_init(lv_obj_t *parent) {
    curtain=make_box(parent,500,0,480,272,0x07090Du,255,0,0,0,0);
    if (!curtain) return;
    boot_img=make_img(curtain,500,0,NULL);
    wordmark=make_img(curtain,168,124,&mark_fld);
    rail_l=make_box(curtain,0,135,48,2,0xff5434u,255,0,0,0,0);
    rail_r=make_box(curtain,432,135,48,2,0xff5434u,255,0,0,0,0);
    intro_ready=boot_img && wordmark && rail_l && rail_r;
}

static void intro_release_custom_frame(void) {
    if (!boot_img) return;
    ve_detach(boot_img);
    const void *prev = lv_image_get_src(boot_img);
    if (prev) {
        lv_image_cache_drop(prev);
        lv_image_set_src(boot_img, NULL);
    }
    place(boot_img, 500, 0);
}

static void intro_stop(void) {
    intro_started=1;
    if (intro_custom_mode) {
        intro_release_custom_frame();
        intro_custom_mode=0;
    }
    if (intro_visible) place(curtain,500,0);
    intro_visible=0;
    intro_boot_idx=-1;
}

static void intro_reset(void) {
    intro_started=waiting_speed=0;
    if (intro_custom_mode) {
        intro_release_custom_frame();
        intro_custom_mode=0;
    }
    if (intro_visible) place(curtain,500,0);
    intro_visible=0;
    intro_boot_idx=-1;
}

static void intro_tick(uint32_t now, int unsafe) {
    if (intro_started && !intro_visible) return;
    if (!intro_ready || unsafe || (effects>>5)==2) { intro_stop(); return; }
    if (!intro_started) {
        intro_started=intro_visible=1;
        intro_t0=now;
        intro_boot_idx=-1;
        n3_lv_set_bg_color(curtain,0x07090Du,255u);
        place(curtain,0,0);
        if (!(effects>>5) && g_theme.mounted && g_theme.boot_frames > 0u && g_theme.boot_fps > 0u) {
            ve_detach(g_te.bg_anim); ve_detach(g_te.bg_base);
            /* The dashboard is hidden while the intro plays: give its decoded
             * PNGs back so two 480x272 boot surfaces fit in CMA. */
            lv_image_cache_drop(NULL);
            intro_custom_mode=1;boot_legacy=0;
            place(wordmark,500,124);
            place(rail_l,500,135);
            place(rail_r,500,135);
            place(boot_img,0,0);
        } else {
            intro_custom_mode=0;
            place(boot_img,500,0);
            intro_rasterize();
        }
    }
    uint32_t ms=now-intro_t0;
    if (intro_custom_mode) {
        if (!g_theme.mounted || g_theme.boot_frames == 0u) { intro_stop(); return; }
        uint32_t idx = (ms * (uint32_t)g_theme.boot_fps) / 1000u;
        if (idx >= g_theme.boot_frames) { intro_stop(); return; }
        if ((int)idx != intro_boot_idx) {
            if(!boot_legacy){
                int result=ve_bind(boot_img,theme_boot_path(idx),480,272,0);
                if(result>0){intro_boot_idx=(int)idx;return;}
                if(result==0){
                    if(!ve_starving())return;
                    ve_detach(boot_img);
                }
                boot_legacy=1;
            }
            if(intro_boot_idx>=1)lv_image_cache_drop(theme_boot_path((uint16_t)(intro_boot_idx-1)));
            lv_image_set_src(boot_img, theme_boot_path((uint16_t)idx));
            if(!lv_image_get_src(boot_img)){intro_stop();return;}
            intro_boot_idx = (int)idx;
        }
        return;
    }
    if (ms>=920u) { intro_stop(); return; }
    static int settled;
    if (ms<320u) settled=0;
    else if (ms<=720u) {
        if (settled) return;
        settled=1;
    }
    int t=ms<320u ? (int)ms : 320;
    int gap=101*(320-t)*(320-t)/102400;
    int leave=ms>720u ? (int)ms-720 : 0;
    gap+=leave*leave/256;
    place(rail_l,104-gap,135);
    place(rail_r,328+gap,135);
    place(wordmark,168,124+(320-t)*(320-t)/8192-leave/20);
    uint32_t opacity=(uint32_t)t*255u/320u;
    if (leave) opacity=(uint32_t)(200-leave)*255u/200u;
    lv_obj_set_local_style_prop(wordmark,AOS_STYLE_IMAGE_OPA,opacity,LV_PART_MAIN);
    if (!ms || leave) n3_lv_set_bg_color(curtain,0x07090Du,(uint8_t)(255-leave*255/200));
}

/* OS3.9.1: Re-arm intro when transitioning from standby, BT proximity/welcome,
 * password, or off-charging into normal ride power_mode==1. */
static inline int intro_should_rearm(int prev_pmode, int cur_pmode,
                                     int prev_pwd, int cur_pwd,
                                     int prev_offchg, int cur_offchg) {
    if (cur_pmode != 1 || cur_pwd || cur_offchg) return 0;
    return (prev_pmode != 1) || prev_pwd || prev_offchg;
}

/* OS3.9.1: Ignore residual AUTO/wake key during first 450ms before intro starts;
 * once visibly playing, any key interrupts immediately. */
static inline int intro_key_unsafe(uint32_t now, uint32_t power_on_ms,
                                   int is_visible, int key_active) {
    if (!key_active) return 0;
    if (is_visible) return 1;
    return ((now - power_on_ms) >= 450u) ? 1 : 0;
}

/* Wait without covering the dashboard. Never restart after interruption. */
static void intro_gate(uint32_t now,int valid,int unsafe) {
    if (!waiting_speed && !intro_started) {
        waiting_speed=1;
        intro_t0=now;
    }
    if (unsafe || (intro_visible && !valid) ||
        (!intro_started && now-intro_t0>=5000u)) { intro_stop(); return; }
    if (valid) intro_tick(now,0);
}
