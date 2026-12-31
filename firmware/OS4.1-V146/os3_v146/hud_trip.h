#pragma once
static __attribute__((noinline)) void set_trip_bar(lv_obj_t *o, uint32_t now, int kind, unsigned idx,
                                                   int h, int max_h, uint32_t col, uint8_t opa, int bx, int y_pos) {
    if (h < 3) h = 3;
    if (h > max_h) h = max_h;
    h = (h * ha_trip_bar_q10(now, (uint8_t)profile.opt[OPT_ANIM_FAST], kind, idx)) >> 10;
    if (h < 1) h = 1;
    if(wave_mask&(1u<<kind)){
        uint32_t *p=kind?((FxTrip*)fx->data)->speed:((FxTrip*)fx->data)->bars;
        int y=(y_pos<0?-y_pos-h:y_pos)-(kind?52:49);
        int filled=fx_bar(p,idx*7,y,h,col|((uint32_t)opa<<24));
        if(filled<0){wave_mask=8;return;}
        if(!filled)for(int j=0;j<h;j++)for(int k=0;k<5;k++)
            if((j && j!=h-1)|| (k && k!=4) || h<3)
                p[(y+j)*112+idx*7+k]=col|((uint32_t)opa<<24);
        hud_hide(o);return;
    }
    hud_size(o, 5, h);
    n3_lv_set_bg_color(o, col, opa);
    hud_position(o, bx, y_pos < 0 ? (-y_pos - h) : y_pos);
}

static __attribute__((noinline)) void draw_trip_cards(uint32_t now, int card_x0, int c0y, int card_x1, int c1y, int cx_changed, int acc_changed) {
    HUD_RENDER_CACHE();
    static uint32_t last_trip_draw_ms;
    if (hud_card_layout_key != 8 || cx_changed || acc_changed) {
        if (hud_card_layout_key != 8) {
            hud_hide(r_card_obj[0]); hud_hide(r_card_obj[1]); hud_hide(r_card_obj[5]);
            hide_mus_chrome(1);
            hud_size(r_card_obj[1], 138, 83);
        }
        if (hud_card_layout_key != 8 || cx_changed) {
            hud_position(r_card_obj[2], card_x0, c0y); hud_position(r_card_obj[3], card_x1, c1y); hud_position(r_card_obj[4], card_x0, 122);
        }
        if (hud_card_layout_key != 8 || acc_changed) {
            if (r_card_acc[2]) n3_lv_set_bg_color(r_card_acc[2], g_ha.acc_top_rgb, 235u);
            if (r_card_acc[3]) n3_lv_set_bg_color(r_card_acc[3], g_ha.acc_bot_rgb, 235u);
            ring_last_acc0 = g_ha.acc_top_rgb; ring_last_acc1 = g_ha.acc_bot_rgb;
        }
        hud_card_layout_key = 8;
    }
    if (ring_last_sub != 1 || cx_changed || (g_ha.sub_active && g_ha.sub_target) || (now - last_trip_draw_ms) >= 500u) {
        last_trip_draw_ms = now;
        char b1[8], b2[8];
        int32_t v = 0;
        if (trip_net_wh_per_km10(&v)) fmt_dec1(b1, v); else *put_str(b1, "--.-") = 0;
        if (trip_elapsed_avg_speed01(&v)) fmt_dec1(b2, v); else *put_str(b2, "--.-") = 0;
        draw_big_digits(0, card_x0 + 10, c0y + 22, b1, NULL);
        draw_big_digits(5, card_x1 + 10, c1y + 22, b2, NULL);

        unsigned cnt = g_trip.bucket_count;
        unsigned start = (cnt == TRIP_BUCKET_COUNT) ? g_trip.bucket_head : 0u;
        if (cnt) {
            fx_bar_left=4;fx_bar_start=asuka_ge2d_now_ms();
            wave_mask=fx_draw(WAVE,0,10,49,0);
            wave_mask|=fx_draw(SPEED_BARS,0,10,52,0)<<1;
        } else {
            fx_hide(WAVE);fx_hide(SPEED_BARS);wave_mask=0;
        }
retry_bars:
        for (unsigned i = 0; i < TRIP_BUCKET_COUNT; i++) {
            int bx = 10 + (int)i * 7;
            const TripBucket *b = (i < cnt) ? &g_trip.buckets[(start + i) % TRIP_BUCKET_COUNT] : NULL;
            if (b && (b->valid & 2u)) {
                int32_t wv = b->wh_km10;
                set_trip_bar(render->tr_bar[i], now, 0, i, (wv >= 0 ? wv : -wv) * 18 / 400, 19,
                             wv >= 0 ? 0x32E892u : 0x22D3EEu, 240u, bx, wv >= 0 ? -68 : 69);
            } else hud_position(render->tr_bar[i], 500, 60);
            if (b && (b->valid & 1u) && b->avg_spd01 >= 0) {
                set_trip_bar(render->tr_spd[i], now, 1, i, b->avg_spd01 * 22 / 500, 22,
                             (i + 1u == cnt) ? 0xE6F6FFu : 0x52BBFFu, (i + 1u == cnt) ? 255u : 210u, bx, -74);
            } else hud_position(render->tr_spd[i], 500, 66);
        }
        if(wave_mask==8){
            fx_hide(WAVE);fx_hide(SPEED_BARS);wave_mask=0;goto retry_bars;
        }
    }
    ring_last_sub = 1;
    ring_last_mus_p = 0;
}

