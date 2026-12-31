#pragma once
static __attribute__((noinline)) void draw_ring_panels(uint32_t now, int alert_busy, int speed) {
    HUD_RENDER_CACHE();
    AsukaHomeAnim *ha = &g_ha;
    RingCache *rc = &render->rc;
    if (!ring_bar_active) {
        hud_position(sb_box, 500, 29);
        hide_pg_dots();
        rc->sb_w = -1; rc->dot_w = -1;
        if (ring_sub != 2) {
            hide_ring_cards();
            hide_digs(0, 10);
            rc->sub = -1; rc->dot_dx = 999; rc->dot_dy = 999;
            return;
        }
    }

    int mp = (int)ha->mus_p;
    int edy = (int)ha->mus_ent_dy;
    int sb_sh = ring_mus_sh;
    if (ring_bar_active) draw_ring_sb_dots(mp, sb_sh);

    int card_x0 = ha->card_x[0], card_x1 = ha->card_x[1];
    if (alert_busy || (mp == 0 && card_x0 >= 480 && card_x1 >= 480)) {
        hide_ring_cards();
        hide_digs(0, 10);
        rc->card_x0 = rc->card_x1 = -1;
        rc->c0y = rc->c1y = 999;
        return;
    }
    int c0y = 34 + ha->card_y_off[0], c1y = 146 + ha->card_y_off[1];
    int acc_changed = (ha->acc_top_rgb != rc->acc0 || ha->acc_bot_rgb != rc->acc1);
    int cx_changed = (card_x0 != rc->card_x0 || card_x1 != rc->card_x1 ||
                      c0y != rc->c0y || c1y != rc->c1y || mp != rc->mus_p || edy != rc->edy);
    rc->card_x0 = (int16_t)card_x0; rc->card_x1 = (int16_t)card_x1;
    rc->c0y = (int16_t)c0y; rc->c1y = (int16_t)c1y;

    if (ring_sub == 1 && mp == 0 && g_os39_feat.trip_cards) {
        draw_trip_cards(now, card_x0, c0y, card_x1, c1y, cx_changed, acc_changed);
    } else {
        int in_mus = (mp > 0);
        int show_nav = !in_mus && g_os39_feat.meta_cards && os39_meta_nav_visible();
        int show_mus = in_mus || (g_os39_feat.meta_cards && os39_meta_music_visible());
        int show_cov = show_mus && (in_mus || g_os39_feat.cover_art);
        int layout = (!!show_nav) | (!!show_mus << 1) | (!!show_cov << 2) | (in_mus ? 16 : 0);
        int moved = cx_changed || hud_card_layout_key != layout;
        if (hud_card_layout_key != layout) {
            hud_card_layout_key = (int8_t)layout;
            hud_hide(r_card_obj[2]); hud_hide(r_card_obj[3]); hud_hide(r_card_obj[4]);
            hide_digs(5, 10);
        }

        if (moved) {
            int nav_x = (mp > 0) ? (card_x0 + ((190 * mp) >> 10)) : card_x0;
            hud_position(r_card_obj[0], (show_nav || (mp > 0 && mp < 768 && os39_meta_nav_visible())) ? nav_x : 500, c0y);
            if (show_mus) {
                int dx=sb_sh>0?sb_sh:0;
                if(mp)set_rect(r_card_obj[1],mp<=512?500:dx,edy+((1024-mp)>>5),480,220);
                else set_rect(r_card_obj[1],card_x1,c1y,138,83);
                hud_position(r_card_acc[1],mp?500:48,1);
                n3_lv_set_bg_color(r_card_obj[1],0x0E151Eu,mp?0:154);
                n3_lv_set_border(r_card_obj[1],mp?0:1,0x7A90A8u,120);
                if(mp)hud_position(mus_dock,46+sb_sh,mp_lerp(276,224)+edy);
                else hide_mus_chrome(0);
            } else {
                hud_position(r_card_obj[1], 500, c1y);
                hide_mus_chrome(1);
            }
        }
        if (acc_changed || ((mp>0)!=(rc->mus_p>0)) || rc->mus_p<0) {
            if (r_card_acc[0]) n3_lv_set_bg_color(r_card_acc[0], ha->acc_top_rgb, 235u);
            if (r_card_acc[1]) n3_lv_set_bg_color(r_card_acc[1], mp > 0 ? 0xD8E6F8u : ha->acc_bot_rgb, mp > 0 ? 150u : 235u);
            rc->acc0 = ha->acc_top_rgb; rc->acc1 = ha->acc_bot_rgb;
        }

        uint32_t cov_sig = (g_meta.music.has_cover && g_meta.cover_rgb565 && g_meta.music.cover_track_id == g_meta.music.track_id)
                           ? (g_meta.cover_gen | 0x80000000u) : 0u;
        if(in_mus){
            if(fx && fx->scene==FX_MUSIC)fx_release();
            if(mp>512 && !g_misc_p->snapshot.raw && g_misc_p->snapshot.prev==10)pan_show(cov_sig,sb_sh>0?sb_sh:0,edy);
            else {hud_hide(pan_bg);if(arena)hide_obj(layer(AMM_MUSIC)->group);}
            hud_hide(r_card_obj[5]);
            fx_hide(COVER);fx_hide(EQ);hud_hide(mus_eq);
            rc->cov_lg=1;
        }else{

            int new_cover=rc->cov_gen!=cov_sig || rc->cov_lg;
            if (show_cov && (rc->show_cov != 1u || rc->sub != ring_sub || new_cover)) {
                {
                    if (cov_sig != 0u) g_cov_dsc.data = g_meta.cover_rgb565;
                    const void *cov_src = (cov_sig != 0u) ? (const void *)&g_cov_dsc : (const void *)aos_pfx("r_cov_def.png");
                    n3_lv_set_size(r_card_obj[5], 51, 51);
                    set_radius(r_card_obj[5], 7u);
                    lv_image_set_src(r_card_obj[5], cov_src);
                }
                lv_obj_invalidate(r_card_obj[5]);
                rc->cov_gen = cov_sig;
                rc->cov_lg = 0;
                rc->cov_opa = -1;
            }
            int target_cov_opa = (int)ha->cov_opa;
            if (show_cov && target_cov_opa != rc->cov_opa) {
                if(fx_obj[COVER])aos_thunk_img_opa(fx_obj[COVER],target_cov_opa);
                aos_thunk_img_opa(r_card_obj[5], (uint32_t)target_cov_opa);
                rc->cov_opa = (int16_t)target_cov_opa;
            }
            if (moved || ha->cov_dy != rc->cov_dy || new_cover || rc->show_cov!=show_cov) {
                int x = card_x1-8;
                int y = 136+ha->cov_dy+edy;
                int use = show_cov && fx_draw(COVER, x & 7, x & ~7, y, cov_sig);
                if(!show_cov) fx_hide(COVER);
                if(use)aos_thunk_img_opa(fx_obj[COVER],target_cov_opa);
                hud_position(r_card_obj[5],show_cov&&!use?x:500,y);
                rc->cov_dy = (int16_t)ha->cov_dy;
            }

        }
        /* Compact live Speed descending from Star Ring center -> bottom-left Music Telemetry Dock */
        if (mp > 200) {
            if (moved || speed != mus_last_spd) {
                char sbuf[8];
                int sv = speed < 0 ? 0 : (speed > 199 ? 199 : speed);
                char *q = put_uint(sbuf, (uint32_t)sv); *q = 0;
                int sx_d = mp_lerp(176, 58 + sb_sh);
                int sy_d = mp_lerp(110, 232) + edy;
                int end_x = sx_d + 26;
                draw_big_digits(0, sx_d, sy_d, sbuf, &end_x);
                hud_position(mus_spd_u, end_x - 1, sy_d + 4);
                hud_position(mus_rng_lbl, mp > 650 ? (300 + sb_sh) : 500, 238 + edy);
                mus_last_spd = (int16_t)speed;
            }
        } else if (moved && !show_nav) {
            hide_digs(0, 5);
            mus_last_spd = -99;
        }

        if ((g_meta.dirty || ring_last_sub != ring_sub || cx_changed || moved) && (show_nav || show_mus)) {
            if (show_nav) draw_nav_meta(card_x0, c0y);
            if (show_mus) draw_mus_meta(in_mus, show_cov);
        }
        if (show_mus && show_cov) {
            int eq_run = g_meta.music.valid && g_meta.music.title[0] && g_meta.music.play_state == OS39_PLAY_PLAYING;
            uint8_t ef = eq_run ? (uint8_t)((now / 180u) & 3u) : 4u;
            if(in_mus && eq_run)ef=(uint8_t)((now%1000u)*60u/1000u+8u);
            if(!in_mus && ef==4)ef=0;
            if ((ef != eq_frame_cur && (!in_mus || !eq_run || !motion_wait(&ui_clock,now))) || moved) {
                if(in_mus){
                    for(int j=0;j<4;j++){
                        unsigned p=((ef-8u)*(3u+(j&1))+j*13u)%60u;
                        int h=eq_run?4+(int)((p<30?p:60-p)*15/30):14;
                        set_rect(pan_meter[j],!eq_run && j>1?500:j*5,10-(h>>1),3,h);
                    }
                }else{
                int x=10,y=56;
                int use=fx_draw(EQ,ef,x,y,0);
                if(!use && ef!=eq_frame_cur)lv_image_set_src(mus_eq,ring_p3("eqf",ef));
                hud_position(mus_eq,use?500:x,y);
                }
                eq_frame_cur = ef;
            }
        }
        g_meta.dirty = 0u;
        rc->sub = (int16_t)ring_sub;
        rc->mus_p = (int16_t)mp;
        rc->edy = (int16_t)edy;
    }
}

