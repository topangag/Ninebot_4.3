#pragma once
static __attribute__((noinline)) void hide_pg_dots(void) {
    for (int i = 0; i < 3; i++) hud_position(pg_dot[i], 500, 216);
}
static __attribute__((noinline)) void draw_ring_sb_dots(int mp, int sb_sh) {
    (void)sb_sh;
    HUD_RENDER_CACHE();
    AsukaHomeAnim *ha = &g_ha;
    RingCache *rc = &render->rc;
    if(mp>512 && !ha->sb_p && !ring_menu_open){
        if(rc->sb_w>=0){
            hud_position(sb_box,500,29);
            hide_pg_dots();
            rc->sb_w=rc->dot_w=-1;
        }
        return;
    }
    if (mp > 512) {
        if (rc->dot_w >= 0) {
            hide_pg_dots();
            rc->dot_w = -1;
        }
    } else {
        int origin = 230 + ring_dx;
        int dy_dot = 216 + ha->ring_dy;
        int cur_d = (ring_sub == 1) ? 1 : 0;
        if (rc->dot_sub != cur_d || rc->dot_w < 0 ||
            origin != rc->dot_dx || dy_dot != rc->dot_dy) {
            int xcur = origin;
            static const uint32_t dcols[2] = { 0xFFFFFFu, 0x52BBFFu };
            for (int i = 0; i < 2; i++) {
                int dw = (i == cur_d) ? 12 : 4;
                if (rc->dot_sub != cur_d || rc->dot_w < 0) {
                    hud_size(pg_dot[i], dw, 4);
                    n3_lv_set_bg_color(pg_dot[i], (i == cur_d) ? dcols[i] : 0x5C6E82u, 220u);
                }
                hud_position(pg_dot[i], xcur, dy_dot);
                xcur += dw + 5;
            }
            hud_position(pg_dot[2], 500, 216);
            rc->dot_w = (int16_t)ha->dot0_w;
            rc->dot_dx = (int16_t)origin;
            rc->dot_dy = (int16_t)dy_dot;
            rc->dot_sub = (int16_t)cur_d;
        }
    }

    int nc = nav_count();
    int step = (nc == 4) ? 48 : 40;
    int hl_base_h = (nc == 4) ? 34 : 32;
    int bar_w = ha->sb_w;
    int active_row = ring_menu_open ? ring_menu_cursor : nav_slot_of(logical_page());
    int hy = (nc == 4) ? (13 + ((ha->hl_y - 4) * 6) / 5) : ha->hl_y;
    int sh = hl_base_h + ha->hl_stretch_px;
    int sb_geom_dirty = (ha->sb_x != rc->sb_x || bar_w != rc->sb_w ||
                         ha->sb_h != rc->sb_h || (int)ha->sb_bg_opa != rc->sb_opa || nc != rc->sb_nc);
    int hl_dirty = (hy != rc->hl_y || sh != rc->hl_sh || bar_w != rc->sb_w || nc != rc->sb_nc);
    if (sb_geom_dirty) {
        if (ha->sb_x != rc->sb_x || rc->sb_w < 0) hud_position(sb_box, ha->sb_x, 29);
        if (bar_w != rc->sb_w || ha->sb_h != rc->sb_h) {
            hud_size(sb_box, bar_w, ha->sb_h);
            hud_position(sb_ref, bar_w - 28, 17);
        }
        if ((int)ha->sb_bg_opa != rc->sb_opa) n3_lv_set_bg_color(sb_box, 0x101620u, ha->sb_bg_opa);
        rc->sb_x = (int16_t)ha->sb_x;
        rc->sb_h = (int16_t)ha->sb_h;
        rc->sb_opa = (int16_t)ha->sb_bg_opa;
    }
    if (hl_dirty) {
        hud_position(sb_hl, 3, hy - (ha->hl_stretch_px >> 1));
        hud_size(sb_hl, bar_w - 6, sh);
        rc->hl_y = (int16_t)hy;
        rc->hl_sh = (int16_t)sh;
    }
    static int16_t last_ix;
    static uint8_t last_open;
    if (sb_geom_dirty || last_open != ring_menu_open || active_row != rc->sb_row || ha->sb_active) {
        int ix = 7 + ((6 * ha->sb_p) >> 10);
        int iy0 = (nc == 4) ? 20 : 10, ty0 = (nc == 4) ? 18 : 8;
        for (int i = 0; i < 6; i++) {
            if (i >= nc) {
                if (sb_ico_state[i] != 250u) { hud_position(sb_ico[i], 500, 0); hud_position(sb_txt[i], 500, 0); sb_ico_state[i] = 250u; ring_sb_txt_x[i] = 500; }
                continue;
            }
            int dest = nav_dest_at(i);
            uint8_t on = (i == active_row) ? 1u : 0u;
            uint8_t st = (uint8_t)((dest << 1) | on);
            if (sb_ico_state[i] != st) {
                lv_image_set_src(sb_ico[i], ring_p3(on ? "ica" : "ico", dest));
                if ((sb_ico_state[i] >> 1) != (unsigned)dest)
                    lv_image_set_src(sb_txt[i], ring_p3("txt", dest));
                sb_ico_state[i] = st;
            }
            if (rc->sb_w < 0 || nc != rc->sb_nc || ix != last_ix ||
                last_open != ring_menu_open || active_row != rc->sb_row)
                hud_position(sb_ico[i], ix + ((on && ring_menu_open) ? 2 : 0), iy0 + i * step);
            uint8_t topa = ha->sb_txt_opa[i];
            int16_t tx = (topa > 0u) ? (int16_t)(43 + ha->sb_txt_dx[i]) : 500;
            if (tx != ring_sb_txt_x[i] || nc != rc->sb_nc) {
                hud_position(sb_txt[i], tx, ty0 + i * step);
                ring_sb_txt_x[i] = tx;
            }
            if (topa > 0u && (int16_t)topa != ring_sb_txt_opa[i]) {
                aos_thunk_img_opa(sb_txt[i], (uint32_t)topa);
                ring_sb_txt_opa[i] = (int16_t)topa;
            }
        }
        last_ix = ix; last_open = ring_menu_open;
        rc->sb_row = (int16_t)active_row;
        rc->sb_nc = (int16_t)nc;
    }
    rc->sb_w = (int16_t)bar_w;
}

static unsigned wave_mask;
