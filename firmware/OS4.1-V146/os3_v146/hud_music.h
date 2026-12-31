#pragma once
static __attribute__((noinline)) void draw_mus_meta(int in_mus, int show_cov) {
    HUD_RENDER_CACHE();
    const Os39MetaState *m = &g_meta;
    __typeof__(&m->music) ms = &m->music;
    int bx=in_mus?27:(show_cov?50:10),by=in_mus?183:62,bw=in_mus?426:(show_cov?78:118);
    int bh=in_mus?6:4;
    unsigned n=0;
    for(const unsigned char *p=(const unsigned char*)ms->title;*p;p++)n+=*p<128?1:*p>=192?2:0;
    int two=n>13;
    if(m->dirty || render->rc.mus_p<0 || (render->rc.mus_p>0)!=in_mus){
        pan_font(mus_title_lbl,in_mus?(two?0x4039458cu:0x40394594u):0,two?32:42,1);
        pan_font(mus_art_lbl,in_mus?0x40394580u:0,21,0);
    }
    int width=(n>=14 && n<=20)?((n+3)/4)*24+4:242;
    set_rect(mus_title_lbl,in_mus?26:(show_cov?50:28),in_mus?(two?72:76):12,in_mus?width:(show_cov?82:104),in_mus?(two?66:44):18);
    set_rect(mus_art_lbl,in_mus?26:(show_cov?50:10),in_mus?(two?139:124):32,in_mus?240:(show_cov?82:118),in_mus?23:16);
    hud_position(mus_ico, show_cov ? 500 : 10, 14);
    if(!show_cov){fx_hide(EQ);hud_position(mus_eq,500,0);eq_frame_cur=99;}
    render->rc.show_cov = (uint8_t)show_cov;

    int has_song = ms->valid && ms->title[0] != '\0';
    int playing = has_song && (ms->play_state == OS39_PLAY_PLAYING);
    static const char no_song_zh[] = "\xE7\xAD\x89\xE5\xBE\x85\xE6\x92\xAD\xE6\x94\xBE\xE9\x9F\xB3\xE4\xB9\x90";
    static const char no_art_zh[]  = "\xE8\xBF\x9E\xE6\x8E\xA5 Ninebot_4.3 \xE5\x90\x8C\xE6\xAD\xA5\xE6\xAD\x8C\xE6\x9B\xB2";
    set_cjk_lbl(mus_title_lbl, render->ring_last_mtitle, sizeof(render->ring_last_mtitle),
                has_song ? ms->title : (in_mus ? no_song_zh : "--"), &ring_lbl_font_ok[2], 1);
    set_cjk_lbl(mus_art_lbl, render->ring_last_mart, sizeof(render->ring_last_mart),
                (has_song && ms->artist[0]) ? ms->artist : (in_mus ? no_art_zh : ""), &ring_lbl_font_ok[3], 0);
    if (!in_mus && show_cov) {
        uint32_t op = playing ? 255u : 48u;
        if (fx_obj[EQ]) aos_thunk_img_opa(fx_obj[EQ], op);
        aos_thunk_img_opa(mus_eq, op);
    }
    int has_p = has_song && ms->has_duration && ms->dur_s > 0u;
    int fgw = 1;
    if (has_p) {
        fgw = (int)((uint32_t)ms->pos_s * (uint32_t)bw / (uint32_t)ms->dur_s);
        if (fgw > bw) fgw = bw;
    }
    if (has_p || in_mus) {
        set_rect(mus_bar_bg, bx, by, bw, bh);
        if (has_p && fgw) set_rect(mus_bar_fg, bx, by, fgw, bh);
        else hud_position(mus_bar_fg, 500, by);
    } else {
        hud_position(mus_bar_bg, 500, by);
        hud_position(mus_bar_fg, 500, by);
    }

    if(in_mus){
        if(!m->dirty && render->rc.mus_p>0 && hud_live)return;
        hud_position(mus_badge,28,45);
        static const char mlbl[] = "\xE6\xAD\xA3\xE5\x9C\xA8\xE6\x92\xAD\xE6\x94\xBE\0\xE5\xB7\xB2\xE6\x9A\x82\xE5\x81\x9C\0\xE7\xAD\x89\xE5\xBE\x85\xE9\x9F\xB3\xE4\xB9\x90";
        static const uint8_t moff[3] = { 0u, 13u, 23u };
        const int st = playing ? 0 : (has_song ? 1 : 2);
        set_cjk_lbl(mus_badge_lbl, render->mus_last_badge, sizeof(render->mus_last_badge), mlbl + moff[st], &ring_lbl_font_ok[4], 0);
        hud_position(mus_time_lbl,27,192);
        hud_position(pan_end,393,192);
        char tbuf[30];
        unsigned pos=ms->pos_s,dur=ms->dur_s;
        if(pos>dur)pos=dur;
        *append_mmss(tbuf,pos)=0;
        set_cjk_lbl(mus_time_lbl,render->mus_last_time,sizeof(render->mus_last_time),has_p?tbuf+(pos<600):"--:--",&ring_lbl_font_ok[5],1);
        tbuf[0]='-';
        *append_mmss(tbuf+1,dur-pos)=0;
        if(dur-pos<600)tbuf[1]='-';
        lv_label_set_text(pan_end,has_p?tbuf+(dur-pos<600):"--:--");
    }
}
