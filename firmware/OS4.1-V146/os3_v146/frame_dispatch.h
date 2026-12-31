#pragma once
/* GUI-thread policy only. Backend work precedes this phase.
   A refresh request is not evidence of a completed panel flip. */
static inline int dispatch_animation(unsigned now_ms,int ready,int powered,int pwd_mode){
    static uint8_t pending;
    if(page || !ready || !powered || pwd_mode || g_ota_visible || g_was_proj)pending=0;
    else pending |= wake_refresh;
    int any_anim = pending || wake_refresh || intro_visible || (!page && (g_boot_active || shift_hold || ring_anim_active || mios_dock_anim_busy())) ||
                   (page && panel_anim_live);
    if (ready && any_anim && powered && !pwd_mode && !g_ota_visible) {
        int paced_ok = g_key_this_tick || morph_render || (page && ui_clock.last==now_ms) ||
            ((!g_ha.mus_active || page || critical_hot || g_toast_active || !hud_live) && (page ? wake_refresh : !motion_wait(&ui_clock,now_ms)));
        if (paced_ok) {
            pending=0;
            if(!page || (mios_dock_anim_busy() && ui_clock.last!=now_ms))motion_commit(&ui_clock,now_ms,g_key_this_tick);
            request_refresh();
            diag_ui_refresh_cnt++;
            if(!page && !g_was_proj && !intro_visible && !g_boot_active)
                home_perf_record_tick(&g_home_perf,now_ms,0,0,1,0,0,0);
        }
    }
    return any_anim;
}

static inline void sample_home_frame(unsigned now_ms,int powered,int pwd_mode,unsigned gui_spent){
    /* Sample front-address changes only during animated Home windows. */
    static unsigned home_prev,home_addr;
    static int was_music;
    if(!page && powered && !pwd_mode && !g_ota_visible && !g_was_proj &&
       ((hud_live && (ring_anim_active || g_drawn_spd>0)) ||
        (g_te.live && theme_is_active() && (theme_hdr()->bg_frame_count>1 || g_theme_anim_live)))){
        unsigned addr=ve_scanout();
        int music=hud_live && g_ha.mus_active;
        if(home_prev && now_ms-home_prev<1000u){
            if(music && was_music){
                music_ms+=now_ms-home_prev;
                ++music_n;
                music_gui+=gui_spent;
                if(gui_spent>16u)++music_slow;
                if(addr && home_addr && addr!=home_addr)++music_swaps;
            }
            home_active_ms+=now_ms-home_prev;
            if(addr && home_addr && addr!=home_addr)++home_swaps;
        }
        was_music=music;home_addr=addr;home_prev=now_ms;++home_ticks;
    }else home_prev=0;
 }
