/*
 * ASUKA-OS3-V20: Safe Post-Boot Custom Intro Animation + Built-in ASUKA Fallback
 *
 * CRITICAL STABILITY GUARANTEES:
 *   1. Runs ONLY inside update_cockpit() AFTER low-level SPL/RT-Thread/ROMFS/VCU/OTA
 *      init is completely up and running. NEVER blocks or delays low-level boot.
 *   2. 100% backward compatible: if no custom theme is loaded OR the loaded .nbtheme
 *      has no custom boot animation (g_theme.boot_frames == 0), plays the exact
 *      built-in ASUKA vector wordmark intro.
 *   3. Release the previous cached frame after the replacement is bound.
 *   4. Instant safety preemption: any movement, key press, turn signal, fault,
 *      radar alert, charging, boot password, or OTA immediately stops the animation
 *      and frees its cached frame.
 */
/* mark_fld backed by BootHeapBlock.fld[3] */
static lv_obj_t *curtain, *wordmark, *rail_l, *rail_r, *boot_img;
static uint32_t intro_t0;
static int waiting_speed;
static uint8_t intro_started, intro_visible, intro_ready;
static int intro_custom_mode, intro_boot_idx;

#include "boot_timeline.h"
static uint32_t boot_commit_ms;

static const char *theme_boot_path(uint16_t idx) {
    static char buf[18] = N3_THEME_PFX "boot/000.jpg";
    theme_digits(buf+7,idx);
    return buf;
}

static __attribute__((noinline)) void intro_rasterize(void) {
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
    if(boot_img) n3_lv_set_size(boot_img,480,272);
    intro_ready=boot_img && wordmark && rail_l && rail_r;
}

static __attribute__((noinline)) void intro_release_custom_frame(void) {
    if (!boot_img) return;
    ve_detach(boot_img);
    if(boot_route==2 && intro_boot_idx>=0) lv_image_cache_drop(theme_boot_path((uint16_t)intro_boot_idx));
    const void *prev = lv_image_get_src(boot_img);
    if (prev) {
        lv_image_set_src(boot_img, NULL);

    }
    hide_obj(boot_img);
}

static void intro_stop(void) {
    intro_started=1;
    if (intro_custom_mode) {
        intro_release_custom_frame();
        intro_custom_mode=0;
    }
    if (intro_visible) hide_obj(curtain);
    intro_visible=0;
    intro_boot_idx=-1;
}

static void intro_reset(void) {
    intro_stop();
    intro_started=waiting_speed=0;
}

static __attribute__((noinline)) void intro_tick(uint32_t now, int unsafe) {
    if (intro_started && !intro_visible) return;
    if (!intro_ready || unsafe || (effects>>5)==2) { intro_stop(); return; }
    if (!intro_started) {
        /* Retire old sources before binding frame zero. A global cache drop
         * after the bind could otherwise evict a newly decoded JPEG. */
        if(g_bg_live) release_bg_cache();
        else {hide_hud();theme_hide();}
        intro_started=intro_visible=1;
        intro_t0=now;
        intro_boot_idx=-1;
        n3_lv_set_bg_color(curtain,0x07090Du,255u);
        if (!(effects>>5) && theme_is_active() && g_theme.mounted && g_theme.boot_frames > 0u && g_theme.boot_fps > 0u) {
            ve_detach(g_te.bg_anim); ve_detach(g_te.bg_base);
            intro_custom_mode=1;
            boot_total=g_theme.boot_frames;
            lv_image_cache_drop(NULL); /* single-frame boot has priority over idle PNGs */
            boot_route=1;
            aos_thunk_img_opa(boot_img, 255u);
            hide_obj(wordmark);
            hide_obj(rail_l);
            hide_obj(rail_r);
            place(boot_img,0,0);
        } else {
            intro_custom_mode=0;
            if(g_theme.is_builtin && !(effects>>5)){boot_route=4;intro_stop();return;}
            place(curtain,0,0);
            hide_obj(boot_img);
            intro_rasterize();
        }
    }
    uint32_t ms=now-intro_t0;
    if (intro_custom_mode) {
        int next=boot_next(ms,now-boot_commit_ms,intro_boot_idx,
                           g_theme.mounted?g_theme.boot_frames:0,g_theme.boot_fps);
        if(next==-2){intro_stop();return;}
        if(next<0) return;
        /* V145: Release frame N after DE flip (ve_can_submit) before decoding frame N+1
         * so 480x272 boot frames stay within 611 KiB real-hardware CMA without flicker. */
        if (intro_boot_idx >= 0) {
            if (!ve_can_submit(now)) return;
            ve_detach(boot_img);
            if(boot_route==2)lv_image_cache_drop(theme_boot_path((uint16_t)intro_boot_idx));
        }
        /* A path retained by LVGL is not proof of decoded pixels. Only
         * reveal the curtain after ve_bind validates and binds a surface. */
        const char *bp = theme_boot_path((uint16_t)next);
        int rc;
        retry_bind:
        rc = ve_bind(boot_img, bp, 480, 272, boot_route == 2);
        if (rc < 0 && intro_boot_idx < 0 && boot_route == 1) {
            boot_route = 2;
            goto retry_bind;
        }
        if(rc<=0){
            boot_holds++;
            if(now-(intro_boot_idx<0?intro_t0:boot_commit_ms)<180u)return;
            if(g_theme.is_builtin){boot_route=4;intro_stop();return;}
            goto builtin;
        }
        boot_commit_ms=N3_RT_TICK_MS;
        if(intro_boot_idx<0){
            intro_t0=boot_first_ms=boot_commit_ms;
            place(curtain,0,0);
        }
        boot_last_ms=boot_commit_ms;boot_bound++;
        lv_obj_invalidate(boot_img);
        intro_boot_idx=next;
        diag_intro_flags|=16;
        if(next+1==g_theme.boot_frames) diag_intro_flags|=32;
        return;
builtin:
        intro_release_custom_frame();
        intro_custom_mode=0;
        boot_route=3;
        intro_t0=now;ms=0;
        place(curtain,0,0);
        intro_rasterize();
    }
    if (ms<1080u) ms=ms*920u/1080u;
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
    aos_thunk_img_opa(wordmark, opacity);
    if (!ms || leave) n3_lv_set_bg_color(curtain,0x07090Du,(uint8_t)(255-leave*255/200));
}

#include "intro_policy.h"
/* Leave the HUD uncovered until the backlight, bus and unlock indicators settle. */
static __attribute__((noinline)) void intro_gate(uint32_t now,int valid,int cancel,int blocked) {
    if (!waiting_speed && !intro_started) {
        waiting_speed=1;
        intro_t0=now;
        diag_intro_mode=(uint8_t)g_last_power_mode;
        diag_intro_flags=0;
        diag_boot_sample(now);
    }
    int decision=intro_decide(now-intro_t0,intro_visible,valid,cancel,blocked);
    if(!valid) diag_intro_flags|=1;
    if(blocked) diag_intro_flags|=2;
    if(decision==INTRO_WAIT) return;
    if(decision==INTRO_RUN){
        intro_tick(now,0);
        if(intro_visible) {diag_intro_flags|=4;return;}
        if(!(diag_intro_flags&4)) diag_intro_flags|=8;
    }else intro_stop();
    diag_intro_result=(uint8_t)decision;
    diag_transition_pending=1;
}
