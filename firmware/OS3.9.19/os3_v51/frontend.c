/*
 * Ninebot N3 85 4.3" TFT 1945 - Asuka OS 2.6 Candidate Frontend (v0x00050002)
 *
 * Security & Stock-Parity Hardened Build (QEMU Candidate — NOT cleared for vehicle release):
 *   - P0-A Fixed: Full high-priority OTA overlay on layer_top for tft_upgrade_status
 *     (0x0C20F604), preserving 5000ms failure timeout clear (0x0C20F604 -> 0), mirroring
 *     stock 0x4038402C/0x40384030 diagnostics, and triggering 0x40030EF4 -> 0x0C00 VCU reset.
 *   - P0-B Fixed: Preserves stock UART/CAN Event Manager *(0x403806CC) == 0x4036BE94 intact
 *     (NEVER clobbered), pumps slot +0x10 (0x4017A9FA) & 0x4002D8AA, restores Wi-Fi status,
 *     all_key_status/sos_all_status unpacking, IMU key sync, update_vehicle_devid (0x401A8C56),
 *     and hardkey_code/hardkey_status consumption clear (stock 0x40048C00/0x40048C12).
 *   - Full Stock Vehicle Config Parity: All 9 verified native stock VCU setting commands
 *     (TCS, ABS, Energy Recovery, Seat, Side Stand, Slope/HAC, Auto-Shutdown, Sound Wave)
 *     gated by stationary + capability checks, readback-only UI (zero fake local cache).
 *   - Right-Handlebar Rear Custom Key: Full support for hardkey_code == 9 (click=1, long=4)
 *     in per-page key customizer and simulator.
 *   - CarPlay Zero-Occlusion: Full 480x272 RGB565 surface with 0% overlay/toast/glow occlusion.
 *   - P1 Fixed: LVGL CMA cache drop on panel/sprite changes, full NULL guards in build_ui_once,
 *     checked n3_navi_video_ctrl return codes, N3_NAVI_FRAME_DIRTY-gated refresh, sentinel guards.
 */
#include "n3_api.h"
#include "vehicle_state.h"
#include "os3_glyphs_4bit.h"

/* ---------- Verified TFT 1945 LVGL v9.1 & Hardware Symbols ---------- */
#define LV_OBJ_FLAG_HIDDEN       0x00000001u
#define LV_OBJ_FLAG_CLICKABLE    0x00000002u
#define LV_OBJ_FLAG_SCROLLABLE   0x00000010u

#define AOS_STYLE_RADIUS         12u  /* lv_obj_set_style_radius (0x401B2DB8) */
#define AOS_STYLE_CLIP_CORNER    45u  /* lv_obj_set_style_clip_corner (0x401B2DC6) */
#define AOS_STYLE_IMAGE_OPA      84u  /* lv_obj_set_style_image_opa (0x401B2D50) */

/* Verified Ninebot TFT 1945 real vehicle exchanged_data property IDs */
#define N3_PROP_TCS_ONOFF        0x02504A01u
#define N3_PROP_REMAIN_MILEAGE   0x07D0CE02u
#define N3_PROP_TIMESTAMP        0x09E0E404u
#define N3_PROP_BRIGHTNESS       0x04688D01u
#define N3_PROP_BT_BLE_CONN      0x03306601u
#define N3_PROP_BT_NAVI_STATUS   0x03606C01u
#define N3_PROP_NAVI_FRAME_RDY   0x01883101u
#define N3_PROP_HIGH_TEMP_WARN   0x01402801u
#define N3_PROP_LOW_TEMP_WARN    0x01782F01u
#define N3_PROP_TFT_UPG_STATUS   0x0C20F604u
#define N3_PROP_WIFI_CONN_STATUS 0x03006001u
#define N3_PROP_ALL_KEY_STATUS   0x0520A302u
#define N3_PROP_UP_KEY_STATUS    0x02905201u
#define N3_PROP_DOWN_KEY_STATUS  0x00E01C01u
#define N3_PROP_MID_KEY_STATUS   0x01803001u
#define N3_PROP_SOS_KEY_STATUS   0x02384701u
#define N3_PROP_SOS_ALL_STATUS   0x04C09801u
#define N3_PROP_SOS_STATE        0x02404801u
#define N3_PROP_SOS_ICON_WORK    0x02304601u
#define N3_PROP_SOS_CALL_STATE   0x02284501u
#define N3_PROP_TURN_LEFT        0x02704E01u
#define N3_PROP_TURN_RIGHT       0x02784F01u
#define N3_PROP_HIGH_BEAM        0x01382701u
#define N3_PROP_CRUISE_ONOFF     0x00D01A01u
#define N3_PROP_SIDE_SUPPORT     0x02004001u
#define N3_PROP_PARKING_STATE    0x01A83501u
#define N3_PROP_CHARGING_STATUS  0x00B81701u
#define N3_PROP_ABNORMAL_CHARGER 0x00000001u
#define N3_PROP_ABS_FAULT        0x00100201u
#define N3_PROP_ERR_FLAG1        0x0640B502u
#define N3_PROP_ERR_FLAG2        0x0650B602u
#define N3_PROP_ERR_FLAG3        0x0660B702u
#define N3_PROP_ERR_FLAG4        0x0670B802u
#define N3_PROP_ERR_FLAG5        0x0680B902u
/* Verified stock TFT 1945 custom key binding & VCU boot password properties */
#define N3_PROP_APP_SET_CUSTOM_KEY  0x03086101u
#define N3_PROP_PWD_COUNTDOWN       0x06D0BE02u
#define N3_PROP_INPUT_PASSWORD      0x06E0BF02u
#define N3_PROP_PWD_FEEDBACK        0x0770C802u
#define N3_PROP_PWD_FEEDBACK_SIX    0x0780C902u
#define N3_PROP_INPUT_PASSWORD_SIX  0x0AE0EC04u

/* Verified 1000 Hz RT-Thread OS millisecond tick */
#define N3_RT_TICK_MS            (*(volatile uint32_t *)0x40426E10u)

/* CarWithin JPEG/RTP decoded 480x272 RGB565 frame buffer & state */
#define N3_NAVI_VIDEO_CTX        (*(void *volatile *)0x404352ECu)
#define N3_NAVI_FRAME_BUF        ((uint8_t *)0x403270BCu)
#define N3_NAVI_FRAME_BYTES      0x0003FC00u  /* 480 * 272 * 2 */
#define N3_NAVI_FRAME_DIRTY      (*(volatile uint8_t *)0x40383CCCu)
#define N3_NAVI_FRAME_TS_MS      (*(volatile uint32_t *)0x40383CF4u)

/* Stock diagnostic mirror addresses for OTA & UART event manager */
#define N3_UART_EVT_MGR_PTR      (*(void *const *volatile *)0x403806CCu)
#define N3_TFT_UPG_TIMER_PTR     (*(void *volatile *)0x403806C8u)
#define N3_OTA_VIEW_CACHE        (*(volatile uint32_t *)0x4038402Cu)
#define N3_OTA_VIEW_T0           (*(volatile uint32_t *)0x40384030u)

typedef const void *(*lv_image_get_src_fn)(lv_obj_t *);
typedef void        (*lv_image_cache_drop_fn)(const void *);
typedef void        (*lv_obj_invalidate_fn)(const lv_obj_t *);
typedef void        (*n3_display_enable_fn)(int32_t enable);
typedef void        (*n3_pwm_backlight_fn)(int32_t pct);
typedef int32_t     (*n3_navi_video_ctrl_fn)(void *ctx, int32_t cmd);
typedef void        (*n3_uart_evt_tick_fn)(uint32_t tick_ms);
typedef int32_t     (*n3_periodic_2d8aa_fn)(uint32_t tick_ms);
typedef int32_t     (*n3_wifi_conn_fn)(void);
typedef int32_t     (*n3_lwip_sendto_fn)(int32_t s, const void *data, uint32_t size, int32_t flags, const void *to, uint32_t tolen);
typedef void        (*n3_void_fn)(void);
typedef void        (*n3_int_void_fn)(int32_t);
typedef int32_t     (*n3_int_void_ret_fn)(void);
typedef const char *(*n3_getenv_fn)(const char *name);
typedef int32_t     (*n3_lv_fs_romfs_mount_fn)(const char *res_path, const char *sub_volume, int32_t offset);

/* Verified stock UDP 5013 RTCP peer state (from n3_rtcp_send_app 0x4019ABA4) */
#define N3_RTCP_PEER_PTR         (*(const void *volatile *)0x40469DF4u)
#define N3_RTCP_SOCK_FD          (*(volatile int32_t *)0x40469DF8u)
#define N3_RTCP_PEER_ACTIVE      (*(volatile uint32_t *)0x40469DFCu)
#define n3_lwip_sendto           ((n3_lwip_sendto_fn)0x4015BBF4u)

typedef void (*lv_label_set_long_mode_fn)(lv_obj_t *label, uint32_t long_mode);
#define lv_label_set_long_mode ((lv_label_set_long_mode_fn)0x401CF5A8u)
#define LV_LABEL_LONG_DOT      1u
/* Verified stock TFT 1945 load_fonts (0x4006B952) MiSans_Demibold.ttf FreeType lv_font_t* */
#define N3_MISANS_10_PTR       (*(const void *volatile *)0x40394578u)
#define N3_MISANS_12_PTR       (*(const void *volatile *)0x4039457Cu)
#define lv_image_get_src      ((lv_image_get_src_fn)0x401CE0E4u)
#define lv_image_cache_drop   ((lv_image_cache_drop_fn)0x401C7ED6u)
#define lv_obj_invalidate     ((lv_obj_invalidate_fn)0x401AF4B0u)
#define n3_display_enable     ((n3_display_enable_fn)0x400A0052u)
#define n3_pwm_backlight_set  ((n3_pwm_backlight_fn)0x400A016Cu)
#define n3_system_reboot      ((n3_int_void_fn)0x400A07C6u)
#define n3_lv_fs_romfs_mount  ((n3_lv_fs_romfs_mount_fn)0x401C4310u)
#define n3_fw_env_open        ((n3_int_void_ret_fn)0x401AB5D0u)
#define n3_fw_getenv          ((n3_getenv_fn)0x401AB2B6u)
#define n3_fw_env_close       ((n3_void_fn)0x401AB88Au)
#define n3_navi_video_ctrl    ((n3_navi_video_ctrl_fn)0x40198522u)
#define n3_periodic_2d8aa     ((n3_periodic_2d8aa_fn)0x4002D8AAu)
#define n3_wifi_is_connected  ((n3_wifi_conn_fn)0x4002745Eu)
#define n3_update_devid       ((n3_void_fn)0x401A8C56u)
#define n3_tft_upgrade_setup  ((n3_void_fn)0x40030EF4u)
#define n3_vcu_req_3110c      ((n3_void_fn)0x4003110Cu)
#define n3_vcu_ts_heartbeat   ((n3_int_void_fn)0x400311C2u)
#define n3_vcu_poll_31260     ((n3_void_fn)0x40031260u)

typedef struct {
    uint32_t class_address;
    lv_obj_t *parent;
    void *attributes;
    void *styles;
    void *user_data;
    int32_t x1, y1, x2, y2;
    uint32_t flags;
} n3_lv_object;

/* ---------- Shared IPC + UART Ring Buffer (0x4067FF00..0x4067FFBF) ---------- */
#define AOS_VERSION  0x00050001u /* Compatible with qemu_board tf2_uart/tf_radar; OS 2.1 identified by io[6]==0x53 */
#define UART_RING_SZ 112u

typedef struct {
    uint8_t  left_level;
    uint8_t  right_level;
    uint16_t left_dist_dm;
    uint16_t right_dist_dm;
    uint8_t  carplay_state;
    uint8_t  flags;
    uint32_t last_rx_ms;
} n3_radar_hud_state_t;

typedef struct {
    uint32_t rx_frames_ok;
    uint32_t rx_frames_err;
    uint16_t head;
    uint16_t tail;
    uint8_t  buf[UART_RING_SZ];
    uint32_t reserved;
} aos_uart_ring_t;

typedef struct {
    uint32_t             hw_uart_base;
    n3_radar_hud_state_t radar;
    uint8_t              left_speed_kmh;
    uint8_t              right_speed_kmh;
    uint8_t              radar_source;
    uint8_t              motion_phase;
    uint32_t             anim_frame_idx;
    uint32_t             anim_frame_switches;
    uint32_t             guest_tick_ms;
    aos_uart_ring_t      uart;
} aos_ipc_t;

#define AOS_IPC ((volatile aos_ipc_t *)0x4067FF20u)

/* ---------- In-Memory LVGL v9.1 Image Descriptors ---------- */
typedef struct {
    uint32_t header0;
    uint16_t w, h, stride, reserved;
    uint32_t data_size;
    const void *data;
    const void *extra;
} LvImgDsc;

static LvImgDsc g_carwithin_dsc = {
    0x00001219u,
    480u, 272u, 960u, 0u,
    N3_NAVI_FRAME_BYTES,
    (const void *)0x403270BCu,
    NULL
};

/* OS3.9.8 (v40): Native LVGL v9.1 I4 indexed 4-bit ARGB8888 palette (0.5 B/px + 64 B palette).
 * Reclaims >23 KiB of CUSTOM_RAM .bss for GE2D Stage 1/2/3 while keeping all callers identical. */
typedef struct {
    uint32_t format;
    uint16_t w, h, stride, reserved;
    uint32_t size;
    uint8_t *data;
    void *extra;
} ArgbField;

#define I4_STRIDE(w)      (((uint32_t)(w) + 1u) >> 1)
#define I4_BYTES(w, h)    (64u + I4_STRIDE(w) * (uint32_t)(h))
#define I4_WORDS(w, h)    ((I4_BYTES(w, h) + 3u) >> 2)

#define ARGB_FIELD_BUF(name, buf, width, height) \
    static ArgbField name##_fld = {0x0919u, (width), (height), (uint16_t)I4_STRIDE(width), 0u, I4_BYTES(width, height), (uint8_t *)(buf), NULL}

static union {
    uint32_t mark[I4_WORDS(144, 24)];
    struct {
        uint32_t title[I4_WORDS(224, 13)];
        uint32_t sub[I4_WORDS(224, 13)];
    } ota;
    struct {
        uint32_t toast[I4_WORDS(144, 13)];
        uint32_t crumb[I4_WORDS(54, 13)];
        union {
            struct {
                uint32_t dial[I4_WORDS(52, 46)];
                uint32_t kw[I4_WORDS(48, 13)];
                uint32_t rng[I4_WORDS(48, 13)];
                uint32_t clock[I4_WORDS(40, 13)];
            };
            /* OS3.9.16 (v48): ring nav/music text now uses native LVGL lv_label + stock MiSans CJK FreeType fonts */
            struct {
                uint32_t status[I4_WORDS(144, 13)];
                uint32_t eta[I4_WORDS(64, 13)];
                uint32_t volt[I4_WORDS(56, 13)];
            } chg;
        };
    } hud;
} g_px_pool;

#define dial_px      (g_px_pool.hud.dial)
#define toast_px     (g_px_pool.hud.toast)
#define mark_px      (g_px_pool.mark)
#define kw_px        (g_px_pool.hud.kw)
#define rng_px       (g_px_pool.hud.rng)
#define clock_px     (g_px_pool.hud.clock)
#define ota_title_px (g_px_pool.ota.title)
#define ota_sub_px   (g_px_pool.ota.sub)

static int g_ota_need_hud_redraw = 0;

/* Fixed left-to-right marker, dipped beam and high beam positions. */
static lv_obj_t *lamp_row, *lamps[4];
static int lamp_mask=-1;
ARGB_FIELD_BUF(clock, g_px_pool.hud.clock, 40, 13);
ARGB_FIELD_BUF(kw, g_px_pool.hud.kw, 48, 13);
ARGB_FIELD_BUF(dial, g_px_pool.hud.dial, 52, 46);
ARGB_FIELD_BUF(rng, g_px_pool.hud.rng, 48, 13);

ARGB_FIELD_BUF(toast, g_px_pool.hud.toast, 144, 13);
ARGB_FIELD_BUF(ota_title, g_px_pool.ota.title, 224, 13);
ARGB_FIELD_BUF(ota_sub, g_px_pool.ota.sub, 224, 13);

static void argb_clear(ArgbField *f) {
    uint8_t *p = f->data;
    uint32_t n = f->size;
    while (n--) *p++ = 0u;
}

static const aos_glyph_t *find_glyph(uint8_t ch) {
    for (unsigned i = 0; i < AOS_GLYPH_COUNT; i++) {
        if (AOS_GLYPHS[i].code == ch) return &AOS_GLYPHS[i];
    }
    return &AOS_GLYPHS[0];
}

static int measure_text(const char *s) {
    int total = 0;
    while (*s) {
        total += find_glyph((uint8_t)*s)->adv;
        s++;
    }
    return total;
}

static void argb_draw_text(ArgbField *f, const char *s, uint32_t rgb, int align) {
    argb_clear(f);
    uint32_t *pal = (uint32_t *)(void *)f->data;
    uint32_t rgb_masked = rgb & 0x00FFFFFFu;
    for (uint32_t i = 1u; i < 16u; i++) pal[i] = ((i * 17u) << 24) | rgb_masked;
    uint8_t *px = f->data + 64u;
    uint32_t stride = f->stride;

    int tw = measure_text(s);
    int pen_x = 0;
    if (align == 1) pen_x = ((int)f->w - tw) / 2;
    else if (align == 2) pen_x = (int)f->w - tw;

    while (*s) {
        const aos_glyph_t *g = find_glyph((uint8_t)*s);
        if (g->w > 0 && g->h > 0) {
            const uint8_t *src = &AOS_GLYPH_ALPHA4[g->off];
            for (int y = 0; y < (int)g->h; y++) {
                int dy = (int)g->y_off + y;
                if ((unsigned)dy >= f->h) continue;
                uint8_t *row = px + (unsigned)dy * stride;
                int row_off = y * (int)g->w;
                for (int x = 0; x < (int)g->w; x++) {
                    int dx = pen_x + (int)g->x_off + x;
                    if ((unsigned)dx >= f->w) continue;
                    int idx = row_off + x;
                    uint8_t a = (idx & 1) ? (src[idx >> 1] & 0x0Fu) : (uint8_t)(src[idx >> 1] >> 4);
                    if (!a) continue;
                    uint8_t *cell = &row[(unsigned)dx >> 1];
                    if ((dx & 1) == 0) {
                        if (a > (*cell >> 4)) *cell = (uint8_t)((a << 4) | (*cell & 0x0Fu));
                    } else {
                        if (a > (*cell & 0x0Fu)) *cell = (uint8_t)((*cell & 0xF0u) | a);
                    }
                }
            }
        }
        pen_x += g->adv;
        s++;
    }
}

/* ---------- Asset Paths (Dedicated Safe-Slot ROMFS: /data/asuka/asuka_os26.rfs) ---------- */
/* Stock /data/romfs/default.rfs is NEVER modified or overwritten! */
#define ASUKA_ROMFS_FILE "/data/asuka/asuka_os26.rfs"
#define ASUKA_ROMFS_VOL  "asuka"
#define PFX "R:asuka/skin/asuka_os/"

static const char *const SOC_OK_PATHS[11] = {
    PFX "b_ok_0.png", PFX "b_ok_1.png", PFX "b_ok_2.png", PFX "b_ok_3.png", PFX "b_ok_4.png",
    PFX "b_ok_5.png", PFX "b_ok_6.png", PFX "b_ok_7.png", PFX "b_ok_8.png", PFX "b_ok_9.png",
    PFX "b_ok_pct.png",
};
/* LVGL copies file paths at set_src, as for the ring tile renderer. */
static const char *classic_digit(unsigned family,unsigned token) {
    static char speed[]=PFX "s2_0.png";
    static char mid[]=PFX "b_mid_0.png",low[]=PFX "b_low_0.png";
    if(family<2){
        speed[sizeof(PFX)]=(char)('2'+family);
        speed[sizeof(PFX)+2]=(char)('0'+token);
        return speed;
    }
    if(family==2) return SOC_OK_PATHS[token];
    if(token==10) return family==3?PFX "b_mid_pct.png":PFX "b_low_pct.png";
    char *path=family==3?mid:low;
    path[sizeof(PFX)+5]=(char)('0'+token);
    return path;
}
static const char *const MODE_PATHS[7] = {
    PFX "m_eco.png", PFX "m_ast.png", PFX "m_x1.png", PFX "m_x2.png",
    PFX "m_drv.png", PFX "m_spt.png", PFX "m_nil.png",
};
static const uint32_t MODE_COLORS[7] = {
    0x1F9D68u, 0x3A78C2u, 0xC85A1Eu, 0xD9451Au, 0xC83E28u, 0xE63918u, 0x4A3A3Au,
};
static const char *const CP_PATHS[3] = {
    PFX "cp_stby.png", PFX "cp_link.png", PFX "cp_live.png",
};
static const char PATH_KMH[]         = PFX "lbl_kmh.png";
static const char PATH_PWR[]         = PFX "lbl_pwr.png";
static const char PATH_BAT[]         = PFX "lbl_bat.png";
static const char PATH_TCS_ON[]      = PFX "tcs_on.png";
static const char PATH_TCS_OFF[]     = PFX "tcs_off.png";
static const char PATH_TT_TURN_L[]   = PFX "tt_turn_l.png";
static const char PATH_TT_TURN_R[]   = PFX "tt_turn_r.png";
static const char *const lamp_paths[4][2] = {
    {PFX "lamp_position_0.png",PFX "lamp_position_1.png"},
    {PFX "lamp_low_0.png",PFX "lamp_low_1.png"},
    {PFX "lamp_high_0.png",PFX "lamp_high_1.png"},
    {PFX "lamp_fog_0.png",PFX "lamp_fog_1.png"}
};
static const char PATH_TT_CRUISE[]   = PFX "tt_cruise.png";
static const char PATH_TT_CHARGE[]   = PFX "tt_charge.png";
static const char PATH_TT_CHG_ERR[]  = PFX "tt_chg_err.png";
static const char PATH_TT_ABS_ERR[]  = PFX "tt_abs_err.png";
static const char PATH_TT_ECU_ERR[]  = PFX "tt_ecu_err.png";
static const char PATH_TT_OTA[]      = PFX "tt_ota.png";

