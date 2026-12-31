/* V102 (OS3.9.70) C4 Minimal Obsidian Zen: 60 FPS orbiting specular bead around CarPlay badge (196..284, 58..146). */
static lv_obj_t *cp_status, *cp_halo;
static int cp_light = -1;
static void wait_page(int show, uint32_t elapsed) {
    if (!show) {
        if (cp_light >= 0) {
            if (cp_status) place(cp_status, 500, 0);
            if (cp_halo) place(cp_halo, 500, 0);
        }
        cp_light = -1;
        return;
    }
#ifdef PANEL_SLOTS
    if (!cp_halo && pm_store && slots[0]) cp_halo = mk_b(panel, 500, 0, 12, 12, 0xE8F1FFu, 72u, 6);
    if (!cp_status && pm_store && slots[0]) cp_status = mk_b(panel, 500, 0, 6, 6, 0xF8FAFCu, 245u, 3);
#else
    if (!cp_halo && slots[0]) cp_halo = make_box(panel, 500, 0, 12, 12, 0xE8F1FFu, 72u, 6, 0, 0u, 0u);
    if (!cp_status && slots[0]) cp_status = make_box(panel, 500, 0, 6, 6, 0xF8FAFCu, 245u, 3, 0, 0u, 0u);
#endif
    if (!cp_status) return;
    /* Walk the 88x88 rounded-22 perimeter (total span = 352 px, 2400 ms per lap). */
    unsigned p = ((elapsed % 2400u) * 352u) / 2400u;
    int x = 196, y = 58;
    if (p < 88u) { x = 196 + (int)p; y = 58; }
    else if (p < 176u) { x = 284; y = 58 + (int)(p - 88u); }
    else if (p < 264u) { x = 284 - (int)(p - 176u); y = 146; }
    else { x = 196; y = 146 - (int)(p - 264u); }
    /* Smoothly bevel the 4 corners (radius ~18px) so the glow hugs the rounded square. */
    int dx = (x < 214) ? (214 - x) : ((x > 266) ? (x - 266) : 0);
    int dy = (y < 76) ? (76 - y) : ((y > 128) ? (y - 128) : 0);
    if (dx > 0 && dy > 0) {
        int m = (dx < dy) ? dx : dy;
        int inset = (m * 3) >> 3;
        x += (x < 240) ? inset : -inset;
        y += (y < 102) ? inset : -inset;
    }
#ifdef N3_PROP_WIFI_CONN_STATUS
    int linked = (n3_get_exchanged_data(N3_PROP_WIFI_CONN_STATUS) == 2);
#else
    int linked = 0;
#endif
    int key = (x << 9) | (y << 1) | linked;
    if (key != cp_light) {
        uint32_t col = linked ? 0x34D399u : 0xF0F6FFu;
        if (cp_light < 0 || ((cp_light ^ key) & 1)) {
            if (cp_halo) n3_lv_set_bg_color(cp_halo, col, 78u);
            n3_lv_set_bg_color(cp_status, col, 245u);
        }
        if (cp_halo) place(cp_halo, x - 6, y - 6);
        place(cp_status, x - 3, y - 3);
        cp_light = key;
    }
}