static char g_ani_path[48] = "R:asuka/skin/ani_frames/asuka24/000.jpg";
_Static_assert(sizeof("R:asuka/skin/ani_frames/asuka24/") - 1u == 32u, "ani path prefix length");

static const char *ani_frame_path(uint32_t idx) {
    idx %= AOS_ANIM_FRAMES;
    g_ani_path[32] = (char)('0' + (idx / 100u) % 10u);
    g_ani_path[33] = (char)('0' + (idx / 10u) % 10u);
    g_ani_path[34] = (char)('0' + idx % 10u);
    return g_ani_path;
}

/* ---------- Clean-Slate Owned UI Tree ---------- */
typedef struct {
    lv_obj_t *root;
    lv_obj_t *speed_group, *bg_img, *paper_left, *paper_right;
    lv_obj_t *carwithin_img;

    lv_obj_t *left_wing;
    lv_obj_t *right_wing;




    /* Left Wing */
    lv_obj_t *clock_img;
    lv_obj_t *tcs_img;
    lv_obj_t *spd_dig[3];
    lv_obj_t *kmh_img;
    lv_obj_t *pwr_lbl;
    lv_obj_t *kw_img;
    lv_obj_t *dial;
    lv_obj_t *pill_mode;
    lv_obj_t *mode_img;

    /* Right Wing */
    lv_obj_t *bat_lbl;
    lv_obj_t *rng_img;
    lv_obj_t *soc_dig[4];
    lv_obj_t *bar_soc_bg;
    lv_obj_t *bar_soc_fg;
    lv_obj_t *cp_img;

    /* Home HUD Top-Sky Floating OEM Automotive Telltales (y=6..30, zero face occlusion) */
    lv_obj_t *tt_turn_l;
    lv_obj_t *tt_turn_r;
    lv_obj_t *tt_rail;
    lv_obj_t *tt_slot[4];

    /* Top Layer (layer_top): Toast, Edge Glows (HUD only, ZERO on CarPlay!), High-Priority OTA Overlay */
    lv_obj_t *toast_box;
    lv_obj_t *toast_bar;
    lv_obj_t *toast_img;
    lv_obj_t *glow_l;
    lv_obj_t *glow_r;

    /* P0-A Full-Screen High-Priority OTA Overlay */
    lv_obj_t *ota_box;
    lv_obj_t *ota_card;
    lv_obj_t *ota_ico;
    lv_obj_t *ota_title_img;
    lv_obj_t *ota_sub_img;
    lv_obj_t *ota_bar_bg;
    lv_obj_t *ota_bar_fg;

    /* Boot Password UI Overlay (VCU-driven 4/6-digit entry, zero extra ROMFS) */
    lv_obj_t *pwd_box;
    lv_obj_t *pwd_card;
    lv_obj_t *pwd_title_img;
    lv_obj_t *pwd_sub_img;
    lv_obj_t *pwd_slot[6];
    lv_obj_t *pwd_dig[6];
    lv_obj_t *pwd_dot[6];
} AsukaUI;

static AsukaUI g_ui;
static int g_ui_built = 0;

/* Hardware & Power State */
static int g_hw_disp_on = -1;
static int g_hw_pwm_pct = -1;
static int g_was_powered = 0;
static int g_was_proj = 0;
static int g_rtp_running = 0;
static uint32_t g_proj_enter_ms = 0;
static uint32_t g_last_recover_ms = 0;

/* OTA, Boot Password & Off-Charging Screen-Off State */
static uint32_t g_ota_last_val = 0;
static uint32_t g_ota_err_t0 = 0;
static int g_ota_visible = 0;
static int g_pwd_visible = 0;
static int g_offchg_active = 0;
static int g_last_power_mode = 0;
static int g_chg_need_hud = 0;
#include "charge_sleep.h"

/* Motion / Easing / Animation State */
static uint32_t g_ani_idx = 0;
#include "home_rate.h"
#include "ride.h"
static void accept_home_rate(int parked, uint32_t word) {
    uint32_t ts=N3_NAVI_FRAME_TS_MS;
    if(!rate_pair(word,ts,parked))return;
    int ring=(word>>16)==0x5233u;
    unsigned fps=(word>>8)&255u;
    if(ring){ ring_rate=fps; ring_credit=0; }
    else { wallpaper_limit=fps; home_rate=fps>24?24:fps; home_running=0; }
    if (N3_RTCP_PEER_ACTIVE==1u) {
        int32_t sock=N3_RTCP_SOCK_FD;
        const void *peer=N3_RTCP_PEER_PTR;
        if (sock>=0 && peer) {
            uint8_t reply[16]={0x88,204,0,3,0,0,0,1,'N','3','H','Z',ring?2:1,(uint8_t)word,(uint8_t)fps,0};
            (void)n3_lwip_sendto(sock,reply,16,0,peer,16);
        }
    }
}
static uint32_t g_motion_last_ms = 0;
static uint32_t g_boot_start_ms = 0;
static uint32_t g_power_on_ms = 0;
static int g_boot_active = 0;
static int g_wing_anim_from = -152;
static uint32_t g_wing_anim_ms = 0;
static int g_wing_cur_off = -152;

static int g_disp_spd_x16 = -1;
static int g_drawn_spd = -1;
static int g_disp_soc_w_x16 = -1;
static int g_drawn_soc_w = -1;
static int g_last_soc = -99;

static int g_last_gear_code = -999;
static int shift_hold;
static uint32_t g_gear_anim_ms, shift_started;

static int g_last_range = -999;
static uint32_t g_last_clock_min = 0xFFFFFFFFu;
static int g_last_tcs = -99;
static int g_last_cp = -1;
static uint32_t g_last_ind_mask = 0xFFFFFFFFu;
static int g_tt_rail_y = -32;
static int g_tt_rail_w = 0;
static int g_tt_tl_opa = 0, g_tt_tr_opa = 0;
static int g_tt_tl_x = 500, g_tt_tr_x = 500;
static const char *g_tt_slot_src[4];
static uint8_t g_tt_slot_kind[4], g_tt_slot_opa[4];
static int g_tt_slot_cnt = 0;

static uint32_t g_radar_phase = 0;
static int g_glow_l_cur = 0, g_glow_r_cur = 0;
static int g_glow_l_src = 0, g_glow_r_src = 0;

static uint32_t g_toast_start_ms = 0;
static int g_toast_active = 0;
static int g_toast_last_y = -34;

/* ---------- Integer Easing & Color Helpers ---------- */
static int ease_out_cubic(int t256) {
    if (t256 <= 0) return 0;
    if (t256 >= 256) return 256;
    int inv = 256 - t256;
    int inv3 = (inv * inv * inv) >> 16;
    return 256 - inv3;
}

static int ease_out_back(int t256) {
    if (t256 <= 0) return 0;
    if (t256 >= 256) return 256;
    int inv = t256 - 256;
    int inv2 = (inv * inv) >> 8;
    int inv3 = (inv2 * inv) >> 8;
    int res = 256 + ((602 * inv3) >> 8) + ((346 * inv2) >> 8);
    if (res > 282) res = 282;
    return res;
}

static uint32_t lerp_rgb(uint32_t c0, uint32_t c1, int t256) {
    if (t256 <= 0) return c0;
    if (t256 >= 256) return c1;
    int r0 = (int)((c0 >> 16) & 0xFFu), g0 = (int)((c0 >> 8) & 0xFFu), b0 = (int)(c0 & 0xFFu);
    int r1 = (int)((c1 >> 16) & 0xFFu), g1 = (int)((c1 >> 8) & 0xFFu), b1 = (int)(c1 & 0xFFu);
    uint32_t r = (uint32_t)(r0 + (((r1 - r0) * t256) >> 8));
    uint32_t g = (uint32_t)(g0 + (((g1 - g0) * t256) >> 8));
    uint32_t b = (uint32_t)(b0 + (((b1 - b0) * t256) >> 8));
    return (r << 16) | (g << 8) | b;
}

static uint32_t wave_smooth_255(uint32_t phase256) {
    uint32_t p = phase256 & 255u;
    uint32_t x = (p < 128u) ? (p * 2u) : ((255u - p) * 2u);
    return (x * x * (765u - 2u * x)) / (255u * 255u * 3u);
}

/* ---------- Minimal LVGL Helpers ---------- */
static void clear_interactive_flags(lv_obj_t *obj) {
    n3_lv_object *o = (n3_lv_object *)obj;
    o->flags &= ~(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
}

static void set_radius(lv_obj_t *obj, uint32_t r) {
    lv_obj_set_local_style_prop(obj, AOS_STYLE_RADIUS, r, LV_PART_MAIN);
    lv_obj_set_local_style_prop(obj, AOS_STYLE_CLIP_CORNER, r ? 1u : 0u, LV_PART_MAIN);
}

static void place(lv_obj_t *obj, int32_t x, int32_t y) {
    if (!obj) return;
    lv_obj_set_local_style_prop(obj, LV_STYLE_ALIGN, 0u, LV_PART_MAIN);
    n3_lv_set_pos(obj, x, y);
}

static lv_obj_t *make_box(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h,
                          uint32_t bg, uint8_t bg_opa, uint32_t radius,
                          int32_t bw, uint32_t bc, uint8_t b_opa) {
    if (!parent) return NULL;
    lv_obj_t *o = lv_obj_create(parent);
    if (!o) return NULL;
    clear_interactive_flags(o);
    n3_lv_set_pad_all(o, 0);
    set_radius(o, radius);
    n3_lv_set_bg_color(o, bg, bg_opa);
    n3_lv_set_border(o, bw, bc, b_opa);
    n3_lv_set_size(o, w, h);
    place(o, x, y);
    return o;
}

static lv_obj_t *make_img(lv_obj_t *parent, int32_t x, int32_t y, const void *src) {
    if (!parent) return NULL;
    lv_obj_t *im = lv_image_create(parent);
    if (!im) return NULL;
    clear_interactive_flags(im);
    n3_lv_set_pad_all(im, 0);
    n3_lv_set_bg_color(im, 0x000000u, 0u);
    n3_lv_set_border(im, 0, 0x000000u, 0u);
    if (src) lv_image_set_src(im, src);
    place(im, x, y);
    return im;
}

/* 1945 lv_display_create: 0x401b4b78..94 sets the 20 ms refresh timer.
 * lv_timer_ready schedules dispatch in the normal GUI loop. Never call flush
 * recursively or write to the DE registers while stock owns the buffers. */
static int wake_refresh;
static void request_refresh(void) {
    uintptr_t d=*(volatile uint32_t *)0x404a6d9cu;
    if((d&3u) || d<0x40300000u || d>0x4065fc00u) return;
    uintptr_t t=*(volatile uint32_t *)(d+0x2f8u);
    if((t&3u) || t<0x40300000u || t>0x4065ffe0u) return;
    volatile uint32_t *timer=(volatile uint32_t *)t;
    if(timer[2]==0x401b3ed0u && timer[3]==d && timer[0]==20u)
        ((void (*)(uintptr_t))0x401cb92cu)(t);
}

static lv_obj_t *badge_img;
static int badge_id=-1, badge_x, badge_y;
static void show_badge(int id,int x,int y) {
    if (!badge_img) return;
    if(id!=badge_id){
        static char path[]=PFX "v39_0.png";
        if(id>=0 && id<=7) path[sizeof(PFX)-1+4]=(char)('0'+id);
        const char *src=id<0?NULL:id==15?PFX "v39_19.png":path;
        const void *old=lv_image_get_src(badge_img);
        if(old) lv_image_cache_drop(old);
        lv_image_set_src(badge_img,src);
        if(id>=6) lv_obj_set_local_style_prop(badge_img,AOS_STYLE_IMAGE_OPA,255u,LV_PART_MAIN);
        badge_id=id;
        badge_x=-1;
    }
    if(id<0) {x=500;y=0;}
    if(x!=badge_x || y!=badge_y){ place(badge_img,x,y);badge_x=x;badge_y=y; }
}
#include "ge2d_accel.h"
#include "de_dual_layer.h"
#include "ge2d_selftest.h"
#include "gear_fx.h"

static void __attribute__((noinline)) asuka_fx_stop(void) {
    shift_hold=0;
}
#include "fps_governor.h"
static int intro_visible;
static unsigned theme_rate(unsigned src) {
    unsigned limit=wallpaper_limit && wallpaper_limit<src ? wallpaper_limit : src;
    return fps_gov_effective(limit,0);
}
#include "router.h"
#include "ve_surface.h"
#include "theme_engine.h"
static void theme_net_before_swap(void);
#include "theme_net.h"
static int g_custom_theme_rendering = 0;

static __attribute__((used, noinline)) uint32_t asuka_os3_pp_snap_navi(void) {
    return asuka_de_pp_snapshot((uint32_t)(uintptr_t)N3_NAVI_FRAME_BUF, 480u, 272u);
}

static __attribute__((used, noinline)) int asuka_os3_de_present_navi(uint32_t snapshot) {
    return asuka_de_vi_present_rgb565(snapshot,480u,272u,1);
}

/* ---------- String Formatters (No sprintf/libc) ---------- */
static char *put_uint(char *p, unsigned v) {
    char tmp[10];
    int n = 0;
    do { tmp[n++] = (char)('0' + (v % 10u)); v /= 10u; } while (v && n < 10);
    while (n > 0) *p++ = tmp[--n];
    return p;
}

static char *put_str(char *p, const char *s) {
    while (*s) *p++ = *s++;
    return p;
}

static void fmt_clock(char *out, uint32_t ts) {
    if (ts == 0u || ts == 0xFFFFFFFFu) {
        put_str(out, "--:--");
        out[5] = '\0';
        return;
    }
    uint32_t sec_day = (ts + 28800u) % 86400u;
    uint32_t hh = sec_day / 3600u;
    uint32_t mm = (sec_day % 3600u) / 60u;
    out[0] = (char)('0' + (hh / 10u));
    out[1] = (char)('0' + (hh % 10u));
    out[2] = ':';
    out[3] = (char)('0' + (mm / 10u));
    out[4] = (char)('0' + (mm % 10u));
    out[5] = '\0';
}

static void fmt_kw_signed(char *out, int kw_d10) {
    char *p = out;
    if (kw_d10 < 0) { *p++ = '-'; kw_d10 = -kw_d10; }
    if (kw_d10 > 999) kw_d10 = 999;
    p = put_uint(p, (unsigned)(kw_d10 / 10));
    *p++ = '.';
    *p++ = (char)('0' + (kw_d10 % 10));
    p = put_str(p, " kW");
    *p = '\0';
}

#include "../os2_v35/power_arc.h"

static void fmt_range(char *out, int km) {
    if (km < 0) { put_str(out, "-- km")[0] = '\0'; return; }
    if (km > 999) km = 999;
    char *p = put_uint(out, (unsigned)km);
    p = put_str(p, " km");
    *p = '\0';
}

/* ---------- Real Vehicle Data Mapping ---------- */
static int map_gear_index(int32_t gear) {
    switch (gear) {
        case 0: return 0; /* ECO */
        case 3: return 1; /* ASSIST */
        case 4: return 2; /* X1 */
        case 5: return 3; /* X2 */
        case 7: return 4; /* DRIVE */
        case 8: return 5; /* SPORT */
        default: return 6;
    }
}

static uint32_t soc_bar_color(int soc) {
    if (soc > 40) return 0x46EE96u;
    if (soc > 20) return 0xFFB030u;
    return 0xFF3E2Cu;
}

static uint32_t seen_ts, arrival;
static int has_frame;
static int read_carwithin_state(int *proj_live_out) {
    int32_t nav = n3_get_exchanged_data(N3_PROP_BT_NAVI_STATUS);
    int32_t rdy = n3_get_exchanged_data(N3_PROP_NAVI_FRAME_RDY);
    int dirty = (N3_NAVI_FRAME_DIRTY != 0u) ? 1 : 0;

    uint32_t ts = N3_NAVI_FRAME_TS_MS, now = N3_RT_TICK_MS;
    if (nav <= 0 && rdy <= 0) {
        has_frame = 0;
        if (!dirty) seen_ts = ts;
    } else if (dirty && (!has_frame || ts != seen_ts)) {
        /* P1 Race Fix: Only latch frame arrival after 0x4003651C finishes memcpy & sets dirty=1 */
        seen_ts = ts;
        arrival = now;
        has_frame = 1;
    }
    int live = has_frame && ((now - arrival) <= 5500u);
    if (proj_live_out) *proj_live_out = live;
    if (live) return 2;
    /* A BLE connection alone is not a CarPlay session. */
    return 0;
}

static int cover_ring;
#include "trip_stats.h"
#include "os39_meta.h"
#include "hud.h"
static int read_range_km(void) {
    int32_t rem01 = n3_get_exchanged_data(N3_PROP_REMAIN_MILEAGE);
    if (rem01 < 0 || rem01 == 0xFFFF) return -1;
    if (rem01 > 9998) return 999;
    return (int)((rem01 + 5) / 10);
}

/* ---------- Dual-Protocol 24GHz Radar UART Parser (HLK-LD2451 + N3-RADAR) ---------- */
static uint8_t g_rx_state = 0;
static uint8_t g_rx_buf[64];
static uint16_t g_rx_len = 0;
static uint16_t g_rx_pos = 0;
static int g_radar_ever_linked = 0;

static uint8_t dist_to_level(uint16_t dist_dm) {
    if (dist_dm == 0xFFFFu || dist_dm > 250u) return 0u;
    if (dist_dm <= 150u) return 2u;
    return 1u;
}

static void apply_ld2451_payload(const uint8_t *p, uint16_t len, uint32_t now_ms) {
    if (len < 2u) { AOS_IPC->uart.rx_frames_err++; return; }
    uint8_t count = p[0];
    if (p[1] > 1u || count > 12u || (uint16_t)(2u + count * 5u) != len) {
        AOS_IPC->uart.rx_frames_err++;
        return;
    }
    uint16_t min_l_dm = 0xFFFFu, min_r_dm = 0xFFFFu;
    uint8_t spd_l = 0u, spd_r = 0u;
    for (uint8_t i = 0; i < count; i++) {
        const uint8_t *t = p + 2u + i * 5u;
        int angle = (int)t[0] - 128;
        uint16_t dm = (uint16_t)t[1] * 10u;
        uint8_t dir = t[2];
        uint8_t spd = t[3];
        if (dir > 1u || dm > 1000u) { AOS_IPC->uart.rx_frames_err++; return; }
        if (dir != 1u || dm == 0u || dm > 250u) continue;
        if (angle <= 5 && dm < min_l_dm) { min_l_dm = dm; spd_l = spd; }
        if (angle >= -5 && dm < min_r_dm) { min_r_dm = dm; spd_r = spd; }
    }
    AOS_IPC->radar.left_dist_dm  = min_l_dm;
    AOS_IPC->radar.right_dist_dm = min_r_dm;
    AOS_IPC->radar.left_level    = dist_to_level(min_l_dm);
    AOS_IPC->radar.right_level   = dist_to_level(min_r_dm);
    AOS_IPC->left_speed_kmh      = spd_l;
    AOS_IPC->right_speed_kmh     = spd_r;
    AOS_IPC->radar.last_rx_ms    = now_ms;
    AOS_IPC->radar_source        = 2u;
    AOS_IPC->uart.rx_frames_ok++;
}

static void apply_n3radar_payload(const uint8_t *p, uint16_t len, uint32_t now_ms) {
    if (len < 6u || len > 8u || p[0] > 2u || p[1] > 2u) { AOS_IPC->uart.rx_frames_err++; return; }
    uint16_t l_dm = (uint16_t)p[2] | ((uint16_t)p[3] << 8);
    uint16_t r_dm = (uint16_t)p[4] | ((uint16_t)p[5] << 8);
    if ((p[0] && (!l_dm || l_dm > 998u)) || (p[1] && (!r_dm || r_dm > 998u))) {
        AOS_IPC->uart.rx_frames_err++;
        return;
    }
    AOS_IPC->radar.left_level    = (p[0] > 2u) ? 2u : p[0];
    AOS_IPC->radar.right_level   = (p[1] > 2u) ? 2u : p[1];
    AOS_IPC->radar.left_dist_dm  = l_dm;
    AOS_IPC->radar.right_dist_dm = r_dm;
    AOS_IPC->left_speed_kmh      = (len >= 7u) ? p[6] : 0u;
    AOS_IPC->right_speed_kmh     = (len >= 8u) ? p[7] : 0u;
    AOS_IPC->radar.last_rx_ms    = now_ms;
    AOS_IPC->radar_source        = 3u;
    AOS_IPC->uart.rx_frames_ok++;
}

static void __attribute__((unused)) uart_feed_byte(uint8_t b, uint32_t now_ms) {
    switch (g_rx_state) {
        case 0:
            if (b == 0xF4u) g_rx_state = 1;
            else if (b == 0xAAu) g_rx_state = 20;
            break;
        case 1: g_rx_state = (b == 0xF3u) ? 2 : (b == 0xF4u ? 1 : (b == 0xAAu ? 20 : 0)); break;
        case 2: g_rx_state = (b == 0xF2u) ? 3 : 0; break;
        case 3: g_rx_state = (b == 0xF1u) ? 4 : 0; break;
        case 4: g_rx_len = b; g_rx_state = 5; break;
        case 5:
            g_rx_len |= ((uint16_t)b << 8);
            if (g_rx_len >= 2u && g_rx_len <= 64u) { g_rx_pos = 0; g_rx_state = 6; }
            else { AOS_IPC->uart.rx_frames_err++; g_rx_state = 0; }
            break;
        case 6:
            g_rx_buf[g_rx_pos++] = b;
            if (g_rx_pos >= g_rx_len) g_rx_state = 7;
            break;
        case 7:  g_rx_state = (b == 0xF8u) ? 8 : 0; if (!g_rx_state) AOS_IPC->uart.rx_frames_err++; break;
        case 8:  g_rx_state = (b == 0xF7u) ? 9 : 0; if (!g_rx_state) AOS_IPC->uart.rx_frames_err++; break;
        case 9:  g_rx_state = (b == 0xF6u) ? 10 : 0; if (!g_rx_state) AOS_IPC->uart.rx_frames_err++; break;
        case 10:
            if (b == 0xF5u) apply_ld2451_payload(g_rx_buf, g_rx_len, now_ms);
            else AOS_IPC->uart.rx_frames_err++;
            g_rx_state = 0;
            break;
        case 20: g_rx_state = (b == 0x55u) ? 21 : (b == 0xAAu ? 20 : 0); break;
        case 21:
            g_rx_len = b;
            if (g_rx_len >= 6u && g_rx_len <= 32u) { g_rx_pos = 0; g_rx_state = 22; }
            else { AOS_IPC->uart.rx_frames_err++; g_rx_state = 0; }
            break;
        case 22:
            g_rx_buf[g_rx_pos++] = b;
            if (g_rx_pos >= g_rx_len) g_rx_state = 23;
            break;
        case 23: {
            uint8_t x = (uint8_t)g_rx_len;
            for (uint16_t i = 0; i < g_rx_len; i++) x ^= g_rx_buf[i];
            if (x == b) apply_n3radar_payload(g_rx_buf, g_rx_len, now_ms);
            else AOS_IPC->uart.rx_frames_err++;
            g_rx_state = 0;
            break;
        }
        default: g_rx_state = 0; break;
    }
}

static int uart_radar_poll(uint32_t now_ms) {
    (void)now_ms;
    uint32_t before_ok = AOS_IPC->uart.rx_frames_ok;
#ifdef ASUKA_QEMU
    uint32_t base = AOS_IPC->hw_uart_base;
    if (base == 0x18710000u || base == 0x18711000u) {
        volatile uint32_t *rbr = (volatile uint32_t *)(base + 0x00u);
        volatile uint32_t *lsr = (volatile uint32_t *)(base + 0x14u);
        for (int n = 0; n < 64 && ((*lsr) & 1u); n++) {
            uart_feed_byte((uint8_t)((*rbr) & 0xFFu), now_ms);
        }
    }
    uint16_t head = AOS_IPC->uart.head;
    uint16_t tail = AOS_IPC->uart.tail;
    if (head >= UART_RING_SZ || tail >= UART_RING_SZ) {
        AOS_IPC->uart.head = 0u;
        AOS_IPC->uart.tail = 0u;
    } else {
        int budget = 112;
        while (tail != head && budget-- > 0) {
            uint8_t b = AOS_IPC->uart.buf[tail];
            tail = (uint16_t)((tail + 1u) % UART_RING_SZ);
            uart_feed_byte(b, now_ms);
        }
        AOS_IPC->uart.tail = tail;
    }
#endif
    if (AOS_IPC->uart.rx_frames_ok > before_ok && !g_radar_ever_linked) {
        g_radar_ever_linked = 1;
        return 1;
    }
    return 0;
}

static int radar_online(uint32_t now, uint32_t rx) {
#ifdef ASUKA_QEMU
    if (rx == 0xffffffffu) return 1;
#endif
    return rx && ((now - rx) <= 1500u);
}

static void compute_radar_snapshot(uint32_t now_ms, int *l_lvl, int *r_lvl, int *l_m, int *r_m) {
    uint32_t last_rx = AOS_IPC->radar.last_rx_ms;
    int alive = radar_online(now_ms, last_rx);
    *l_lvl = alive ? (int)AOS_IPC->radar.left_level : 0;
    *r_lvl = alive ? (int)AOS_IPC->radar.right_level : 0;
    if (*l_lvl > 2) *l_lvl = 2;
    if (*r_lvl > 2) *r_lvl = 2;
    uint16_t ld = AOS_IPC->radar.left_dist_dm;
    uint16_t rd = AOS_IPC->radar.right_dist_dm;
    *l_m = (ld < 999u) ? (int)((ld + 5u) / 10u) : 12;
    *r_m = (rd < 999u) ? (int)((rd + 5u) / 10u) : 12;
}

/* High temperature remains visible above projection. */
static void intro_stop(void);
static int critical_hot;
static void paint_toast(const char *msg, uint32_t accent_rgb, uint32_t now_ms) {
    if (!g_ui.toast_box || !g_ui.toast_img || !g_ui.toast_bar) return;
    if (intro_visible) intro_stop();
    argb_draw_text(&toast_fld, msg, 0xFFF4ECu, 1);
    lv_image_set_src(g_ui.toast_img, &toast_fld);
    n3_lv_set_border(g_ui.toast_box, 1, accent_rgb, 225u);
    n3_lv_set_bg_color(g_ui.toast_bar, accent_rgb, 255u);
    g_toast_start_ms = now_ms;
    g_toast_active = 1;
}

static void trigger_toast(const char *msg, uint32_t accent_rgb, uint32_t now_ms) {
    if (!critical_hot && !g_was_proj && !g_ota_visible) paint_toast(msg,accent_rgb,now_ms);
}

static int g_ota_trial_boot = -1;   /* -1=unchecked, 0=normal, 1=trial boot (upgrade_available=="1") */

/* ---------- P0-B Restored Stock Backend Non-UI Side Effects ---------- */
static void pump_stock_backend_side_effects(uint32_t now_ms, int powered) {
    /* 1. Pump stock UART/CAN event queue & retry manager *(0x403806CC)->slot_10 (0x40048D3A) */
    void *const *uart_vt = N3_UART_EVT_MGR_PTR;
    if (uart_vt) {
        uintptr_t p = (uintptr_t)uart_vt;
        /* Only call when pointing to valid firmware memory (stock 0x4036BE94) */
        if (p >= 0x40000000u && p < 0x40660000u && uart_vt[4]) {
            ((n3_uart_evt_tick_fn)uart_vt[4])(now_ms);
        }
    }
    /* 2. Stock periodic timer pump 0x4002D8AA (0x40048D46) + power-on VCU queries (0x4003110C / 0x400311C2) */
    n3_periodic_2d8aa(now_ms);
    n3_vcu_req_3110c();
    n3_vcu_ts_heartbeat(0);

    /* 3. Stock 300ms VCU register read-poll (0x40048E2A -> 0x40031260: polls 0xF2/0xFB/0xF3 while powered,
     * plus bounded post-OTA trial-boot poll during first 8s so hot-rebooted TFT recovers power_on_mode). */
    static uint32_t last_vcu_poll_ms = 0;
    if ((powered && (now_ms - last_vcu_poll_ms) > 300u) ||
        (g_ota_trial_boot == 1 && !powered && now_ms < 8000u && (now_ms - last_vcu_poll_ms) > 500u)) {
        last_vcu_poll_ms = now_ms;
        n3_vcu_poll_31260();
    }

    /* 4. Stock Wi-Fi connect status sync (0x4004888E -> 0x4002745E) */
    static int last_wifi = -1;
    int w = n3_wifi_is_connected() ? 2 : 0;
    if (w != last_wifi) {
        n3_set_exchanged_data(N3_PROP_WIFI_CONN_STATUS, w);
        last_wifi = w;
    }

    /* 5. Stock all_key_status (0x0520A302) unpack (0x400488B2..0x40048936) */
    static int32_t last_all_k = -1;
    int32_t ak = n3_get_exchanged_data(N3_PROP_ALL_KEY_STATUS);
    if (ak >= 0 && ak != last_all_k) {
        n3_set_exchanged_data(N3_PROP_UP_KEY_STATUS,   (ak >> 0) & 1);
        n3_set_exchanged_data(N3_PROP_DOWN_KEY_STATUS, (ak >> 1) & 1);
        n3_set_exchanged_data(N3_PROP_MID_KEY_STATUS,  (ak >> 2) & 1);
        n3_set_exchanged_data(N3_PROP_SOS_KEY_STATUS,  (ak >> 3) & 1);
        last_all_k = ak;
    }

    /* 6. Stock sos_all_status (0x04C09801) unpack (0x40048946..0x4004898A) */
    static int32_t last_sos = -1;
    int32_t sos = n3_get_exchanged_data(N3_PROP_SOS_ALL_STATUS);
    if (sos >= 0 && sos != last_sos) {
        n3_set_exchanged_data(N3_PROP_SOS_STATE, sos & 1);
        n3_set_exchanged_data(N3_PROP_SOS_ICON_WORK, (sos >> 1) & 3);
        if ((sos >> 1) & 1) n3_set_exchanged_data(N3_PROP_SOS_CALL_STATE, 1);
        last_sos = sos;
    }

    /* 7. Stock post_tick update_vehicle_devid (0x401A8C56, internally 5s rate-limited until synced) */
    n3_update_devid();
}

/* ---------- Build Clean-Slate LVGL Tree (Once on Boot, Full NULL Guards) ---------- */
_Static_assert(sizeof(aos_ipc_t) == 160, "unexpected IPC size");
_Static_assert(N3_NAVI_FRAME_BYTES == 480 * 272 * 2, "frame geometry");

#include "custom_boot.h"

static int g_asuka_romfs_state = 0; /* 0=unmounted, 1=mounted, -1=missing/recovery */

static int check_ota_trial_boot(void) {
    if (g_ota_trial_boot >= 0) return g_ota_trial_boot;
    g_ota_trial_boot = 0;
    if (n3_fw_env_open() == 0) {
        const char *ua = n3_fw_getenv("upgrade_available");
        if (ua != NULL && ua[0] == '1' && ua[1] == '\0') g_ota_trial_boot = 1;
        n3_fw_env_close();
    }
    return g_ota_trial_boot;
}

static int ensure_asuka_romfs_mounted(lv_obj_t *scr) {
    if (g_asuka_romfs_state == 1) return 1;
    if (g_asuka_romfs_state < 0) return 0;

    int is_trial = check_ota_trial_boot();
    int32_t slot = n3_lv_fs_romfs_mount(ASUKA_ROMFS_FILE, ASUKA_ROMFS_VOL, 128);
    if (slot >= 0) {
        g_asuka_romfs_state = 1;
        /* On first boot right after OTA slot switch, notify VCU 0x0C00 (upgrade ended) */
        if (is_trial && N3_TFT_UPG_TIMER_PTR == NULL) n3_tft_upgrade_setup();
        return 1;
    }

    /* Pre-commit trial-boot fail-safe: if upgrade_available == "1", reboot immediately
     * BEFORE stock main()'s 25-second aic_ota_status_update() commits this slot,
     * letting SPL bootlimit=5 roll back automatically to untouched Stock 1945! */
    if (is_trial) {
        n3_system_reboot(1);
        return 0;
    }

    /* Non-trial fallback: show ROMFS-free in-RAM recovery notice while TCP 16868 stays online */
    g_asuka_romfs_state = -1;
    n3_lv_set_bg_color(scr, 0x10080Au, 255u);
    lv_obj_t *card = make_box(scr, 40, 76, 400, 120, 0x1C1014u, 250u, 12, 2, 0xFF4E26u, 255u);
    if (card) {
        argb_draw_text(&ota_title_fld, "ASUKA ASSET MISSING", 0xFF7040u, 1);
        argb_draw_text(&ota_sub_fld, "REFLASH VIA WIFI 16868", 0xF2F5FAu, 1);
        (void)make_img(card, 88, 34, &ota_title_fld);
        (void)make_img(card, 88, 66, &ota_sub_fld);
    }
    return 0;
}

static int build_ui_once(void) {
    if (g_ui_built) return 1;
    lv_obj_t *scr = lv_display_get_screen_active(NULL);
    lv_obj_t *top = lv_display_get_layer_top(NULL);
    if (!scr || !top) return 0;
    if (!ensure_asuka_romfs_mounted(scr)) return 0;

    n3_lv_set_bg_color(scr, 0x000000u, 255u);
    n3_lv_set_pad_all(scr, 0);

    static lv_obj_t *divider[4];
    if (!g_ui.root) g_ui.root=make_box(scr, 0, 0, 480, 272, 0x000000u, 255u, 0, 0, 0, 0);
    if (!g_ui.root) return 0;

    if (!g_ui.paper_left) g_ui.paper_left=make_img(g_ui.root,500,0,NULL);
    if (!g_ui.paper_right) g_ui.paper_right=make_img(g_ui.root,500,0,NULL);
    if (!g_ui.paper_left || !g_ui.paper_right) return 0;
    if (!g_ui.bg_img) g_ui.bg_img=make_img(g_ui.root, 500, 0, NULL);
    if (!g_ui.carwithin_img) g_ui.carwithin_img=make_img(g_ui.root, 500, 0, &g_carwithin_dsc);
    if (!g_ui.left_wing) g_ui.left_wing=make_box(g_ui.root, -152, 6, 140, 260, 0x160C0Eu, 198u, 14, 1, 0xFF7638u, 175u);
    if (!g_ui.right_wing) g_ui.right_wing=make_box(g_ui.root,  486, 6, 140, 260, 0x160C0Eu, 198u, 14, 1, 0xFF7638u, 175u);
    if (!g_ui.bg_img || !g_ui.carwithin_img || !g_ui.left_wing || !g_ui.right_wing) return 0;

    n3_lv_set_size(g_ui.bg_img, 192, 272);
    lv_obj_set_local_style_prop(g_ui.bg_img, AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN);
    n3_lv_set_size(g_ui.carwithin_img, 480, 272);
    lv_obj_set_local_style_prop(g_ui.carwithin_img, AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN);

    /* Both layouts share live speed and mode objects. */
    if (!g_ui.speed_group) g_ui.speed_group=make_box(g_ui.root,500,0,140,110,0,0,0,0,0,0);
    if (!g_ui.speed_group) return 0;
    /* Left Wing */
    argb_draw_text(&clock_fld, "--:--", 0xF8F6F5u, 0);
    if (!g_ui.clock_img) g_ui.clock_img=make_img(g_ui.left_wing, 10, 9, &clock_fld);
    if (!g_ui.tcs_img) g_ui.tcs_img=make_img(g_ui.left_wing, 220, 0, PATH_TCS_ON);
    if (!g_ui.clock_img || !g_ui.tcs_img) return 0;
    lv_obj_set_local_style_prop(g_ui.tcs_img, AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN);

    for (int i = 0; i < 3; i++) {
        if (!g_ui.spd_dig[i]) g_ui.spd_dig[i]=make_img(g_ui.speed_group, 220, 0, PFX "s2_0.png");
        if (!g_ui.spd_dig[i]) return 0;
        lv_obj_set_local_style_prop(g_ui.spd_dig[i], AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN);
    }
    if (!g_ui.kmh_img) g_ui.kmh_img=make_img(g_ui.left_wing, 44, 128, PATH_KMH);
    if (!g_ui.kmh_img || (!divider[0] && !(divider[0]=make_box(g_ui.left_wing, 14, 149, 112, 1, 0xFFFFFFu, 44u, 0, 0, 0, 0)))) return 0;

    if (!g_ui.dial) g_ui.dial=make_img(g_ui.left_wing, 10, 157, &dial_fld);
    if (!g_ui.pwr_lbl) g_ui.pwr_lbl=make_img(g_ui.left_wing, 78, 160, PATH_PWR);
    if (!g_ui.kw_img) g_ui.kw_img=make_img(g_ui.left_wing, 66, 179, &kw_fld);
    if (!g_ui.dial || !g_ui.pwr_lbl || !g_ui.kw_img) return 0;
    if (!g_ui.pill_mode) g_ui.pill_mode=make_box(g_ui.root, 500, 212, 116, 34, 0xC83E28u, 235u, 9, 1, 0xFFFFFFu, 65u);
    if (!g_ui.mode_img) g_ui.mode_img=make_img(g_ui.pill_mode, 0, 0, MODE_PATHS[4]);
    if (!g_ui.pill_mode || !g_ui.mode_img) return 0;

    /* Right Wing */
    if (!g_ui.bat_lbl) g_ui.bat_lbl=make_img(g_ui.right_wing, 12, 10, PATH_BAT);
    argb_draw_text(&rng_fld, "-- km", 0xF2F5FAu, 2);
    if (!g_ui.rng_img) g_ui.rng_img=make_img(g_ui.right_wing, 80, 9, &rng_fld);
    if (!g_ui.bat_lbl || !g_ui.rng_img) return 0;
    for (int i = 0; i < 4; i++) {
        if (!g_ui.soc_dig[i]) g_ui.soc_dig[i]=make_img(g_ui.right_wing, 220, 0, SOC_OK_PATHS[0]);
        if (!g_ui.soc_dig[i]) return 0;
        lv_obj_set_local_style_prop(g_ui.soc_dig[i], AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN);
    }
    if (!g_ui.bar_soc_bg) g_ui.bar_soc_bg=make_box(g_ui.right_wing, 12, 76, 116, 8, 0x332428u, 225u, 4, 0, 0, 0);
    if (!g_ui.bar_soc_fg) g_ui.bar_soc_fg=make_box(g_ui.right_wing, 12, 76,   0, 8, 0x46EE96u, 245u, 4, 0, 0, 0);
    if (!g_ui.bar_soc_bg || !g_ui.bar_soc_fg || (!divider[1] && !(divider[1]=make_box(g_ui.right_wing, 14, 96, 112, 1, 0xFFFFFFu, 44u, 0, 0, 0, 0)))) return 0;

    if (!g_ui.cp_img) g_ui.cp_img=make_img(g_ui.right_wing,12,222,CP_PATHS[0]);
    if (!g_ui.cp_img) return 0;
    /* The right wing owns the lamps and is hidden during full-screen projection. */
    if (!lamp_row) lamp_row=make_box(g_ui.right_wing,10,108,120,100,0x100e10u,138u,12,0,0,0);
    if (!lamp_row) return 0;
    for(int i=0;i<4;i++) {
        if (!lamps[i]) lamps[i]=make_img(lamp_row,500,0,lamp_paths[i][0]);
        if (!lamps[i]) return 0;
    }
    if ((!divider[2] && !(divider[2]=make_box(lamp_row,59,10,1,80,0xffffffu,36u,0,0,0,0))) ||
        (!divider[3] && !(divider[3]=make_box(lamp_row,10,49,100,1,0xffffffu,36u,0,0,0,0)))) return 0;
    if (!hud) hud=make_box(g_ui.root,500,0,480,272,0,0,0,0,0,0);
    /* Isolated custom theme layer sits below top safety bar, intro, panel, and layer_top */
    theme_init(g_ui.root);
    if (!badge_img) badge_img=make_img(g_ui.root,500,0,NULL);
    if (!hud || !g_te.root || !badge_img) return 0;
    if (!g_ui.tt_turn_l) g_ui.tt_turn_l=make_img(g_ui.root, 500, 6, PATH_TT_TURN_L);
    if (!g_ui.tt_turn_r) g_ui.tt_turn_r=make_img(g_ui.root, 500, 6, PATH_TT_TURN_R);
    if (!g_ui.tt_rail) g_ui.tt_rail=make_box(g_ui.root, 240, -32, 40, 26, 0, 0, 0, 0, 0, 0);
    if (!g_ui.tt_turn_l || !g_ui.tt_turn_r || !g_ui.tt_rail) return 0;
    lv_obj_set_local_style_prop(g_ui.tt_turn_l, AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN);
    lv_obj_set_local_style_prop(g_ui.tt_turn_r, AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN);
    for (int i = 0; i < 4; i++) {
        if (!g_ui.tt_slot[i]) g_ui.tt_slot[i]=make_img(g_ui.tt_rail, 500, 0, NULL);
        if (!g_ui.tt_slot[i]) return 0;
        lv_obj_set_local_style_prop(g_ui.tt_slot[i], AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN);
        g_tt_slot_src[i] = NULL;
    }

    /* Top Layer: Zero-CMA Edge Glows (HUD/Radar only, ZERO on CarPlay) + Toast + P0-A OTA Overlay */
    if (!g_ui.glow_l) g_ui.glow_l=make_box(top, -24, 0, 12, 272, 0xFF3E2Cu, 0u, 0, 0, 0, 0);
    if (!g_ui.glow_r) g_ui.glow_r=make_box(top, 500, 0, 12, 272, 0xFF3E2Cu, 0u, 0, 0, 0, 0);
    if (!g_ui.toast_box) g_ui.toast_box=make_box(top, 163, -34, 154, 22, 0x1A0C10u, 222u, 8, 1, 0xFF5630u, 215u);
    if (!g_ui.toast_bar) g_ui.toast_bar=make_box(g_ui.toast_box, 5, 4, 3, 12, 0xFF5630u, 255u, 2, 0, 0, 0);
    if (!g_ui.toast_img) g_ui.toast_img=make_img(g_ui.toast_box, 6, 2, &toast_fld);
    if (!g_ui.glow_l || !g_ui.glow_r || !g_ui.toast_box || !g_ui.toast_bar || !g_ui.toast_img) return 0;
    argb_draw_text(&toast_fld, "UNIT-02 ONLINE", 0xFFF4ECu, 1);

    /* P0-A Full-Screen High-Priority OTA Overlay (hidden at x=500) */
    if (!g_ui.ota_box) g_ui.ota_box=make_box(top, 500, 0, 480, 272, 0x090E16u, 255u, 0, 0, 0, 0);
    if (!g_ui.ota_card) g_ui.ota_card=make_box(g_ui.ota_box, 70, 48, 340, 176, 0x141F2Cu, 255u, 14, 1, 0xFF5630u, 220u);
    if (!g_ui.ota_ico) g_ui.ota_ico=make_img(g_ui.ota_card, 153, 16, PATH_TT_OTA);
    if (!g_ui.ota_title_img) g_ui.ota_title_img=make_img(g_ui.ota_card, 58, 56, &ota_title_fld);
    if (!g_ui.ota_sub_img) g_ui.ota_sub_img=make_img(g_ui.ota_card, 58, 84, &ota_sub_fld);
    if (!g_ui.ota_bar_bg) g_ui.ota_bar_bg=make_box(g_ui.ota_card, 40, 126, 260, 14, 0x263240u, 255u, 7, 0, 0, 0);
    if (!g_ui.ota_bar_fg) g_ui.ota_bar_fg=make_box(g_ui.ota_card, 40, 126,   0, 14, 0x57E6C1u, 255u, 7, 0, 0, 0);
    if (!g_ui.ota_box || !g_ui.ota_card || !g_ui.ota_ico || !g_ui.ota_title_img || !g_ui.ota_sub_img || !g_ui.ota_bar_bg || !g_ui.ota_bar_fg) return 0;

    /* Boot Password UI Overlay (hidden at x=500; reuses ota_title_fld / ota_sub_fld) */
    if (!g_ui.pwd_box) g_ui.pwd_box=make_box(top, 500, 0, 480, 272, 0x090E16u, 255u, 0, 0, 0, 0);
    if (!g_ui.pwd_card) g_ui.pwd_card=make_box(g_ui.pwd_box, 40, 34, 400, 204, 0x141F2Cu, 255u, 14, 1, 0xFF5630u, 220u);
    if (!g_ui.pwd_title_img) g_ui.pwd_title_img=make_img(g_ui.pwd_card, 88, 22, &ota_title_fld);
    if (!g_ui.pwd_sub_img) g_ui.pwd_sub_img=make_img(g_ui.pwd_card, 88, 160, &ota_sub_fld);
    if (!g_ui.pwd_box || !g_ui.pwd_card || !g_ui.pwd_title_img || !g_ui.pwd_sub_img) return 0;
    for (int i = 0; i < 6; i++) {
        if (!g_ui.pwd_slot[i]) g_ui.pwd_slot[i]=make_box(g_ui.pwd_card, 500, 68, 46, 60, 0x0C131Du, 255u, 10, 2, 0x334458u, 230u);
        if (!g_ui.pwd_slot[i]) return 0;
        if (!g_ui.pwd_dig[i]) g_ui.pwd_dig[i]=make_img(g_ui.pwd_slot[i], 500, 12, SOC_OK_PATHS[0]);
        if (!g_ui.pwd_dot[i]) g_ui.pwd_dot[i]=make_box(g_ui.pwd_slot[i], 15, 28, 16, 3, 0x6A7A90u, 220u, 2, 0, 0, 0);
        if (!g_ui.pwd_dig[i] || !g_ui.pwd_dot[i]) return 0;
        lv_obj_set_local_style_prop(g_ui.pwd_dig[i], AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN);
    }

    theme_restore_on_boot();
    intro_init(g_ui.root);
    g_ui_built = 1;
    N3_CUSTOM_STATUS->overlay_ok = 1u;
    N3_CUSTOM_STATUS->badge_ptr = (uint32_t)(uintptr_t)g_ui.root;
    N3_CUSTOM_STATUS->label_ptr = (uint32_t)(uintptr_t)top;
    return 1;
}

/* ---------- Hardware Backlight & Display Power Control ---------- */
static int allow_local_pwm;
static void update_hardware_display(int powered, uint32_t now_ms) {
    if (!powered) {
        /* Match stock 0x40048A72: force PWM backlight duty to 0% BEFORE disabling
         * aicfb so approach/standby wake never leaves the LCD backlight glowing.
         * Defer AICFB_POWEROFF during the first 2.5s of boot (matching stock 1945
         * power-off debounce) so hot OTA reboots never glitch the LCD panel. */
        if (g_hw_pwm_pct != 0) {
            n3_pwm_backlight_set(0);
            g_hw_pwm_pct = 0;
        }
        if (g_hw_disp_on != 0 && (g_hw_disp_on == 1 || now_ms >= 2500u)) {
            n3_display_enable(0);
            g_hw_disp_on = 0;
        }
        return;
    }
    if (g_hw_disp_on != 1) {
        n3_display_enable(1);
        g_hw_disp_on = 1;
    }
    int32_t br = n3_get_exchanged_data(N3_PROP_BRIGHTNESS);
    if (br < 0) br = 80;       /* Bus error fallback only */
    else if (br == 0) br = 80; /* Cold-start uninitialized fallback */
    if (br < 10) br = 10;
    if (br > 100) br = 100;
    unsigned manual=(page==4 && depth==OPTION_PICKER && option_id==23)?(unsigned)cursor:brightness;
    if(allow_local_pwm && manual && manual<=4 && !g_ota_visible && !g_offchg_active)br=20+20*manual;
    if ((int)br != g_hw_pwm_pct) {
        n3_pwm_backlight_set(br);
        g_hw_pwm_pct = (int)br;
    }
}

/* ---------- Digit Renderers (Per-Slot Diff Cached) ---------- */
static void draw_speed_digits(int spd, int valid) {
    static uint8_t s_src[3];
    static int16_t s_x[3] = { -1, -1, -1 }, s_y[3] = { -1, -1, -1 };
    static int8_t  s_opa[3] = { -1, -1, -1 };
    if (!valid) {
        for (int i = 0; i < 3; i++) {
            if (s_x[i] != 220 || s_y[i] != 0) { place(g_ui.spd_dig[i], 220, 0); s_x[i] = 220; s_y[i] = 0; }
            if (s_opa[i] != 0) { lv_obj_set_local_style_prop(g_ui.spd_dig[i], AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN); s_opa[i] = 0; }
        }
        return;
    }
    if (spd < 0) spd = 0;
    if (spd > 199) spd = 199;
    int digits[3], n = 0;
    if (spd >= 100) { digits[0] = spd / 100; digits[1] = (spd / 10) % 10; digits[2] = spd % 10; n = 3; }
    else if (spd >= 10) { digits[0] = spd / 10; digits[1] = spd % 10; n = 2; }
    else { digits[0] = spd; n = 1; }
    unsigned family=n==3;
    const uint8_t *ws   = (n == 3) ? AOS_SPD3_W : AOS_SPD2_W;
    const uint8_t *advs = (n == 3) ? AOS_SPD3_ADV : AOS_SPD2_ADV;
    int y = (n == 3) ? 16 : 0;
    int total_w = 0;
    for (int i = 0; i < n; i++) total_w += (i + 1 < n) ? (int)advs[digits[i]] : (int)ws[digits[i]];
    int x = (138 - total_w) / 2;
    for (int i = 0; i < 3; i++) {
        if (i < n) {
            unsigned src=1+family*11+digits[i];
            if (s_src[i] != src) { lv_image_set_src(g_ui.spd_dig[i],classic_digit(family,digits[i])); s_src[i] = src; }
            if (s_x[i] != x || s_y[i] != y) { place(g_ui.spd_dig[i], x, y); s_x[i] = (int16_t)x; s_y[i] = (int16_t)y; }
            if (s_opa[i] != 1) { lv_obj_set_local_style_prop(g_ui.spd_dig[i], AOS_STYLE_IMAGE_OPA, 255u, LV_PART_MAIN); s_opa[i] = 1; }
            x += (int)advs[digits[i]];
        } else {
            if (s_x[i] != 220 || s_y[i] != 0) { place(g_ui.spd_dig[i], 220, 0); s_x[i] = 220; s_y[i] = 0; }
            if (s_opa[i] != 0) { lv_obj_set_local_style_prop(g_ui.spd_dig[i], AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN); s_opa[i] = 0; }
        }
    }
}

static void draw_soc_digits(int soc, int valid) {
    static uint8_t s_src[4];
    static int16_t s_x[4] = { -1, -1, -1, -1 };
    static int8_t  s_opa[4] = { -1, -1, -1, -1 };
    if (!valid) {
        for (int i = 0; i < 4; i++) {
            if (s_x[i] != 220) { place(g_ui.soc_dig[i], 220, 0); s_x[i] = 220; }
            if (s_opa[i] != 0) { lv_obj_set_local_style_prop(g_ui.soc_dig[i], AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN); s_opa[i] = 0; }
        }
        return;
    }
    if (soc < 0) soc = 0;
    if (soc > 100) soc = 100;
    unsigned family=soc>40?2:soc>20?3:4;
    int toks[4], n = 0;
    if (soc == 100) { toks[0] = 1; toks[1] = 0; toks[2] = 0; toks[3] = 10; n = 4; }
    else if (soc >= 10) { toks[0] = soc / 10; toks[1] = soc % 10; toks[2] = 10; n = 3; }
    else { toks[0] = soc; toks[1] = 10; n = 2; }
    int total_w = 0;
    for (int i = 0; i < n; i++) total_w += (i + 1 < n) ? (int)AOS_SOC_ADV[toks[i]] : (int)AOS_SOC_W[toks[i]];
    int x = (138 - total_w) / 2;
    for (int i = 0; i < 4; i++) {
        if (i < n) {
            unsigned src=1+family*11+toks[i];
            if (s_src[i] != src) { lv_image_set_src(g_ui.soc_dig[i],classic_digit(family,toks[i])); s_src[i] = src; }
            if (s_x[i] != x) { place(g_ui.soc_dig[i], x, 36); s_x[i] = (int16_t)x; }
            if (s_opa[i] != 1) { lv_obj_set_local_style_prop(g_ui.soc_dig[i], AOS_STYLE_IMAGE_OPA, 255u, LV_PART_MAIN); s_opa[i] = 1; }
            x += (int)AOS_SOC_ADV[toks[i]];
        } else {
            if (s_x[i] != 220) { place(g_ui.soc_dig[i], 220, 0); s_x[i] = 220; }
            if (s_opa[i] != 0) { lv_obj_set_local_style_prop(g_ui.soc_dig[i], AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN); s_opa[i] = 0; }
        }
    }
}

static int ring_layout, covered, special_mode, compact_gear;
static void position_readouts(int off) {
    if (ring_layout) {
        place(g_ui.speed_group,500,82);
        place(g_ui.pill_mode,500,222);
    } else {
        place(g_ui.speed_group,covered?500:6+off,48);
        place(g_ui.pill_mode,special_mode?500:(compact_gear?62:18)+off,218);
    }
}
static void update_wing_positions(int off) {
    if (off == g_wing_cur_off) return;
    position_readouts(off);
    place(g_ui.left_wing, ring_layout?500:6 + off, 6);
    place(g_ui.right_wing, ring_layout?500:334 - off, 6);
    g_wing_cur_off = off;
}

static void update_toast_anim(uint32_t now_ms, int force) {
    if (g_toast_active) {
        uint32_t el = critical_hot ? 200u : now_ms - g_toast_start_ms;
        int ty = -34;
        if (el < 180u) {
            int e = ease_out_cubic((int)((el * 256u) / 180u));
            ty = 12 - ((6 * e) >> 8);
        } else if (el < 1430u) {
            ty = 6;
        } else if (el < 1610u) {
            int e = ease_out_cubic((int)(((el - 1430u) * 256u) / 180u));
            ty = 6 + ((6 * e) >> 8);
        } else {
            ty = -34;
            g_toast_active = 0;
        }
        if (ty != g_toast_last_y) {
            place(g_ui.toast_box, 163, ty);
            g_toast_last_y = ty;
        }
    } else if (force && g_toast_last_y != -34) {
        place(g_ui.toast_box, 163, -34);
        g_toast_last_y = -34;
    }
}

/* Edge radar glows (HUD / Radar pages ONLY — strictly suppressed during CarPlay!) */
static void update_edge_radar_glows(int active, int l_lvl, int r_lvl, uint32_t w_in, int force) {
    int tgt_l = 0, tgt_r = 0;
    if (active) {
        tgt_l = (l_lvl >= 2) ? (int)(165u + (w_in * 90u) / 255u) : ((l_lvl == 1) ? (int)(92u + (w_in * 80u) / 255u) : 0);
        tgt_r = (r_lvl >= 2) ? (int)(165u + (w_in * 90u) / 255u) : ((r_lvl == 1) ? (int)(92u + (w_in * 80u) / 255u) : 0);
    }

    if (!active && force) {
        g_glow_l_cur = 0;
        g_glow_r_cur = 0;
    } else {
        int dl = tgt_l - g_glow_l_cur;
        if (dl != 0) g_glow_l_cur += (dl > 0) ? ((dl + 1) / 2) : ((dl - 2) / 3);
        if (tgt_l == 0 && g_glow_l_cur < 8) g_glow_l_cur = 0;

        int dr = tgt_r - g_glow_r_cur;
        if (dr != 0) g_glow_r_cur += (dr > 0) ? ((dr + 1) / 2) : ((dr - 2) / 3);
        if (tgt_r == 0 && g_glow_r_cur < 8) g_glow_r_cur = 0;
    }

    static int g_glow_l_shown = -1, g_glow_r_shown = -1;
    static uint32_t g_glow_l_col = 0u, g_glow_r_col = 0u;
    if (g_glow_l_cur > 0) {
        if (l_lvl > 0) g_glow_l_src = l_lvl;
        uint32_t col = (g_glow_l_src >= 2) ? 0xFF3E2Cu : 0xFFA82Au;
        int opa = ((g_glow_l_cur * 180) / 255) & ~3;
        if (g_glow_l_shown <= 0) place(g_ui.glow_l, 0, 0);
        if (opa != g_glow_l_shown || col != g_glow_l_col) {
            n3_lv_set_bg_color(g_ui.glow_l, col, (uint8_t)opa);
            g_glow_l_shown = opa;
            g_glow_l_col = col;
        }
    } else if (force || g_glow_l_src != 0 || g_glow_l_shown != 0) {
        place(g_ui.glow_l, -24, 0);
        n3_lv_set_bg_color(g_ui.glow_l, 0xFF3E2Cu, 0u);
        g_glow_l_src = 0;
        g_glow_l_shown = 0;
    }

    if (g_glow_r_cur > 0) {
        if (r_lvl > 0) g_glow_r_src = r_lvl;
        uint32_t col = (g_glow_r_src >= 2) ? 0xFF3E2Cu : 0xFFA82Au;
        int opa = ((g_glow_r_cur * 180) / 255) & ~3;
        if (g_glow_r_shown <= 0) place(g_ui.glow_r, 468, 0);
        if (opa != g_glow_r_shown || col != g_glow_r_col) {
            n3_lv_set_bg_color(g_ui.glow_r, col, (uint8_t)opa);
            g_glow_r_shown = opa;
            g_glow_r_col = col;
        }
    } else if (force || g_glow_r_src != 0 || g_glow_r_shown != 0) {
        place(g_ui.glow_r, 500, 0);
        n3_lv_set_bg_color(g_ui.glow_r, 0xFF3E2Cu, 0u);
        g_glow_r_src = 0;
        g_glow_r_shown = 0;
    }
}

/* P1 CMA Fix: Release Home full-screen wallpaper from LVGL CMA cache when off Home */
static int g_bg_live = 0;
static void release_bg_cache(void) {
    hide_hud();
    theme_hide();
    if (!g_ui.bg_img) return;
    place(g_ui.bg_img, 500, 0);
    lv_obj_set_local_style_prop(g_ui.bg_img, AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN);
    lv_image_set_src(g_ui.bg_img, NULL);
    place(g_ui.paper_left,500,0);
    place(g_ui.paper_right,500,0);
    lv_image_set_src(g_ui.paper_left,NULL);
    lv_image_set_src(g_ui.paper_right,NULL);
    lv_image_cache_drop(NULL);
    g_bg_live = 0;
}

/* ---------- P0-A Full OTA Upgrade Lifecycle Overlay & 5-Second Failure Cleanup ---------- */
static int update_ota_lifecycle(uint32_t now_ms) {
    int32_t raw_s = n3_get_exchanged_data(N3_PROP_TFT_UPG_STATUS);
    uint32_t raw = (raw_s > 0) ? (uint32_t)raw_s : 0u;
    if (raw == 0u) {
        if (g_ota_visible || g_ota_last_val != 0u || g_ota_err_t0 != 0u) {
            if (g_ota_visible) g_ota_need_hud_redraw = 1;
            g_ota_visible = 0;
            g_ota_last_val = 0u;
            g_ota_err_t0 = 0u;
            N3_OTA_VIEW_CACHE = 0u;
            N3_OTA_VIEW_T0 = 0u;
            if (g_ui_built) place(g_ui.ota_box, 500, 0);
        }
        return 0;
    }

    uint32_t pct  = raw & 0x7Fu;
    if (pct > 100u) pct = 100u;
    uint32_t step = (raw >> 7) & 0x1Fu;
    uint32_t err  = (raw >> 12) & 0x0Fu;

    /* Force stop CarPlay RTP cleanly if an OTA upgrade starts */
    if (g_ui_built && g_rtp_running) {
        void *ctx = N3_NAVI_VIDEO_CTX;
        if (ctx) (void)n3_navi_video_ctrl(ctx, 4);
        g_rtp_running = 0;
        g_was_proj = 0;
        place(g_ui.carwithin_img, 500, 0);
        lv_obj_set_local_style_prop(g_ui.carwithin_img, AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN);
    }

    if (raw != g_ota_last_val || !g_ota_visible) {
        g_ota_last_val = raw;
        N3_OTA_VIEW_CACHE = raw;
        g_ota_visible = 1;
        if (g_ui_built) {
            place(g_ui.ota_box, 0, 0);
            lv_obj_invalidate(g_ui.ota_box);
        }

        if (err != 0u) {
            /* Match stock 0x4003B3CC: arm 5000ms (0x1388) failure cleanup timer */
            if (g_ota_err_t0 == 0u) {
                g_ota_err_t0 = now_ms ? now_ms : 1u;
                N3_OTA_VIEW_T0 = g_ota_err_t0;
            }
            if (g_ui_built) {
                n3_lv_set_border(g_ui.ota_card, 1, 0xFF3E2Cu, 240u);
                n3_lv_set_bg_color(g_ui.ota_bar_fg, 0xFF3E2Cu, 255u);
                n3_lv_set_size(g_ui.ota_bar_fg, 260, 14);
                argb_draw_text(&ota_title_fld, "OTA UPGRADE FAILED", 0xFF5630u, 1);
                argb_draw_text(&ota_sub_fld,   "CHECK DEVICE STATUS", 0xE8EEF6u, 1);
            }
        } else {
            g_ota_err_t0 = 0u;
            N3_OTA_VIEW_T0 = 0u;
            if (g_ui_built) {
                n3_lv_set_border(g_ui.ota_card, 1, 0x57E6C1u, 225u);
                n3_lv_set_bg_color(g_ui.ota_bar_fg, 0x57E6C1u, 255u);
                n3_lv_set_size(g_ui.ota_bar_fg, (int32_t)((pct * 260u) / 100u), 14);
                if (step >= 6u) {
                    argb_draw_text(&ota_title_fld, "OTA FINALIZING", 0x57E6C1u, 1);
                    argb_draw_text(&ota_sub_fld,   "KEEP POWER STABLE", 0xE8EEF6u, 1);
                } else {
                    char buf[32];
                    char *p = put_str(buf, "UPGRADING ");
                    p = put_uint(p, pct);
                    *p++ = '%';
                    *p = '\0';
                    argb_draw_text(&ota_title_fld, buf, 0x57E6C1u, 1);
                    argb_draw_text(&ota_sub_fld,   "KEEP POWER STABLE", 0xE8EEF6u, 1);
                }
            }
        }
        if (g_ui_built) lv_image_set_src(g_ui.ota_title_img, &ota_title_fld);
        if (g_ui_built) lv_image_set_src(g_ui.ota_sub_img, &ota_sub_fld);
    }

    /* Exact stock 0x4003B3D8..0x4003B3F0 timeout: > 5000 ms (0x1388) clears tft_upgrade_status = 0 */
    if (err != 0u && g_ota_err_t0 != 0u && (int32_t)(now_ms - g_ota_err_t0) > 5000) {
        n3_set_exchanged_data(N3_PROP_TFT_UPG_STATUS, 0);
        g_ota_last_val = 0u;
        g_ota_err_t0 = 0u;
        if (g_ota_visible) g_ota_need_hud_redraw = 1;
        g_ota_visible = 0;
        N3_OTA_VIEW_CACHE = 0u;
        N3_OTA_VIEW_T0 = 0u;
        if (g_ui_built) place(g_ui.ota_box, 500, 0);
        /* Trigger stock VCU notifier if idle so VCU receives 0x0C00 (TFT upgrade ended) */
        if (N3_TFT_UPG_TIMER_PTR == NULL) {
            n3_tft_upgrade_setup();
        }
        return 0;
    }

    AOS_IPC->motion_phase = 9u; /* OTA overlay active */
    return 1;
}

/* ---------- Boot Password UI Overlay (Stock VCU Protocol 0x4003BE40..0x4003C300) ---------- */
static int is_pwd_power_mode(int32_t m) {
    /* Exact stock 0x4004F8B6 bitmask 0x01DC1050: {4, 6, 12, 18, 19, 20, 22, 23, 24} */
    return (m >= 4 && m <= 24 && (((0x01DC1050u >> (uint32_t)m) & 1u) != 0u));
}

static void update_password_overlay(int32_t power_mode, int active) {
    static int32_t s_last_mode = -1;
    static uint32_t s_last_raw = 0xFFFFFFFFu;
    static uint32_t s_last_fb = 0xFFFFFFFFu;
    static int32_t s_last_cd = -1;

    if (!active || g_ota_visible) {
        if (g_pwd_visible) {
            g_pwd_visible = 0;
            if (g_ui_built) place(g_ui.pwd_box, 500, 0);
            g_ota_need_hud_redraw = 1;
            s_last_mode = -1;
            s_last_raw = 0xFFFFFFFFu;
            s_last_fb = 0xFFFFFFFFu;
            s_last_cd = -1;
        }
        return;
    }

    int is_six = (power_mode >= 22 && power_mode <= 24) ? 1 : 0;
    int ndig = is_six ? 6 : 4;
    int is_locked_mode = (power_mode == 12 || power_mode == 19 || power_mode == 20) ? 1 : 0;
    uint32_t raw = (uint32_t)n3_get_exchanged_data(is_six ? N3_PROP_INPUT_PASSWORD_SIX : N3_PROP_INPUT_PASSWORD);
    uint32_t fb  = (uint32_t)n3_get_exchanged_data(is_six ? N3_PROP_PWD_FEEDBACK_SIX : N3_PROP_PWD_FEEDBACK);
    int32_t  cd  = n3_get_exchanged_data(N3_PROP_PWD_COUNTDOWN);
    if (cd < 0) cd = 0;

    int entered = !g_pwd_visible;
    if (entered) {
        g_pwd_visible = 1;
        if (intro_visible) intro_stop();
        if (g_ui_built) {
            place(g_ui.pwd_box, 0, 0);
            lv_obj_invalidate(g_ui.pwd_box);
        }
    }

    if (entered || power_mode != s_last_mode || raw != s_last_raw || fb != s_last_fb || cd != s_last_cd) {
        s_last_mode = power_mode;
        s_last_raw = raw;
        s_last_fb = fb;
        s_last_cd = cd;

        /* Decode VCU feedback status matching stock 0x4003BFB0..0x4003C160 */
        int is_4entry = (power_mode == 4 || power_mode == 6 || power_mode == 18);
        int fb_status = is_4entry ? (int)((((raw & 1u) << 1) | ((fb >> 1) & 1u)) & 3u)
                                  : (int)((((fb >> 3) & 2u) | (raw & 1u)) & 3u);
        /* Also accept direct status==3 in low bits of feedback for synthetic/variant VCUs */
        int wrong_pwd = ((fb & 3u) == 3u) || (fb_status == 3);

        argb_draw_text(&ota_title_fld, is_six ? "BOOT PASSWORD (6)" : "BOOT PASSWORD", 0xF8F6F5u, 1);
        if (cd > 0) {
            char sbuf[28];
            int v = (cd > 59) ? (cd / 60) : cd;
            char unit = (cd > 59) ? 'M' : 'S';
            int p = 0;
            const char *pre = "LOCKED ";
            while (pre[p]) { sbuf[p] = pre[p]; p++; }
            if (v >= 100) { sbuf[p++] = (char)('0' + (v / 100) % 10); }
            if (v >= 10)  { sbuf[p++] = (char)('0' + (v / 10) % 10); }
            sbuf[p++] = (char)('0' + (v % 10));
            sbuf[p++] = unit;
            sbuf[p] = '\0';
            argb_draw_text(&ota_sub_fld, sbuf, 0xFFA424u, 1);
        } else if (is_locked_mode) {
            argb_draw_text(&ota_sub_fld, "PASSWORD DISABLED", 0xFFA424u, 1);
        } else if (wrong_pwd) {
            argb_draw_text(&ota_sub_fld, "WRONG PASSWORD", 0xFF5630u, 1);
        } else {
            argb_draw_text(&ota_sub_fld, "ROLL WHEEL  PRESS OK", 0xDCE6F2u, 1);
        }
        if (g_ui_built) {
            lv_image_set_src(g_ui.pwd_title_img, &ota_title_fld);
            lv_image_set_src(g_ui.pwd_sub_img, &ota_sub_fld);
            lv_obj_invalidate(g_ui.pwd_title_img);
            lv_obj_invalidate(g_ui.pwd_sub_img);
        }

        /* Layout 4 or 6 centered digit boxes inside 400px card */
        int slot_w = 46, gap = is_six ? 12 : 22;
        int total_w = ndig * slot_w + (ndig - 1) * gap;
        int x0 = (400 - total_w) / 2;
        for (int i = 0; i < 6; i++) {
            if (i >= ndig) {
                place(g_ui.pwd_slot[i], 500, 68);
                continue;
            }
            place(g_ui.pwd_slot[i], x0 + i * (slot_w + gap), 68);
            uint32_t nib = (raw >> (i * 4)) & 0xFu;
            if (is_locked_mode || cd > 0) nib = 10u;
            if (nib <= 9u) {
                n3_lv_set_border(g_ui.pwd_slot[i], 2, 0xFF7638u, 255u);
                lv_image_set_src(g_ui.pwd_dig[i], SOC_OK_PATHS[nib]);
                place(g_ui.pwd_dig[i], (slot_w - (int)AOS_SOC_W[nib]) / 2, 13);
                lv_obj_set_local_style_prop(g_ui.pwd_dig[i], AOS_STYLE_IMAGE_OPA, 255u, LV_PART_MAIN);
                place(g_ui.pwd_dot[i], 500, 28);
            } else if (nib == 11u) {
                /* Confirmed/masked digit (*) */
                n3_lv_set_border(g_ui.pwd_slot[i], 2, 0x46EE96u, 235u);
                lv_obj_set_local_style_prop(g_ui.pwd_dig[i], AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN);
                place(g_ui.pwd_dig[i], 500, 12);
                n3_lv_set_size(g_ui.pwd_dot[i], 12, 12);
                lv_obj_set_local_style_prop(g_ui.pwd_dot[i], LV_STYLE_RADIUS, 6u, LV_PART_MAIN);
                n3_lv_set_bg_color(g_ui.pwd_dot[i], 0x46EE96u, 255u);
                place(g_ui.pwd_dot[i], 17, 24);
            } else {
                /* Empty/unentered slot (10 or uninitialized) */
                n3_lv_set_border(g_ui.pwd_slot[i], 2, wrong_pwd ? 0xFF5630u : 0x334458u, 230u);
                lv_obj_set_local_style_prop(g_ui.pwd_dig[i], AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN);
                place(g_ui.pwd_dig[i], 500, 12);
                n3_lv_set_size(g_ui.pwd_dot[i], 16, 3);
                lv_obj_set_local_style_prop(g_ui.pwd_dot[i], LV_STYLE_RADIUS, 2u, LV_PART_MAIN);
                n3_lv_set_bg_color(g_ui.pwd_dot[i], 0x6A7A90u, 220u);
                place(g_ui.pwd_dot[i], 15, 28);
            }
        }
        if (g_ui_built) lv_obj_invalidate(g_ui.pwd_box);
    }
    AOS_IPC->motion_phase = 10u; /* Boot password UI active */
}

/* ---------- Home HUD Top-Sky Floating OEM Automotive Telltales & Animations ---------- */
/* Animation kinds: 0=steady crisp, 1=calm park breathe, 2=charge breathe, 3=fault attention pulse */
static int ready_blocked;
static void update_vehicle_indicators(int show_on_home, uint32_t now_ms) {
    int turns_only = (show_on_home == 2);
    if (!show_on_home) {
        if(lamp_mask!=-1) { place(lamp_row,500,6); lamp_mask=-1; }
        if (g_tt_tl_x != 500 || g_tt_tl_opa != 0) {
            place(g_ui.tt_turn_l, 500, 6);
            lv_obj_set_local_style_prop(g_ui.tt_turn_l, AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN);
            g_tt_tl_x = 500; g_tt_tl_opa = 0;
        }
        if (g_tt_tr_x != 500 || g_tt_tr_opa != 0) {
            place(g_ui.tt_turn_r, 500, 6);
            lv_obj_set_local_style_prop(g_ui.tt_turn_r, AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN);
            g_tt_tr_x = 500; g_tt_tr_opa = 0;
        }
        if (g_tt_rail_y != -32) {
            place(g_ui.tt_rail, 240, -32);
            g_tt_rail_y = -32;
        }
        g_last_ind_mask = 0xFFFFFFFFu;
        return;
    }

    int tl  = asuka_is_turn_left_on();
    int tr  = asuka_is_turn_right_on();
    /* Ring owns its compact arrows. */
    if (ring_layout && !g_custom_theme_rendering) tl=tr=0;
    int hb  = asuka_is_lamp_high_beam_on();
    if (turns_only) {
        if(lamp_mask!=-1) { place(lamp_row,500,6); lamp_mask=-1; }
        if (g_tt_rail_y != -32) {
            place(g_ui.tt_rail, 240, -32);
            g_tt_rail_y = -32;
        }
        g_last_ind_mask = 0xFFFFFFFFu;
    } else {
        int state = (int)asuka_get_lamp_mask();
        if(state!=lamp_mask) {
            if(lamp_mask==-1) place(lamp_row,10,108);
            lamp_mask=state;
            for(int i=0;i<4;i++) {
                int active=(state>>i)&1;
                lv_image_set_src(lamps[i],lamp_paths[i][active]);
                int w=i==3?36:(active?24:28);
                int h=i==3?36:24;
                place(lamps[i],30+60*(i%2)-w/2,25+50*(i/2)-h/2);
            }
        }
    }
    int cr  = n3_get_exchanged_data(N3_PROP_CRUISE_ONOFF) > 0;
    int charge_state=n3_get_exchanged_data(N3_PROP_CHARGING_STATUS);
    int chg=charge_state>0;
    int ach = n3_get_exchanged_data(N3_PROP_ABNORMAL_CHARGER) > 0;
    int abs_f = n3_get_exchanged_data(N3_PROP_ABS_FAULT) > 0;
    int ecu_f = (n3_get_exchanged_data(N3_PROP_ERR_FLAG1) > 0) ||
                (n3_get_exchanged_data(N3_PROP_ERR_FLAG2) > 0) ||
                (n3_get_exchanged_data(N3_PROP_ERR_FLAG3) > 0) ||
                (n3_get_exchanged_data(N3_PROP_ERR_FLAG4) > 0) ||
                (n3_get_exchanged_data(N3_PROP_ERR_FLAG5) > 0);

    static int prev_flt = 0, prev_ach = 0;
    int any_flt = abs_f || ecu_f;
    ready_blocked=any_flt || ach || charge_state!=0;
    if (any_flt && !prev_flt) trigger_toast("ECU/ABS FAULT", 0xFF3E2Cu, now_ms);
    else if (ach && !prev_ach) trigger_toast("CHARGER FAULT", 0xFF3E2Cu, now_ms);
    prev_flt = any_flt && !critical_hot;
    prev_ach = ach && !critical_hot;

    /* 1. Synchronized Automotive Turn Signal Chevrons (skip math when both off; quantize alpha to cut redraws) */
    int turn_opa = 0, turn_shift = 0;
    /* Shape the pulse at ~30 Hz. State edges and faults remain immediate. */
    static uint32_t last_pulse;
    static int last_turns=-1,previous_alpha,previous_shift;
    int turns=tl | (tr<<1);
    if (turns && turns==last_turns && now_ms-last_pulse<32u) {
        turn_opa=previous_alpha;
        turn_shift=previous_shift;
    } else if (turns) {
        uint32_t turn_wave = wave_smooth_255(((now_ms % 720u) << 8) / 720u);
        turn_opa = (int)(48u + ((turn_wave * 207u) / 255u)) & ~7;
        if (turn_opa > 255) turn_opa = 255;
        turn_shift = (int)((turn_wave * 4u) / 255u);
        last_pulse=now_ms;
        previous_alpha=turn_opa;
        previous_shift=turn_shift;
    }
    last_turns=turns;

    if (tl) {
        int lx = 151 - turn_shift;
        if (lx != g_tt_tl_x) { place(g_ui.tt_turn_l, lx, 6); g_tt_tl_x = lx; }
        if (turn_opa != g_tt_tl_opa) {
            lv_obj_set_local_style_prop(g_ui.tt_turn_l, AOS_STYLE_IMAGE_OPA, (uint32_t)turn_opa, LV_PART_MAIN);
            g_tt_tl_opa = turn_opa;
        }
    } else if (g_tt_tl_opa > 0) {
        g_tt_tl_opa = (g_tt_tl_opa > 48) ? (g_tt_tl_opa - 48) : 0;
        lv_obj_set_local_style_prop(g_ui.tt_turn_l, AOS_STYLE_IMAGE_OPA, (uint32_t)g_tt_tl_opa, LV_PART_MAIN);
        if (g_tt_tl_opa == 0) { place(g_ui.tt_turn_l, 500, 6); g_tt_tl_x = 500; }
    }

    if (tr) {
        int rx = 301 + turn_shift;
        if (rx != g_tt_tr_x) { place(g_ui.tt_turn_r, rx, 6); g_tt_tr_x = rx; }
        if (turn_opa != g_tt_tr_opa) {
            lv_obj_set_local_style_prop(g_ui.tt_turn_r, AOS_STYLE_IMAGE_OPA, (uint32_t)turn_opa, LV_PART_MAIN);
            g_tt_tr_opa = turn_opa;
        }
    } else if (g_tt_tr_opa > 0) {
        g_tt_tr_opa = (g_tt_tr_opa > 48) ? (g_tt_tr_opa - 48) : 0;
        lv_obj_set_local_style_prop(g_ui.tt_turn_r, AOS_STYLE_IMAGE_OPA, (uint32_t)g_tt_tr_opa, LV_PART_MAIN);
        if (g_tt_tr_opa == 0) { place(g_ui.tt_turn_r, 500, 6); g_tt_tr_x = 500; }
    }

    if (turns_only) return;

    /* 2. Transparent rail for live OEM alerts only */
    uint32_t mask = (uint32_t)((hb << 1) | (cr << 2) | (chg << 3) | (ach << 4) | (abs_f << 5) | (ecu_f << 6));
    if (mask != g_last_ind_mask) {
        g_last_ind_mask = mask;
        const char *srcs[4];
        uint8_t kinds[4];
        int cnt = 0;
        if (ach && cnt < 4)   { srcs[cnt] = PATH_TT_CHG_ERR; kinds[cnt++] = 3; }
        if (ecu_f && cnt < 4) { srcs[cnt] = PATH_TT_ECU_ERR; kinds[cnt++] = 3; }
        if (abs_f && cnt < 4) { srcs[cnt] = PATH_TT_ABS_ERR; kinds[cnt++] = 3; }
        if (cr && cnt < 4)    { srcs[cnt] = PATH_TT_CRUISE;  kinds[cnt++] = 0; }
        if (chg && !ach && cnt < 4) { srcs[cnt] = PATH_TT_CHARGE; kinds[cnt++] = 2; }

        g_tt_slot_cnt = cnt;
        if (cnt > 0) {
            int w = cnt * 28 + 12;
            n3_lv_set_size(g_ui.tt_rail, w, 26);
            g_tt_rail_w = w;
            for (int i = 0; i < 4; i++) {
                if (i < cnt) {
                    if (g_tt_slot_src[i] != srcs[i]) {
                        lv_image_set_src(g_ui.tt_slot[i], srcs[i]);
                        g_tt_slot_src[i] = srcs[i];
                    }
                    g_tt_slot_kind[i] = kinds[i];
                    g_tt_slot_opa[i] = 255u;
                    place(g_ui.tt_slot[i], 6 + i * 28, 0);
                    lv_obj_set_local_style_prop(g_ui.tt_slot[i], AOS_STYLE_IMAGE_OPA, 255u, LV_PART_MAIN);
                } else {
                    place(g_ui.tt_slot[i], 500, 0);
                    lv_obj_set_local_style_prop(g_ui.tt_slot[i], AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN);
                }
            }
        }
    }

    /* Hide icons during a toast */
    int want_rail = (g_tt_slot_cnt > 0 && !g_toast_active);
    int tgt_y = want_rail ? 6 : -32;
    static int last_width;
    if(g_tt_rail_y!=tgt_y || last_width!=g_tt_rail_w) {
        last_width=g_tt_rail_w;
        g_tt_rail_y=tgt_y;
        place(g_ui.tt_rail,240-g_tt_rail_w/2,tgt_y);
    }

    /* Per-icon refined optical animations (charge pulse / fault alert) */
    if (want_rail && g_tt_rail_y > -20) {
        uint32_t w_chg   = wave_smooth_255((now_ms % 1400u) * 256u / 1400u);
        uint32_t w_fault = wave_smooth_255((now_ms % 640u)  * 256u / 640u);
        for (int i = 0; i < g_tt_slot_cnt; i++) {
            uint32_t opa = 255u;
            if (g_tt_slot_kind[i] == 2u) opa = 155u + (w_chg * 100u) / 255u;
            else if (g_tt_slot_kind[i] == 3u) opa = 120u + (w_fault * 135u) / 255u;
            /* Retain full brightness and original pulse period; coalesce
               tiny alpha steps without delaying safety state changes. */
            opa |= 7u;
            if (opa != g_tt_slot_opa[i]) {
                g_tt_slot_opa[i]=(uint8_t)opa;
                lv_obj_set_local_style_prop(g_ui.tt_slot[i], AOS_STYLE_IMAGE_OPA, opa, LV_PART_MAIN);
            }
        }
    }
}

/* ---------- Main Cockpit + CarWithin State Machine ---------- */
#include "views.h"
static void theme_net_before_swap(void) {
    if (page != 0) {
        open_page(0);
        if (panel) {
            release_panel_cache();
            place(panel, 500, 0);
        }
        oldpage = 0;
        panel_anim_live = 0;
    }
    if (g_bg_live) release_bg_cache();
}
#include "voltage.h"
#include "prefs_store.h"
#include "charge_view.h"
#include "radar_policy.h"

#include "day_night.h"
#include "key_dedup.h"
#include "os31_priority.h"
#include "../os2_v35/perf.h"

/* Built-in modes retain legacy upload destination A. Never transfer
 * a partially received package across a slot change. */
static int sync_theme_slot(void) {
    unsigned paper=profile.opt[OPT_WALLPAPER];
    unsigned next=paper>=WALLPAPER_CUSTOM ? paper-WALLPAPER_CUSTOM : 0;
    if (next==theme_slot) return 0;
    tnet_suspend();
    if (intro_visible) intro_stop();
    theme_hide();
    theme_slot=next;
    theme_restore_on_boot();
    return 1;
}
static inline int custom_theme_selected(void) {
    return (profile.opt[OPT_WALLPAPER] >= WALLPAPER_CUSTOM) && theme_is_active();
}

static __attribute__((noinline)) int boot_slide(uint32_t el, uint32_t t0, int span) {
    if (el <= t0) return -span;
    uint32_t d = el - t0;
    return -span + ((span * ease_out_back((d >= 512u) ? 256 : (int)(d >> 1))) >> 8);
}

static __attribute__((noinline)) void run_boot_choreo(uint32_t el) {
    int bg_opa = (el >= 384u) ? 255 : (16 + (int)((el * 160u) >> 8));
    if (bg_opa > 255) bg_opa = 255;
    static int last_boot_opa;
    if (!el || last_boot_opa != bg_opa) {
        lv_obj_set_local_style_prop(g_ui.bg_img, AOS_STYLE_IMAGE_OPA, (uint32_t)bg_opa, LV_PART_MAIN);
        last_boot_opa = bg_opa;
    }
    int l_off = boot_slide(el, 320u, 152);
    int r_off = boot_slide(el, 480u, 152);
    if (!ring_layout) {
        position_readouts(l_off);
        place(g_ui.left_wing, 6 + l_off, 6);
        place(g_ui.right_wing, 334 - r_off, 6);
        if (!special_mode) place(g_ui.pill_mode, (compact_gear?62:18) + l_off, 218 - boot_slide(el, 640u, 58));
    }
    g_wing_cur_off = r_off;
}

static void update_cockpit(int powered, uint32_t now_ms, uint32_t dt_ms, int radar_just_linked) {
    static int prior_page;
    static int resume_hud;
    tnet_init_once();

    /* P0-A Highest Priority: Handle active OTA overlay & 5s failure timeout EVEN during screen-off or CarPlay */
    if (g_ota_visible) {
        ring_bar_active = 0;
        router_on_urgent();
        ring_anim_reset();
        rate_candidate=0;
        stop_settings();
        key_dedup_clear(&pending_cp_ctrl);
        intro_stop();
        charge_view_hide();
        theme_hide();
        if (g_bg_live) release_bg_cache();
        update_edge_radar_glows(0, 0, 0, 0, 1);
        g_toast_active = 0;
        update_toast_anim(now_ms, 1);
        update_vehicle_indicators(0, now_ms);
        return;
    }

    /* Standby (power_on_mode == 0 or > 24, e.g. 0xFF): clean black low-power screen */
    if (!powered) {
        ring_bar_active = 0;
        router_on_urgent();
        ring_anim_reset();
        trip_tick(now_ms, 0, 0, 0, 0, 0, -1);
        os39_meta_tick(now_ms, 0);
        rate_candidate=0;
        stop_settings();
        key_dedup_clear(&pending_cp_ctrl);
        charge_view_hide();
        if (g_was_powered) {
            /* Re-arm boot intro for the next real power-on after standby. */
            intro_reset();
            g_was_powered = 0;
            release_bg_cache();
            lv_obj_invalidate(g_ui.root);
            prior_page = 0;
            seen_ts = N3_NAVI_FRAME_TS_MS;
            has_frame = 0;
            home_running = 0;
#ifdef ASUKA_QEMU
            resume_hud = (*(volatile uint8_t *)0x4067ffc7u == 1);
#endif
            if (panel) {
                release_panel_cache();
                place(panel, 500, 0);
            }
            oldpage = -1;
            was_live = 0;
            clear_phone_state();
            g_boot_active = 0;
            if (g_rtp_running) {
                void *ctx = N3_NAVI_VIDEO_CTX;
                if (ctx) (void)n3_navi_video_ctrl(ctx, 4);
                g_rtp_running = 0;
            }
            g_was_proj = 0;
            lv_obj_set_local_style_prop(g_ui.bg_img, AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN);
            place(g_ui.carwithin_img, 500, 0);
            lv_obj_set_local_style_prop(g_ui.carwithin_img, AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN);
            update_wing_positions(-152);
            g_toast_active = 0;
            update_toast_anim(now_ms, 1);
            update_edge_radar_glows(0, 0, 0, 0, 1);
            update_vehicle_indicators(0, now_ms);
        }
        AOS_IPC->motion_phase = 0u;
        return;
    }

    int force_hud = g_ota_need_hud_redraw;
    g_ota_need_hud_redraw = 0;
    if (!g_was_powered) {
        brightness=0;
        g_was_powered = 1;
        g_power_on_ms = now_ms;
        if (resume_hud) intro_stop();
        int ring_wp_eff = (profile.opt[OPT_WALLPAPER] == 3u) ||
                          ((profile.opt[OPT_WALLPAPER] >= WALLPAPER_CUSTOM) && !theme_is_active());
        ring_bar_active = g_os39_feat.new_ring_ui && ring_wp_eff &&
                          (ring_layout || prepare_hud()) && !g_ota_visible && !g_offchg_active;
        open_dest(resume_hud ? 0 : profile.opt[OPT_START_PAGE]);
        manual_exit = resume_hud;
        auto_live = 0;
        lv_obj_invalidate(g_ui.root);
        g_boot_start_ms = now_ms;
        g_boot_active = !resume_hud && !(AOS_IPC->radar.flags & 8u);
        resume_hud = 0;
        g_wing_anim_from = g_boot_active ? -152 : 0;
        g_wing_anim_ms = now_ms;
        if (!g_boot_active) {
            update_wing_positions(0);
            lv_obj_invalidate(g_ui.left_wing);
            lv_obj_invalidate(g_ui.right_wing);
        }
        lv_obj_set_local_style_prop(g_ui.bg_img, AOS_STYLE_IMAGE_OPA, g_boot_active ? 40u : 255u, LV_PART_MAIN);

        force_hud = 1;
    }

    int l_lvl, r_lvl, l_m, r_m;
    compute_radar_snapshot(now_ms, &l_lvl, &r_lvl, &l_m, &r_m);
    radar_policy_update(radar_online(now_ms, AOS_IPC->radar.last_rx_ms),
                        l_lvl, r_lvl, l_m, r_m,
                        (int)AOS_IPC->left_speed_kmh, (int)AOS_IPC->right_speed_kmh,
                        now_ms, &l_lvl, &r_lvl);
    uint32_t w_in = 0u;
    if ((page == 2 || !page) && (l_lvl || r_lvl)) {
        int min_m = (l_lvl && r_lvl) ? (l_m < r_m ? l_m : r_m) : (l_lvl ? l_m : r_m);
        uint32_t speed_step = (min_m < 10) ? 250u : ((min_m < 16) ? 165u : 105u);
        g_radar_phase = (g_radar_phase + dt_ms * speed_step) & 0xFFFFu;
        w_in = wave_smooth_255(g_radar_phase >> 8);
    }


    if (phone_link(n3_get_exchanged_data(N3_PROP_WIFI_CONN_STATUS)==2,now_ms)) {
        has_frame=0;
        seen_ts=N3_NAVI_FRAME_TS_MS;
        N3_NAVI_FRAME_DIRTY=0u; /* require a new frame after association */
    }
    int proj_live = 0;
    int cp_state = read_carwithin_state(&proj_live);
    AOS_IPC->radar.carplay_state = (uint8_t)cp_state;

    uint32_t rx = AOS_IPC->radar.last_rx_ms;
    online = radar_online(now_ms, rx);

    /* Update Ring new-bar eligibility BEFORE reading keys so input uses true visible UI */
    int ring_wp_now = (profile.opt[OPT_WALLPAPER] == 3u) ||
                      ((profile.opt[OPT_WALLPAPER] >= WALLPAPER_CUSTOM) && !theme_is_active());
    ring_bar_active = g_os39_feat.new_ring_ui && ring_wp_now &&
                      ring_layout && !g_ota_visible && !g_offchg_active;
    if (!ring_bar_active && ring_menu_open) router_on_urgent();

    int spd_valid = 0, soc_valid = 0;
    int speed01 = read_valid_speed01(&spd_valid);
    int soc = read_valid_soc(&soc_valid);
    int moving = (spd_valid && speed01 != 0);
    asuka_vehicle_state_poll(now_ms, spd_valid, moving);
    int32_t trip_raw_pwr = n3_get_exchanged_data(N3_PROP_POWER_WATTS);
    trip_tick(now_ms, powered, spd_valid, speed01, trip_raw_pwr != -1,
              (trip_raw_pwr == -1) ? 0 : (int32_t)(int16_t)(trip_raw_pwr & 0xFFFF), voltage_dv);
    os39_meta_tick(now_ms, wifi_seen && !loss_pending);
    if ((moving||!spd_valid) && page == 4 && depth) { depth = cursor = 0; }

    if (!intro_started || intro_visible) {
        int key_act = n3_get_exchanged_data(N3_PROP_KEY_CODE)>0 || n3_get_exchanged_data(N3_PROP_KEY_STATUS)>0;
        int unsafe = moving || g_toast_active || page || proj_live || l_lvl || r_lvl || g_offchg_active ||
            intro_key_unsafe(now_ms, g_power_on_ms, intro_visible, key_act) ||
            asuka_get_turn_signal_mask() ||
            n3_get_exchanged_data(N3_PROP_HIGH_BEAM)>0 || n3_get_exchanged_data(N3_PROP_ABNORMAL_CHARGER)>0 ||
            n3_get_exchanged_data(N3_PROP_ABS_FAULT)>0 || n3_get_exchanged_data(N3_PROP_ERR_FLAG1)>0 ||
            n3_get_exchanged_data(N3_PROP_ERR_FLAG2)>0 || n3_get_exchanged_data(N3_PROP_ERR_FLAG3)>0 ||
            n3_get_exchanged_data(N3_PROP_ERR_FLAG4)>0 || n3_get_exchanged_data(N3_PROP_ERR_FLAG5)>0;
        intro_gate(now_ms,spd_valid,unsafe);
    }
    static unsigned last_preview;
    static int preview_cursor=-1;
    if(page==4 && depth==OPTION_PICKER && option_id==23){
        if(preview_cursor!=cursor){preview_cursor=cursor;last_preview=now_ms;}
        else if(now_ms-last_preview>=8000u)back();
    }else preview_cursor=-1;
    /* M1 Same-tick safety: route local keys using PREVIOUS visible frame BEFORE link_change */
    read_keys(moving||!spd_valid);
    if(sync_theme_slot()) force_hud=1;
    link_change(proj_live);
    if (l_lvl || r_lvl || critical_hot) router_on_urgent();

    tick_settings(page==4 && depth==1 && cat==0?cursor:-1,
                  powered && spd_valid && !moving,now_ms);

    /* Emit zero-latency CarPlay handlebar reverse-control packet over UDP 5013 RTCP APP (PT=204, subtype=7, "N3KY") */
    if (!proj_live || page != 1 || loss_pending) {
        key_dedup_clear(&pending_cp_ctrl);
    } else if (pending_cp_ctrl > 0) {
        uint8_t act = (uint8_t)pending_cp_ctrl;
        uint8_t key = (uint8_t)pending_cp_key;
        uint8_t seq = cp_ctrl_seq;
        pending_cp_ctrl = 0;
        if (key_dedup_allow(act, key, now_ms)) {
            AOS_IPC->uart.reserved = ((uint32_t)seq << 16) | ((uint32_t)act << 8) | (uint32_t)key;
            if (N3_RTCP_PEER_ACTIVE == 1u) {
                int32_t sock = N3_RTCP_SOCK_FD;
                const void *peer = N3_RTCP_PEER_PTR;
                if (sock >= 0 && peer != NULL) {
                    uint8_t pkt[16] = {
                        0x87u, 0xCCu, 0x00u, 0x03u, /* V=2, P=0, subtype=7, PT=204(APP), len=3 (16 bytes) */
                        0x00u, 0x00u, 0x00u, 0x01u, /* SSRC=1 */
                        'N',   '3',   'K',   'Y',   /* App Name = "N3KY" */
                        'K',   seq,   act,   key    /* Payload: magic 'K', seq, CarPlayControl, key idx */
                    };
                    (void)n3_lwip_sendto(sock, pkt, 16u, 0, peer, 16u);
                }
            }
        }
    }

    if (prior_page && !page) {
        force_hud = 1;
        wake_refresh = 1;
        if (ring_layout || profile.opt[OPT_WALLPAPER] == 3u || profile.opt[OPT_WALLPAPER] >= WALLPAPER_CUSTOM) {
            /* Skip hidden classic-wing 520ms animation when Star Ring or Custom Theme is active */
            g_wing_anim_from = 0;
            update_wing_positions(0);
        } else {
            g_wing_anim_ms = now_ms;
            g_wing_anim_from = -44;
            update_wing_positions(-44);
        }
    }
    prior_page = page;
    N3_CUSTOM_STATUS->last_speed01 = spd_valid ? speed01 : -1;
    N3_CUSTOM_STATUS->last_soc = soc_valid ? soc : -1;

    /* OS3.9.17 (v49) Per-Page CMA Mutual Exclusion: Release Home 480x272 JPEG + HUD on ALL non-home pages
     * (CarPlay, Radar, Info, AND Built-in Menu/Settings) so menu never alpha-blends ring.jpg & frees 261KB CMA */
    if (page != 0) {
        if (g_chg_view.visible) { charge_view_hide(); g_chg_need_hud = 1; }
        asuka_fx_stop();
        show_voltage(-1,500,0,now_ms);
        show_badge(-1,0,0);
        update_wing_positions(-152);
        theme_hide();
        if (g_bg_live) release_bg_cache();
        else if (hud_live) hide_hud();
    }

    voltage_tick(now_ms,!page && wifi_seen && !loss_pending);
    draw_panel(now_ms, proj_live, cp_state, l_lvl, r_lvl, l_m, r_m, moving||!spd_valid);

    static unsigned announced;
    int h = n3_get_exchanged_data(N3_PROP_HIGH_TEMP_WARN) > 0;
    int c = n3_get_exchanged_data(N3_PROP_LOW_TEMP_WARN) > 0;
    int f = spd_valid && profile.opt[OPT_SPEED_ALERT] && (speed01 > 150 * (profile.opt[OPT_SPEED_ALERT] + 1));
    int b = soc_valid && profile.opt[OPT_LOW_SOC] && (soc <= profile.opt[OPT_LOW_SOC] * 10);
    unsigned alerts = (c?1u:0u) | (f?2u:0u) | (b?4u:0u);
    announced &= alerts;
    if (critical_hot && !h) {
        g_toast_active=0;
        update_toast_anim(now_ms,1);
    }
    int hot_last=critical_hot;
    critical_hot=h;
    if (!h && !g_was_proj && !(proj_live && page==1) && !g_toast_active) {
        unsigned next=alerts & ~announced;
        if (next) {
            unsigned bit=next & (0u-next);
            trigger_toast(bit==1?"LOW TEMP ALERT":bit==2?"SPEED ALERT":"LOW BATTERY",
                          bit==1?0x52BBFFu:0xFF6230u,now_ms);
            announced |= bit;
        } else if (radar_just_linked && page==2) trigger_toast("24G RADAR LINKED",0x46EE96u,now_ms);
    }
    if(h && (!g_toast_active || !hot_last)) {
        paint_toast("HIGH TEMP ALERT",0xFF4020u,now_ms);
        update_toast_anim(now_ms,0);
    }

    /* P1 Checked n3_navi_video_ctrl pipeline control */
    int pending = (n3_get_exchanged_data(N3_PROP_BT_NAVI_STATUS) > 0) ||
                  (n3_get_exchanged_data(N3_PROP_NAVI_FRAME_RDY) > 0);
    if (pending && !manual_exit && !proj_live && g_rtp_running && (page == 1 || profile.opt[OPT_CP_AUTO_IN]) &&
        (now_ms - g_last_recover_ms) > 5000u) {
        void *ctx = N3_NAVI_VIDEO_CTX;
        if (ctx) (void)n3_navi_video_ctrl(ctx, 16);
        g_last_recover_ms = now_ms;
    }
    if (pending && !proj_live && !g_rtp_running && !manual_exit && (page == 1 || profile.opt[OPT_CP_AUTO_IN])) {
        void *ctx = N3_NAVI_VIDEO_CTX;
        if (ctx && n3_navi_video_ctrl(ctx, 8) == 0) {
            g_rtp_running = 1;
            g_last_recover_ms = now_ms;
        }
    }
    if (!pending && !g_was_proj && g_rtp_running) {
        void *ctx = N3_NAVI_VIDEO_CTX;
        if (ctx) (void)n3_navi_video_ctrl(ctx, 4);
        g_rtp_running = 0;
    }

    /* ---------- Wireless Hot-Loadable Custom Theme Server (TCP 16870, Non-Blocking) ---------- */
    static unsigned consent_since;
    if(!diag_allowed)consent_since=now_ms;
    if(page==4 && depth==7 && now_ms-consent_since>=180000u)back();
    slot_allowed=spd_valid&&!moving&&!g_ota_visible&&!(proj_live && page==1)&&!g_offchg_active;
    diag_allowed=slot_allowed&&page==4&&depth==7;
    g_ge2d.ota_paused = (uint8_t)((g_ota_visible || g_offchg_active) ? 1u : 0u);
    if(!diag_allowed&&!intro_visible&&!g_ota_visible&&(!proj_live || page==4)&&g_tnet.stage_fd<0&&!g_offchg_active){
        diag_write_ge2d_probe(now_ms);
#if ASUKA_GE2D_STAGE3_COMPILE_ENABLE
        if(ge_requested && spd_valid && !moving && !g_was_proj && !de_retiring && de_state()==DE_CLOSED && g_ge2d.stage1.stage1_ready && !g_ge2d.stage2.ran){
            (void)asuka_ge2d_stage2_run_once(now_ms);
            diag_write_ge2d_probe(now_ms);
        }
#endif
        diag_write(now_ms,spd_valid?speed01:-1,soc_valid?soc:-1,(int16_t)trip_raw_pwr,
                   cp_state,(l_lvl&15)|((r_lvl&15)<<4),g_hw_pwm_pct,read_tcs_state());
    }
    if (!intro_visible && theme_net_poll(now_ms, n3_wifi_is_connected() > 0, g_ota_visible || (proj_live && page == 1))) {
        if (theme_is_active()) {
            profile.opt[OPT_WALLPAPER] = WALLPAPER_CUSTOM+theme_slot;

        }
        force_hud = 1;
    }

    /* ---------- CarPlay Projection Mode: 100% Pure 480x272 Video, ZERO Occlusion ---------- */
    if (!proj_live || page!=1 || loss_pending) rate_candidate=0;
    if (proj_live && page == 1 && !de_retiring) {
        if (!g_was_proj) {
            /* Release HUD, theme, wallpaper and LVGL image cache BEFORE requesting CarPlay CMA */
            theme_hide();
            hide_hud();
            if (g_bg_live) release_bg_cache();
            asuka_fx_stop();
            lv_image_cache_drop(NULL);
            g_de_dual.pp_alloc_failed = 0;
            if (!asuka_de_pp_ensure(0x3fc00u)) {
                /* Tier 3: 0-CMA stock mailbox direct LVGL fallback — never block CarPlay */
                cp_count(&cp_stats.no_mem);
                diag_cp_no_mem_total++;
            }
            diag_cp_last_mode = g_de_dual.pp_mode;
            diag_cp_enter_cnt++;
            diag_write_phase2_telemetry(now_ms);
        }
        cp_reveal(now_ms,g_proj_enter_ms,spd_valid && !moving,cp_ctrl_seq,!g_was_proj);
        if (!g_was_proj) {
            g_was_proj = 1;
            g_boot_active = 0;
            g_proj_enter_ms = now_ms;
            g_last_recover_ms = now_ms;
            void *ctx = N3_NAVI_VIDEO_CTX;
            if (ctx && !g_rtp_running) {
                if (n3_navi_video_ctrl(ctx, 8) == 0) g_rtp_running = 1;
            }
            update_wing_positions(-152);
            update_vehicle_indicators(0, now_ms);
            if (!critical_hot) g_toast_active = 0;
            update_toast_anim(now_ms, 1);
            update_edge_radar_glows(0, 0, 0, 0, 1);
            /* Arm after the first validated mailbox snapshot. */
        }

        /* Present VE-decoded frame via DE VI hardware layer (0 LVGL redraw) with automatic LVGL fallback. */
        uint32_t fts=N3_NAVI_FRAME_TS_MS;
        int direct=g_de_dual.direct_hooked;
        int has_direct=direct && de_state()==DE_READY;
        if(has_direct || N3_NAVI_FRAME_DIRTY!=0u){
            N3_NAVI_FRAME_DIRTY=0u;
            accept_home_rate(spd_valid && !moving,direct?
                __atomic_load_n(&de_rate_word,__ATOMIC_ACQUIRE):
                decode_rate_card((const volatile uint16_t *)N3_NAVI_FRAME_BUF));
            if(direct && !has_direct) return; /* heartbeat only */
            cp_count(&cp_stats.seen);
            int first=!cp_valid;
            uint32_t snap;
            int skip_clean=has_direct;
            int mailbox_fallback = !g_de_dual.pp_ready;
            if(has_direct){
                snap=g_de_dual.pp_buf[g_de_dual.pp_front];
                g_de_dual.direct_shown=g_de_dual.direct_seq;
                cp_last_commit=now_ms;
            }else if(mailbox_fallback){
                snap=(uint32_t)(uintptr_t)N3_NAVI_FRAME_BUF;
                cp_valid=1;
                cp_last_commit=now_ms;
            }else{
                snap=asuka_os3_pp_snap_navi();
            }
            if(snap){
                if(!mailbox_fallback && g_de_dual.opt_in && !g_de_dual.disabled_by_fault && !critical_hot &&
                   (skip_clean ? asuka_de_vi_present_rgb565_ex(snap,480u,272u,1,1)
                               : asuka_os3_de_present_navi(snap))==0 && asuka_de_sync()){
                    /* DE UI layer is disabled in hardware; do NOT touch LVGL widgets or trigger any flush. */
                    g_de_dual.vi_ui_hidden=1u;
                }else if(cp_valid){
                    if(de_sync_pending) g_de_dual.disabled_by_fault=1;
                    if(g_de_dual.vi_active && !asuka_de_stop_vi()) return;
                    /* VI / 0-CMA mailbox fallback keeps CarPlay rendering via LVGL. */
                    g_de_dual.vi_ui_hidden=0u;
                    g_carwithin_dsc.data=(const void *)(uintptr_t)snap;
                    if(first || g_de_dual.opt_in || mailbox_fallback){
                        place(g_ui.carwithin_img,0,0);
                        lv_obj_set_local_style_prop(g_ui.carwithin_img,AOS_STYLE_IMAGE_OPA,255u,LV_PART_MAIN);
                    }
                    lv_obj_invalidate(g_ui.carwithin_img);
                    wake_refresh=1;
                }
                if(cp_valid){ cp_count(&cp_stats.shown); perf.video++; }
                if(has_direct) de_set(DE_IDLE);
                else if(!mailbox_fallback) asuka_de_direct_arm();
            }
        } else if (g_rtp_running && (now_ms - g_last_recover_ms) > 5000u) {
            uint32_t ref_ms = (fts != 0u) ? fts : g_proj_enter_ms;
            if ((now_ms - ref_ms) > 5000u) {
                void *ctx = N3_NAVI_VIDEO_CTX;
                if (ctx) (void)n3_navi_video_ctrl(ctx, 16);
                g_last_recover_ms = now_ms;
            }
        }

        AOS_IPC->motion_phase = 3u;
        return;
    }

    /* Returning from CarPlay -> teardown DE VI layer, restore HUD */
    if (g_was_proj) {
        g_was_proj = 0;
        g_carwithin_dsc.data = (const void *)0x403270BCu;
        asuka_de_dual_teardown();
        if (g_ui.root) lv_obj_invalidate(g_ui.root);
        /* Leave the stock mailbox to its producer, never clear during teardown. */
        if (g_rtp_running) {
            void *ctx = N3_NAVI_VIDEO_CTX;
            if (ctx) (void)n3_navi_video_ctrl(ctx, 4);
            g_rtp_running = 0;
        }
        has_frame=0;
        seen_ts=N3_NAVI_FRAME_TS_MS;
        N3_NAVI_FRAME_DIRTY = 0u;
        place(g_ui.carwithin_img, 500, 0);
        lv_obj_set_local_style_prop(g_ui.carwithin_img, AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN);
        if (ring_layout || profile.opt[OPT_WALLPAPER] == 3u || profile.opt[OPT_WALLPAPER] >= WALLPAPER_CUSTOM) {
            g_wing_anim_from = 0;
            update_wing_positions(0);
        } else {
            g_wing_anim_from = g_wing_cur_off;
            g_wing_anim_ms = now_ms;
        }
        force_hud = 1;
        wake_refresh = 1;
    }

    /* Non-home pages (1=CP standby, 2=Radar, 3=Info, 4=Settings, 5=Menu) */
    if (page) {
        update_vehicle_indicators(0, now_ms);
        update_edge_radar_glows(page == 2, l_lvl, r_lvl, w_in, page != 2 && (g_glow_l_cur || g_glow_r_cur));
        update_toast_anim(now_ms, 0);
        AOS_IPC->motion_phase = (uint8_t)(3 + page);
        return;
    }

    /* V18-02 Dedicated Charging Page (pauses wallpaper animations, preserves backend poll) */
    if (g_offchg_active) {
        ring_bar_active = 0;
        router_on_urgent();
        ring_anim_reset();
        g_boot_active = 0;
        asuka_fx_stop();
        theme_hide();
        if (g_bg_live) release_bg_cache();
        if (g_wing_cur_off != -152) update_wing_positions(-152);
        show_voltage(-1, 500, 0, now_ms);
        show_badge(-1, 0, 0);
        update_vehicle_indicators(0, now_ms);
        update_edge_radar_glows(0, 0, 0, 0, g_glow_l_cur || g_glow_r_cur);
        update_toast_anim(now_ms, 0);
        charge_view_update(soc, soc_valid, g_last_power_mode,
                           n3_get_exchanged_data(N3_PROP_CHARGE_TIME), voltage_dv);
        g_chg_need_hud = 1;
        AOS_IPC->motion_phase = 2u;
        return;
    }
    if (g_chg_view.visible || g_chg_need_hud) {
        charge_view_hide();
        g_chg_need_hud = 0;
        force_hud = 1;
    }

    /* ---------- 1. Adjustable FPS Full-Motion Asuka Wallpaper ---------- */
    int gear=map_gear_index(n3_get_exchanged_data(N3_PROP_GEAR_STATE));
    if(force_hud || gear!=g_last_gear_code) {
        int was_valid = !force_hud && g_last_gear_code>=0 && g_last_gear_code<6 && gear<6;
        if(!shift_hold) shift_started=now_ms;
        shift_hold=was_valid;
        g_gear_anim_ms=now_ms;
        lv_image_set_src(g_ui.mode_img,compact_gear?tile_path(R_mode0+gear):MODE_PATHS[gear]);
        n3_lv_set_bg_color(g_ui.pill_mode,MODE_COLORS[gear],235u);
        g_last_gear_code=gear;
    }
    if(custom_theme_selected()){
        if(!(effects&2))shift_hold=0;
    }
    uint32_t age=now_ms-g_gear_anim_ms;
    uint32_t span=now_ms-shift_started;

    int parking=asuka_is_parking_raw();
    int reverse=asuka_is_reverse_gear();
    int badge=ride_badge(parking,reverse,spd_valid,moving);
    if (intro_visible || g_offchg_active || (g_boot_active && !moving && reverse!=1) || !badge_img) badge=-1;
    int cover=badge>=0 && spd_valid && !moving;
    if(badge>=0 && !cover) badge+=8;
    int dy=0;
    if(shift_hold && (age>=384u || span>=576u || parking || reverse || !spd_valid ||
            l_lvl || r_lvl || intro_visible || g_boot_active || g_offchg_active ||
            critical_hot || g_toast_active || !badge_img)) shift_hold=0;
    if(shift_hold){
        badge=gear;
        cover=1;
        /* Interrupt in-place. Limit a burst to 576 ms of covered speed. */
        int ease=age<128u?256-ease_out_back((int)age*2):
                 age>288u?-ease_out_cubic((int)(age-288u)*256/96):0;
        dy=ease*14/256;
        int alpha=age<128u?(ease>0?255-ease/2:255):255+ease*3/4;
        lv_obj_set_local_style_prop(badge_img,AOS_STYLE_IMAGE_OPA,(uint32_t)alpha,LV_PART_MAIN);
    }
    if(!volt_img) volt_img=make_img(g_ui.root,500,0,&menu_crumb_fld);
    /* ---------- Custom Hot-Loaded Theme Path (Isolated, Auto-Fallback to Built-in) ---------- */
    if (custom_theme_selected()) {
        g_custom_theme_rendering = 1;
        if (g_bg_live) release_bg_cache();
        else if (hud_live) hide_hud();
        if (g_wing_cur_off != -152) update_wing_positions(-152);
        g_boot_active = 0;
        AOS_IPC->motion_phase = 2u;

        /* Only optional theme copies. Stock polling, alerts, lights and TCS stay unconditional. */
        uint32_t needs=(g_te.built && g_te.applied_gen==g_theme.generation)?used_inputs:~0u;
#define NEED(k) (needs & (1u<<(k)))
        int32_t raw_pwr = (NEED(TPROP_POWER_W)||NEED(TPROP_REGEN)) ? n3_get_exchanged_data(N3_PROP_POWER_WATTS) : 0;
        int32_t pwr_w   = (raw_pwr == -1) ? 0 : (int32_t)(int16_t)(raw_pwr & 0xFFFF);
        int tcs_state   = read_tcs_state();
        uint32_t ts_sec = (NEED(TPROP_HOUR)||NEED(TPROP_MINUTE))?(uint32_t)n3_get_exchanged_data(N3_PROP_TIMESTAMP):0;
        int target_spd  = spd_valid ? (int)((speed01 + 5) / 10) : -1;
        if (target_spd > 199) target_spd = 199;
        int range_km    = NEED(TPROP_RANGE_KM)?read_range_km():-1;

        if (!spd_valid) {
            g_drawn_spd = -2;
            g_disp_spd_x16 = -1;
        } else {
            g_disp_spd_x16 = speed_step_x16(g_disp_spd_x16,target_spd,dt_ms,force_hud);
            g_drawn_spd = (g_disp_spd_x16 + 8) >> 4;
        }

        if (tcs_state >= 0 && g_last_tcs >= 0 && tcs_state != g_last_tcs) {
            trigger_toast(tcs_state ? "TCS ENABLED" : "TCS OFF", tcs_state ? 0x46EE96u : 0xFFA424u, now_ms);
        }
        g_last_tcs = tcs_state;

        int32_t t_hh = -1, t_mm = -1;
        if (ts_sec != 0u && ts_sec != 0xFFFFFFFFu) {
            uint32_t sec_day = (ts_sec + 28800u) % 86400u;
            t_hh = (int32_t)(sec_day / 3600u);
            t_mm = (int32_t)((sec_day % 3600u) / 60u);
        }
        int ecu_f = (n3_get_exchanged_data(N3_PROP_ERR_FLAG1) > 0) ||
                    (n3_get_exchanged_data(N3_PROP_ERR_FLAG2) > 0) ||
                    (n3_get_exchanged_data(N3_PROP_ERR_FLAG3) > 0) ||
                    (n3_get_exchanged_data(N3_PROP_ERR_FLAG4) > 0) ||
                    (n3_get_exchanged_data(N3_PROP_ERR_FLAG5) > 0);
        int abs_f = n3_get_exchanged_data(N3_PROP_ABS_FAULT) > 0;
        int ach_f = n3_get_exchanged_data(N3_PROP_ABNORMAL_CHARGER) > 0;
        int32_t fmask = (ecu_f ? 1 : 0) | (abs_f ? 2 : 0) | (ach_f ? 4 : 0) | (h ? 8 : 0) | (c ? 16 : 0);

        int32_t tprops[TPROP_COUNT];
        tprops[TPROP_NONE]        = 0;
        tprops[TPROP_SPEED_KMH]   = spd_valid ? g_drawn_spd : -1;
        tprops[TPROP_GEAR]        = gear;
        tprops[TPROP_SOC]         = soc_valid ? soc : -1;
        tprops[TPROP_RANGE_KM]    = range_km;
        tprops[TPROP_POWER_W]     = pwr_w;
        tprops[TPROP_REGEN]       = (pwr_w < -30) ? 1 : 0;
        tprops[TPROP_HOUR]        = t_hh;
        tprops[TPROP_MINUTE]      = t_mm;
        tprops[TPROP_TURN_L]      = NEED(TPROP_TURN_L) && asuka_is_turn_left_on();
        tprops[TPROP_TURN_R]      = NEED(TPROP_TURN_R) && asuka_is_turn_right_on();
        tprops[TPROP_LAMP_POS]    = NEED(TPROP_LAMP_POS) && asuka_is_lamp_pos_on();
        tprops[TPROP_LAMP_LOW]    = NEED(TPROP_LAMP_LOW) && asuka_is_lamp_low_beam_on();
        tprops[TPROP_LAMP_HIGH]   = NEED(TPROP_LAMP_HIGH) && asuka_is_lamp_high_beam_on();
        tprops[TPROP_LAMP_FOG]    = NEED(TPROP_LAMP_FOG) && asuka_is_lamp_fog_on();
        tprops[TPROP_CRUISE]      = NEED(TPROP_CRUISE) && asuka_is_cruise_on();
        tprops[TPROP_PARK]        = asuka_is_parking_gear();
        tprops[TPROP_CHARGING]    = NEED(TPROP_CHARGING) && n3_get_exchanged_data(N3_PROP_CHARGING_STATUS) > 0;
        tprops[TPROP_TCS]         = tcs_state;
        tprops[TPROP_FAULT_MASK]  = fmask;
        tprops[TPROP_WIFI_CONN]   = (n3_get_exchanged_data(N3_PROP_WIFI_CONN_STATUS) == 2) ? 1 : 0;
        tprops[TPROP_BT_CONN]     = (n3_get_exchanged_data(N3_PROP_BT_BLE_CONN) > 0) ? 1 : 0;
        tprops[TPROP_CP_STATE]    = cp_state;
        tprops[TPROP_RADAR_L_LVL] = l_lvl;
        tprops[TPROP_RADAR_R_LVL] = r_lvl;
        tprops[TPROP_SHIFT_HOLD] = shift_hold;
        tprops[TPROP_VOLTAGE_DV]  = voltage_dv;
        tprops[TPROP_TRIP_KM10]   = trip_distance_km10();
        tprops[TPROP_TRIP_MIN]    = trip_minutes();
        (void)os31_arbitrate(now_ms, wifi_seen && !loss_pending,
                             g_ota_visible || g_pwd_visible || (fmask != 0),
                             critical_hot || l_lvl || r_lvl);
        tprops[TPROP_NAV_DIR]     = (int32_t)g_os31.nav_dir;
        tprops[TPROP_MUSIC_ON]    = (int32_t)g_os31.music_capsule_vis;

#undef NEED
        /* OS3.9.17 (v49): Custom themes never get overridden by stock P-gear/shift badge at speed position */
        int changed=theme_render(now_ms,tprops,force_hud,0);
        perf.wall+=changed;
        if (changed) wake_refresh=1;
        show_badge(-1, 208, 33);
        int hide_def_volt = !(effects&8) || intro_visible || g_offchg_active || ((used_inputs & (1u << TPROP_VOLTAGE_DV)) != 0u);
        show_voltage(voltage_dv, hide_def_volt ? 500 : 374, 31, now_ms);
        int theme_has_turns = (used_inputs & ((1u << TPROP_TURN_L) | (1u << TPROP_TURN_R))) != 0u;
        int ind_mode = (theme_hdr()->flags & THFLAG_SAFETY_BAR) ? 1 : (theme_has_turns ? 0 : 2);
        update_vehicle_indicators(ind_mode, now_ms);
        update_edge_radar_glows(1,l_lvl,r_lvl,(effects&16)?w_in:128u,0);
        update_toast_anim(now_ms, force_hud);
        return;
    }
    g_custom_theme_rendering = 0;
    theme_hide();

    static int paper = -1, prev_de_retiring = 0;
    if (prev_de_retiring && !de_retiring) {
        force_hud = 1;
        wake_refresh = 1;
        if (g_ui.root) lv_obj_invalidate(g_ui.root);
    }
    prev_de_retiring = de_retiring;
    int eff_paper = (profile.opt[OPT_WALLPAPER] >= WALLPAPER_CUSTOM) ? 3 : (int)profile.opt[OPT_WALLPAPER];
    if (paper != eff_paper || force_hud || (!g_bg_live && eff_paper != 2 && !de_retiring)) {
        int next_paper = eff_paper;
        if (paper != next_paper && g_bg_live) release_bg_cache();
        paper = next_paper;
        if (ring_layout != (paper == 3)) {
            ring_layout = paper == 3 && prepare_hud();
            int off=g_wing_cur_off;
            g_wing_cur_off=999;
            update_wing_positions(off);
            force_hud=1;
        }
        ring_bar_active = g_os39_feat.new_ring_ui && (paper == 3) &&
                          ring_layout && !g_ota_visible && !g_offchg_active;
        if (paper == 2) {
            release_bg_cache();
        } else if (ring_layout) {
            ring_anim_tick(now_ms);
            /* OS3.9.17 (v49): Wait until CarPlay CMA is retired before decoding 261KB ring.jpg */
            if (!g_bg_live && !de_retiring) {
                n3_lv_set_size(g_ui.bg_img,480,272);
                lv_image_set_src(g_ui.bg_img,PFX "ring.jpg");
                place(g_ui.bg_img,ring_dx,0);
                lv_obj_invalidate(g_ui.bg_img);
                g_bg_live=1;
                wake_refresh=1;
            }
            if (g_bg_live && !g_boot_active) lv_obj_set_local_style_prop(g_ui.bg_img,AOS_STYLE_IMAGE_OPA,255u,LV_PART_MAIN);
        } else {
            if (!g_bg_live && !de_retiring) {
                n3_lv_set_size(g_ui.bg_img,192,272);
                lv_image_set_src(g_ui.bg_img, ani_frame_path(g_ani_idx));
                lv_image_set_src(g_ui.paper_left,"R:asuka/skin/ani_frames/asuka24/left.jpg");
                lv_image_set_src(g_ui.paper_right,"R:asuka/skin/ani_frames/asuka24/right.jpg");
                place(g_ui.paper_left,0,0);
                place(g_ui.paper_right,336,0);
                lv_obj_invalidate(g_ui.bg_img);
                g_bg_live = 1;
                wake_refresh = 1;
            }
            place(g_ui.bg_img, 144, 0);
            if (g_bg_live && !g_boot_active) lv_obj_set_local_style_prop(g_ui.bg_img, AOS_STYLE_IMAGE_OPA, 255u, LV_PART_MAIN);
        }
    }
    if (!paper && !(AOS_IPC->radar.flags & 1u)) {
        uint32_t next=g_ani_idx;
        if ((!intro_visible || now_ms-intro_t0>=720u) &&
            home_due(now_ms, &next) && next!=g_ani_idx) {
            g_ani_idx=next;
            wake_refresh=1;
            perf.wall++;
            const void *prev_src = lv_image_get_src(g_ui.bg_img);
            if (prev_src) lv_image_cache_drop(prev_src);
            lv_image_set_src(g_ui.bg_img, ani_frame_path(g_ani_idx));
            AOS_IPC->anim_frame_idx = g_ani_idx;
            AOS_IPC->anim_frame_switches++;

        }
    }

    /* V7 display-only self check. Never feed its samples to the live filter. */
    int sweep=-1, test_speed=-1, test_soc=-1;
    if (g_boot_active && (paper == 2 || moving || !spd_valid || l_lvl || r_lvl || g_offchg_active || reverse==1 || critical_hot)) {
        g_boot_active = 0;
        update_wing_positions(0);
        force_hud=1;
        lv_obj_set_local_style_prop(g_ui.bg_img,AOS_STYLE_IMAGE_OPA,paper==2?0u:255u,LV_PART_MAIN);
    }
    if (g_boot_active) {
        uint32_t el = now_ms - g_boot_start_ms;
        if (el < 2048u) {
            int phase=el<768u || el>=1920u?0:el<1344u?(int)el-768:1920-(int)el;
            test_speed=(phase*44)>>8;
            sweep=(phase*6)>>8;
            if(sweep>12) sweep=12;
            if(el<1920u) {
                test_soc=(phase*45)>>8;
                if(test_soc>100) test_soc=100;
            }
            run_boot_choreo(el);
            AOS_IPC->motion_phase = 1u;
        } else {
            g_boot_active = 0;
            lv_obj_set_local_style_prop(g_ui.bg_img, AOS_STYLE_IMAGE_OPA, 255u, LV_PART_MAIN);
            g_wing_cur_off = -1;
            update_wing_positions(0);
            force_hud = 1;
            AOS_IPC->motion_phase = 2u;
        }
    } else {
        if (g_wing_cur_off != 0) {
            uint32_t el = now_ms - g_wing_anim_ms;
            int e = ease_out_back((el >= 520u) ? 256 : (int)((el * 256u) / 520u));
            int off = g_wing_anim_from + (((0 - g_wing_anim_from) * e) >> 8);
            update_wing_positions(off);
        }
        AOS_IPC->motion_phase = 2u;
    }

    /* ---------- 3. Real Vehicle Telemetry (Validated) ---------- */
    int32_t raw_pwr  = n3_get_exchanged_data(N3_PROP_POWER_WATTS);
    int32_t pwr_w    = (raw_pwr == -1) ? 0 : (int32_t)(int16_t)(raw_pwr & 0xFFFF);
    int tcs_state    = read_tcs_state(); /* -2=unsupported, -1=unknown, 0=OFF, 1=ON */
    uint32_t ts_sec  = (uint32_t)n3_get_exchanged_data(N3_PROP_TIMESTAMP);
    static int g_dn_applied = -1;
    int dn_night = day_night_update(n3_get_exchanged_data(0x01702e01u),
                                    n3_get_exchanged_data(N3_PROP_HIGH_BEAM),
                                    n3_get_exchanged_data(0x01b03601u), ts_sec, now_ms);
    if (dn_night != g_dn_applied) {
        uint32_t bg = dn_night ? 0x160C0Eu : 0x1C2430u;
        uint32_t bd = dn_night ? 0xFF7638u : 0x70C8FFu;
        uint8_t opa = dn_night ? 198u : 232u;
        n3_lv_set_bg_color(g_ui.left_wing, bg, opa);
        n3_lv_set_bg_color(g_ui.right_wing, bg, opa);
        n3_lv_set_border(g_ui.left_wing, 1, bd, 175u);
        n3_lv_set_border(g_ui.right_wing, 1, bd, 175u);
        g_dn_applied = dn_night;
    }

    int target_spd = spd_valid ? (int)((speed01 + 5) / 10) : -1;
    if (target_spd > 199) target_spd = 199;
    int range_km = read_range_km();
    uint32_t ts_min = (ts_sec == 0u || ts_sec == 0xFFFFFFFFu) ? 0xFFFFFFFFu : (ts_sec / 60u);

    if (!spd_valid) {
        if (force_hud || g_drawn_spd != -2) {
            if (!ring_layout) draw_speed_digits(0, 0);
            g_drawn_spd = -2;
            g_disp_spd_x16 = -1;
        }
    } else {
        g_disp_spd_x16 = speed_step_x16(g_disp_spd_x16,target_spd,dt_ms,force_hud);
        int shown_spd = test_speed>=0?test_speed:(g_disp_spd_x16 + 8) >> 4;
        if (force_hud || shown_spd != g_drawn_spd) {
            if (!ring_layout) draw_speed_digits(shown_spd, 1);
            g_drawn_spd = shown_spd;
        }
    }

    if(test_soc>=0){ soc=test_soc; soc_valid=1; }
    if (!ring_layout) {
        update_power(pwr_w,sweep,force_hud,now_ms);

        /* ---------- 6. Battery SOC Digits + Width Bar ---------- */
        int eff_soc = soc;
        int eff_soc_valid = soc_valid;
        int soc_key = eff_soc_valid ? eff_soc : -1;
        if (force_hud || soc_key != g_last_soc) {
            draw_soc_digits(eff_soc, eff_soc_valid);
            g_last_soc = soc_key;
        }
        int tgt_soc_w = eff_soc_valid ? ((eff_soc * 116 + 50) / 100) : 0;
        if (eff_soc_valid && eff_soc > 0 && tgt_soc_w < 4) tgt_soc_w = 4;
        if (g_disp_soc_w_x16 < 0 || force_hud || g_boot_active) {
            g_disp_soc_w_x16 = tgt_soc_w * 16;
        } else {
            int d = tgt_soc_w * 16 - g_disp_soc_w_x16;
            if (d != 0) {
                int step = d / 5;
                if (step == 0) step = (d > 0) ? 1 : -1;
                g_disp_soc_w_x16 += step;
            }
        }
        static uint32_t g_drawn_soc_col = 0xFFFFFFFFu;
        int shown_soc_w = (g_disp_soc_w_x16 + 8) >> 4;
        uint32_t soc_col = soc_bar_color(eff_soc_valid ? eff_soc : 0);
        if (force_hud || shown_soc_w != g_drawn_soc_w) {
            n3_lv_set_size(g_ui.bar_soc_fg, shown_soc_w, 8);
            g_drawn_soc_w = shown_soc_w;
        }
        if (force_hud || soc_col != g_drawn_soc_col) {
            n3_lv_set_bg_color(g_ui.bar_soc_fg, soc_col, 245u);
            g_drawn_soc_col = soc_col;
        }

        /* ---------- 8. Range, Clock, Support-Aware TCS, CarPlay Link Badge ---------- */
        if (force_hud || range_km != g_last_range) {
            char buf[16]; fmt_range(buf, range_km);
            argb_draw_text(&rng_fld, buf, 0xF2F5FAu, 2);
            lv_obj_invalidate(g_ui.rng_img);
            g_last_range = range_km;
        }
        if (force_hud || ts_min != g_last_clock_min) {
            char buf[8]; fmt_clock(buf, (ts_min == 0xFFFFFFFFu) ? 0u : (ts_min * 60u));
            argb_draw_text(&clock_fld, buf, 0xF8F6F5u, 0);
            lv_obj_invalidate(g_ui.clock_img);
            g_last_clock_min = ts_min;
        }
        int compact=tcs_state>=0 && !(effects&1);
        int compact_changed=compact!=compact_gear;
        if(compact_changed){
            compact_gear=compact;
            n3_lv_set_size(g_ui.pill_mode,compact?76:116,34);
            place(g_ui.mode_img,compact?15:0,compact?2:0);
            lv_image_set_src(g_ui.mode_img,compact?tile_path(R_mode0+gear):MODE_PATHS[gear]);
            position_readouts(g_wing_cur_off);
        }
        if (force_hud || tcs_state != g_last_tcs || compact_changed) {
            if (tcs_state < 0 || (effects&1)) {
                /* Unsupported (-2) or Unknown/Error (-1): hide badge, NEVER show false TCS ON */
                place(g_ui.tcs_img, 220, 0);
                lv_obj_set_local_style_prop(g_ui.tcs_img, AOS_STYLE_IMAGE_OPA, 0u, LV_PART_MAIN);
            } else {
                lv_image_set_src(g_ui.tcs_img, tcs_state ? PATH_TCS_ON : PATH_TCS_OFF);
                place(g_ui.tcs_img, -10, 222);
                lv_obj_set_local_style_prop(g_ui.tcs_img, AOS_STYLE_IMAGE_OPA, 255u, LV_PART_MAIN);
            }
            if (tcs_state>=0 && g_last_tcs >= 0 && tcs_state != g_last_tcs)
                trigger_toast(tcs_state ? "TCS ENABLED" : "TCS OFF", tcs_state ? 0x46EE96u : 0xFFA424u, now_ms);
            g_last_tcs = tcs_state;
        }
        if (force_hud || cp_state != g_last_cp) {
            lv_image_set_src(g_ui.cp_img, CP_PATHS[cp_state]);
            g_last_cp = cp_state;
        }
    } else if (tcs_state >= 0 && g_last_tcs >= 0 && tcs_state != g_last_tcs) {
        trigger_toast(tcs_state ? "TCS ENABLED" : "TCS OFF", tcs_state ? 0x46EE96u : 0xFFA424u, now_ms);
        g_last_tcs = tcs_state;
    } else {
        g_last_tcs = tcs_state;
    }

    update_vehicle_indicators(1, now_ms);
    if(shift_hold && (ready_blocked || g_toast_active)){
        shift_hold=cover=0;
        badge=-1;
    }
    int hide_speed=cover && !ring_layout;
    int special=badge>=0;
    if(covered!=hide_speed || special!=special_mode){
        special_mode=special;
        covered=hide_speed;
        position_readouts(g_wing_cur_off);
        place(g_ui.kmh_img,covered?500:44,128);
    }
    if (ring_layout) {
        ring_anim_tick(now_ms);
        if (g_bg_live && ring_dx != ring_last_dx) place(g_ui.bg_img, ring_dx, 0);
    }
    show_badge(badge,cover?(ring_layout?172+ring_dx:8+g_wing_cur_off):208,
               cover?(ring_layout?82:58)+dy:62);
    cover_ring=cover;
    if(intro_visible || g_offchg_active) show_voltage(-1,500,0,now_ms);
    else show_voltage(voltage_dv,ring_layout?323:374,ring_layout?246:31,now_ms);
    if(ring_layout){
        int hud_dirty=draw_hud(now_ms,gear,g_drawn_spd,soc_valid?soc:-1,range_km,ts_sec,
                            pwr_w < -30,l_lvl,r_lvl,(effects&1)?-1:tcs_state,shift_hold,
                            !g_boot_active && !g_offchg_active && !ready_blocked && !critical_hot &&
                            !parking && !reverse && spd_valid && gear<6 && !g_toast_active && !g_tt_slot_cnt,
                            g_toast_active || critical_hot || l_lvl || r_lvl);
        perf.wall+=hud_dirty;
        if(hud_dirty) wake_refresh=1;
    }
    update_edge_radar_glows(1,l_lvl,r_lvl,w_in,0);
    update_toast_anim(now_ms, force_hud);
}

/* ---------- Safe No-Op Vtable ONLY for Stock View Manager *(0x403850C4) ---------- */
/* P0-B CRITICAL FIX: *(0x403806CC) is the stock UART/CAN Event Manager (0x4036BE94)
 * initialized by 0x40032118. It MUST NEVER be overwritten! Only *(0x403850C4)
 * (stock UI view manager 0x4036C0C0) is redirected here. */
static int32_t aos_safe_noop(void) { return 0; }
static const void *const g_safe_noop_vtable[16] = {
    aos_safe_noop, aos_safe_noop, aos_safe_noop, aos_safe_noop,
    aos_safe_noop, aos_safe_noop, aos_safe_noop, aos_safe_noop,
    aos_safe_noop, aos_safe_noop, aos_safe_noop, aos_safe_noop,
    aos_safe_noop, aos_safe_noop, aos_safe_noop, aos_safe_noop,
};

static void install_safe_view_vtable(void) {
    *(volatile uint32_t *)0x403850C4u = (uint32_t)(uintptr_t)g_safe_noop_vtable;
}

/* ---------- Entry Point at 0x40660000 ---------- */
__attribute__((section(".entry"), used, noinline))
uint32_t custom_lvgl_hook(uint32_t early_tag) {
    if (early_tag == 0x40222824u) {
        install_safe_view_vtable();
        return 0u;
    }

    uint32_t now_ms = N3_RT_TICK_MS;
    uint32_t dt_ms = (g_motion_last_ms == 0u) ? 16u : (now_ms - g_motion_last_ms);
    if (dt_ms > 100u) dt_ms = 100u;
    g_motion_last_ms = now_ms;

    if (N3_CUSTOM_STATUS->magic != 0x4E334346u) {
        install_safe_view_vtable();
        N3_CUSTOM_STATUS->magic = 0x4E334346u;
        N3_CUSTOM_STATUS->version = AOS_VERSION;
    }
    static int once;
    if (!once) { tnet_init_once(); reset_all(); once = 1; }
    N3_CUSTOM_STATUS->tick_count++;
    AOS_IPC->guest_tick_ms = now_ms;

    /* Match stock 0x4004F85C / 0x400408BA / 0x40048A00:
     * 0 / >24 (0xFF) = off/standby; 5 = stock silent/screen-off charging state;
     * 2 = off-charging (poweroff_charge_view: auto-sleep after 30s, wake on key);
     * {4,6,12,18,19,20,22,23,24} = VCU boot password entry/lockout UI. */
    int32_t power_mode = n3_get_exchanged_data(N3_PROP_POWER_ON_MODE);
    int pwd_mode = is_pwd_power_mode(power_mode);
    int powered = (power_mode > 0 && power_mode <= 24 && power_mode != 5) ? 1 : 0;
    /* Charging and power mode are separate VCU signals. Keep vehicle polling
       alive while a powered, parked vehicle only blanks its display. */
    int backend_powered = powered;
    int charging = powered && !pwd_mode && (power_mode == 2 ||
        (n3_get_exchanged_data(N3_PROP_CHARGING_STATUS)==1 &&
         n3_get_exchanged_data(N3_PROP_PARKING_STATE)==1));
    int eligible = charging && n3_get_exchanged_data(N3_PROP_DISPLAY_SPEED)==0 &&
        n3_get_exchanged_data(0x00500a01u)==0 &&
        n3_get_exchanged_data(N3_PROP_ABNORMAL_CHARGER)==0 &&
        n3_get_exchanged_data(N3_PROP_HIGH_TEMP_WARN)==0 &&
        n3_get_exchanged_data(N3_PROP_LOW_TEMP_WARN)==0 &&
        n3_get_exchanged_data(N3_PROP_ABS_FAULT)==0 &&
        n3_get_exchanged_data(N3_PROP_ERR_FLAG1)==0 &&
        n3_get_exchanged_data(N3_PROP_ERR_FLAG2)==0 &&
        n3_get_exchanged_data(N3_PROP_ERR_FLAG3)==0 &&
        n3_get_exchanged_data(N3_PROP_ERR_FLAG4)==0 &&
        n3_get_exchanged_data(N3_PROP_ERR_FLAG5)==0;
    int kc = eligible ? n3_get_exchanged_data(N3_PROP_KEY_CODE) : 0;
    int ks = eligible ? n3_get_exchanged_data(N3_PROP_KEY_STATUS) : 0;
    int action = charge_sleep(now_ms,eligible,kc,ks);
    g_offchg_active = eligible;
    g_last_power_mode = power_mode;
    if (action == CHARGE_SLEEP) powered = 0;
    if (action == CHARGE_WAKE && (kc==1 || kc==2 || kc==5 || kc==9)) {
        n3_set_exchanged_data(N3_PROP_KEY_CODE,0);
        n3_set_exchanged_data(N3_PROP_KEY_STATUS,0);
    }

#ifdef ASUKA_QEMU
    if (*(volatile uint8_t *)0x4067ffc7u == 1u) { powered = 0; pwd_mode = 0; }
#endif
    /* P0-B: Always preserve stock UART/CAN event pump, 300ms VCU poll, heartbeat, Wi-Fi/SOS/key unpack & devid sync */
    pump_stock_backend_side_effects(now_ms, backend_powered || pwd_mode);

    int radar_just_linked = uart_radar_poll(now_ms);
    static int theme_boot_synced = 0;
    int ready = build_ui_once();
    /* OTA state also runs in the resource-free recovery view. */
    if (update_ota_lifecycle(now_ms) || !ready || !powered || pwd_mode)
        tnet_suspend();
    if(de_retiring && powered && !pwd_mode && !g_ota_visible) {
        if (asuka_de_retire()) { wake_refresh = 1; if (g_ui.root) lv_obj_invalidate(g_ui.root); }
    }
    if (ready) {
        if (!theme_boot_synced) {
            prefs_load_on_boot(theme_is_active());
            sync_theme_slot();
            theme_boot_synced = 1;
        }
        wake_refresh=0;
        if (!powered || pwd_mode || g_ota_visible) {
            critical_hot=0;
            g_toast_active=0;
            update_toast_anim(now_ms,1);
            g_was_proj=0;
            place(g_ui.carwithin_img,500,0);
            g_carwithin_dsc.data = (const void *)0x403270BCu;
            asuka_de_dual_teardown();
            asuka_fx_stop();
            charge_view_hide();
            voltage_stop();
            show_voltage(-1,500,0,now_ms);
            show_badge(-1,0,0);
            stop_settings();
        }
        if(pwd_mode){ring_bar_active=0;router_on_urgent();ring_anim_reset();intro_stop();theme_hide();}
        update_password_overlay(power_mode, pwd_mode);
        /* OS3.9.1: Re-arm boot intro on BT proximity/welcome/password/off-charge -> ride power_mode==1 */
        {
            static int prev_intro_pm = 0, prev_intro_pwd = 0, prev_intro_chg = 0;
            if (powered && !g_ota_visible &&
                intro_should_rearm(prev_intro_pm, (int)power_mode, prev_intro_pwd, pwd_mode, prev_intro_chg, g_offchg_active)) {
                intro_reset();
                g_power_on_ms = now_ms;
            }
            prev_intro_pm = powered ? (int)power_mode : 0;
            prev_intro_pwd = pwd_mode;
            prev_intro_chg = g_offchg_active;
        }
        if (!pwd_mode) {
            update_cockpit(powered, now_ms, dt_ms, radar_just_linked);
        }
        prefs_poll(now_ms, powered && !pwd_mode && !g_ota_visible && !g_was_proj && g_tnet.stage_fd < 0);
    }

    /* Trigger LVGL refresh only when an animation or HUD frame actually updated */
    int any_anim = wake_refresh || intro_visible || g_boot_active || shift_hold || ring_anim_active ||
                   (!page && !g_chg_view.visible && g_wing_cur_off != 0) ||
                   (page && panel_anim_live);
    if (ready && any_anim && powered && !pwd_mode && !g_ota_visible) {
        request_refresh();
        diag_ui_refresh_cnt++;
    }
    diag_ring_wp_opt = profile.opt[OPT_WALLPAPER];
    diag_ring_flags = (uint8_t)((ring_layout ? 1u : 0u) | (ring_bar_active ? 2u : 0u) |
                      (hud_live ? 4u : 0u) | (g_offchg_active ? 8u : 0u) |
                      (ring_menu_open ? 16u : 0u) | ((ring_sub & 1u) << 5) |
                      (g_bg_live ? 64u : 0u) | (theme_is_active() ? 128u : 0u));
    uint32_t gui_begin=N3_RT_TICK_MS;
    uint32_t delay = lv_timer_handler();
    uint32_t gui_spent = N3_RT_TICK_MS - gui_begin;
    diag_ui_gui_frames++;
    diag_ui_gui_sum_ms += gui_spent;
    if (gui_spent > diag_ui_gui_max_ms) diag_ui_gui_max_ms = (gui_spent > 65535u) ? 65535u : (uint16_t)gui_spent;
    if (gui_spent >= 33u) diag_ui_slow_cnt++;
    if(page && panel_anim_live && delay>16u)delay=16u;
    if(g_was_proj){
        cp_max(&cp_stats.gui_ms,gui_spent);
        if((N3_NAVI_FRAME_DIRTY || de_state()==DE_READY) && delay>1u) delay=1u;
        else if(g_de_dual.vi_active && delay>4u) delay=4u;
    }
    int is_static_ui = (!page && !g_boot_active && !shift_hold && !ring_anim_active && g_drawn_spd <= 0);
    fps_gov_tick(now_ms, gui_spent+ve_elapsed, cp_stats.no_mem, powered && !g_ota_visible, is_static_ui);
    ve_elapsed=0;
    unsigned target_rate=fps_gov_effective(ring_layout?ring_rate:home_rate, is_static_ui);
    if (ready && g_te.live && !intro_visible && !page && powered && !pwd_mode && !g_ota_visible &&
        theme_is_active() && theme_hdr()->bg_mode>=TBG_ANIM_FULL && theme_hdr()->bg_frame_count>1) {
        unsigned fps=theme_rate(theme_hdr()->bg_fps);
        target_rate=fps;
        unsigned due=(1000u-g_te.clock.budget%1000u+fps-1u)/fps;
        unsigned spent=N3_RT_TICK_MS-now_ms;
        due=spent>=due?1u:due-spent;
        if(delay>due) delay=due;
    }
    /* Only request an earlier wake for a visible moving ring or active 60fps shift/sidebar FX. */
    if(powered && !pwd_mode && !page && !g_ota_visible) {
        if (hud_live && g_drawn_spd > 0) {
            uint32_t due = (1000u - ring_credit + ring_rate - 1) / ring_rate;
            if (delay > due) delay = due;
        }
        if ((shift_hold || ring_anim_active) && delay > 16u) {
            delay = 16u;
        }
    }
    int disp_on = powered || pwd_mode || g_ota_visible;
    allow_local_pwm=powered&&!pwd_mode&&ready;
    update_hardware_display(disp_on, now_ms);

    if (disp_on && delay > 16u) delay = 16u;
    #ifdef ASUKA_QEMU
    if (!disp_on && delay > 40u) delay = 40u;
#else
    if (!disp_on && charging && delay > 40u) delay = 40u;
#endif
    if (!powered || g_ota_visible || !g_ui_built) {
        perf_reset();
        cp_stats=(ProjectionStats){0};
    } else if (perf_tick(now_ms,N3_RT_TICK_MS,page,target_rate)) {
        int32_t sock=N3_RTCP_SOCK_FD;
        const void *peer=N3_RTCP_PEER_PTR;
        if(wifi_seen && !loss_pending && has_frame && N3_RT_TICK_MS-arrival<1500u &&
           N3_RTCP_PEER_ACTIVE==1u && sock>=0 && peer){
            (void)n3_lwip_sendto(sock,perf.packet,sizeof perf.packet,8,peer,16);
            if(g_was_proj || cp_stats.no_mem){
                static uint8_t diag[32]={0x89,204,0,7,0,0,0,1,'N','3','P','F',3};
                perf16(diag+16,now_ms>>16);
                perf16(diag+18,now_ms&65535u);
                cp_stats.span_ms=(uint16_t)((perf.packet[16+16*((perf.packet[13]+15)&15)+4]<<8)|
                                            perf.packet[16+16*((perf.packet[13]+15)&15)+5]);
                /* Little-endian RV32 statistics only. */
                _Static_assert(sizeof cp_stats==12,"projection metrics ABI");
                for(unsigned i=0;i<12;i++) diag[20+i]=((uint8_t *)&cp_stats)[i];
                (void)n3_lwip_sendto(sock,diag,sizeof diag,8,peer,16);
            }
        }
        cp_stats=(ProjectionStats){0};
    }
    return delay;
}
