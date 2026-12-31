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
#define ASUKA_RT_HEAP 1
#define AM_FIELDS(X) X(px) X(perf_win) X(pp_trace_buf) X(v66_st) X(roi_st) X(ha) X(trfs) X(prefs) X(chg_view) X(cgov) X(mem_budget) X(cp_lat) X(radar_pol) X(ve_surf) X(handoff) X(home_perf) X(boot_audit) X(psched) X(fps_gov) X(mios_fx) X(mios_dock) X(trip) X(roi_slots) X(fld) X(misc)
#define SLOT(n) RT_##n,
enum { AM_FIELDS(SLOT) RT_COUNT };
#undef SLOT
static void *g_rt[RT_COUNT];
static __attribute__((noinline)) void fx_zero(void *p, unsigned n);
#include "n3_api.h"

/* V78: Direct RV32 jal thunks for high-frequency stock ROM function pointers.
 * Eliminates repeated 10-12 B lui+addi+jalr sequences while preserving exact stock ABI. */
static __attribute__((noinline)) int32_t aos_thunk_get_prop(uint32_t id) {
    return ((n3_get_exchanged_data_fn)0x40172FC0u)(id);
}
static __attribute__((noinline)) void aos_thunk_set_prop(uint32_t id, int32_t val) {
    ((n3_set_exchanged_data_fn)0x4017302Eu)(id, val);
}
static __attribute__((noinline)) void aos_thunk_style_prop3(lv_obj_t *obj, uint32_t prop, uint32_t val) {
    ((lv_obj_set_local_style_prop_fn)0x401B285Cu)(obj, prop, val, LV_PART_MAIN);
}
#define aos_thunk_style_prop(obj, prop, val, sel) aos_thunk_style_prop3((obj), (prop), (val))
static __attribute__((noinline)) void aos_thunk_img_src(lv_obj_t *img, const void *src) {
    ((lv_image_set_src_fn)0x401CE50Eu)(img, src);
}
static __attribute__((noinline)) void aos_thunk_set_size(lv_obj_t *obj, int32_t w, int32_t h) {
    aos_thunk_style_prop3(obj, LV_STYLE_WIDTH, (uint32_t)w);
    aos_thunk_style_prop3(obj, LV_STYLE_HEIGHT, (uint32_t)h);
}
static __attribute__((noinline)) void aos_thunk_set_bg(lv_obj_t *obj, uint32_t rgb, uint8_t opa) {
    aos_thunk_style_prop3(obj, LV_STYLE_BG_COLOR, rgb & 0x00FFFFFFu);
    aos_thunk_style_prop3(obj, LV_STYLE_BG_OPA, opa);
}
static __attribute__((noinline)) void aos_thunk_set_border(lv_obj_t *obj, int32_t w, uint32_t rgb, uint8_t opa) {
    aos_thunk_style_prop3(obj, LV_STYLE_BORDER_WIDTH, (uint32_t)w);
    aos_thunk_style_prop3(obj, LV_STYLE_BORDER_COLOR, rgb & 0x00FFFFFFu);
    aos_thunk_style_prop3(obj, LV_STYLE_BORDER_OPA, opa);
}
static __attribute__((noinline)) void aos_thunk_set_pad(lv_obj_t *obj, int32_t pad) {
    static const uint8_t pp[4] = { LV_STYLE_PAD_TOP, LV_STYLE_PAD_BOTTOM, LV_STYLE_PAD_LEFT, LV_STYLE_PAD_RIGHT };
    for (int i = 0; i < 4; i++) aos_thunk_style_prop3(obj, pp[i], (uint32_t)pad);
}
#undef n3_get_exchanged_data
#undef n3_set_exchanged_data
#undef lv_obj_set_local_style_prop
#undef lv_image_set_src
static __attribute__((noinline)) uint32_t aos_prop_decode(uint32_t code) {
    uint32_t b = code & 0xFFu;
    if (code < 256u) return (b << 19) | (b << 8) | 1u;
    if (code < 512u) return ((b - 0x51u) << 20) | (b << 8) | 2u;
    return ((b - 0x95u) << 21) | (b << 8) | 4u;
}
static __attribute__((noinline)) int32_t aos_thunk_get_prop_c(uint32_t code) {
    return aos_thunk_get_prop(aos_prop_decode(code));
}
static __attribute__((noinline)) void aos_thunk_set_prop_c(uint32_t code, int32_t val) {
    aos_thunk_set_prop(aos_prop_decode(code), val);
}
static __attribute__((noinline)) void aos_thunk_img_clear(lv_obj_t *img) {
    aos_thunk_img_src(img, NULL);
}
static __attribute__((noinline)) void aos_thunk_set_bg255(lv_obj_t *obj, uint32_t rgb) {
    aos_thunk_set_bg(obj, rgb, 255u);
}
#define AOS_P1_OK(p) (((p) & 0xFFu) == 1u && ((p) >> 16) == ((((p) >> 8) & 0xFFu) << 3))
#define AOS_P2_OK(p) (((p) & 0xFFu) == 2u && (((p) >> 8) & 0xFFu) >= 0x51u && ((p) >> 16) == (((((p) >> 8) & 0xFFu) - 0x51u) << 4))
#define AOS_P4_OK(p) (((p) & 0xFFu) == 4u && (((p) >> 8) & 0xFFu) >= 0x95u && ((p) >> 16) == (((((p) >> 8) & 0xFFu) - 0x95u) << 5))
#define AOS_P_OK(p)  (AOS_P1_OK((uint32_t)(p)) || AOS_P2_OK((uint32_t)(p)) || AOS_P4_OK((uint32_t)(p)))
#define AOS_PCODE(p) ((uint16_t)(AOS_P1_OK((uint32_t)(p)) ? (((uint32_t)(p) >> 8) & 0xFFu) : \
                                 AOS_P2_OK((uint32_t)(p)) ? (256u + (((uint32_t)(p) >> 8) & 0xFFu)) : \
                                 (512u + (((uint32_t)(p) >> 8) & 0xFFu))))
#define n3_get_exchanged_data(p) \
    (__builtin_constant_p(p) && AOS_P_OK(p) ? aos_thunk_get_prop_c(AOS_PCODE(p)) : aos_thunk_get_prop((uint32_t)(p)))
#define n3_set_exchanged_data(p, v) \
    (__builtin_constant_p(p) && AOS_P_OK(p) ? aos_thunk_set_prop_c(AOS_PCODE(p), (v)) : aos_thunk_set_prop((uint32_t)(p), (v)))
#define lv_obj_set_local_style_prop(obj, prop, val, sel) aos_thunk_style_prop3((obj), (prop), (val))
#define lv_image_set_src(img, src) \
    (__builtin_constant_p(src) && (const void *)(src) == NULL ? aos_thunk_img_clear(img) : aos_thunk_img_src((img), (src)))
#define n3_lv_set_size               aos_thunk_set_size
#define n3_lv_set_bg_color(o, c, a) \
    (__builtin_constant_p(a) && (uint8_t)(a) == 255u ? aos_thunk_set_bg255((o), (c)) : aos_thunk_set_bg((o), (c), (a)))
#define n3_lv_set_border             aos_thunk_set_border
static __attribute__((noinline)) void aos_thunk_set_pos(lv_obj_t *obj, int32_t x, int32_t y) {
    aos_thunk_style_prop3(obj, LV_STYLE_X, (uint32_t)x);
    aos_thunk_style_prop3(obj, LV_STYLE_Y, (uint32_t)y);
}
static __attribute__((noinline)) void aos_thunk_img_opa(lv_obj_t *obj, uint32_t opa) {
    aos_thunk_style_prop3(obj, 84u, opa);
}
static __attribute__((noinline)) void aos_thunk_label_text(lv_obj_t *l, const char *t) {
    ((lv_label_set_text_fn)0x401CF42Cu)(l, t);
}
static __attribute__((noinline)) void aos_thunk_text_color(lv_obj_t *o, uint32_t rgb) {
    aos_thunk_style_prop3(o, LV_STYLE_TEXT_COLOR, rgb & 0x00FFFFFFu);
}
#undef lv_label_set_text
#define lv_label_set_text            aos_thunk_label_text
#define n3_lv_set_text_color         aos_thunk_text_color
#define n3_lv_set_pad_all            aos_thunk_set_pad
#define n3_lv_set_pos                aos_thunk_set_pos

#define ASUKA_VEHICLE_STATE_IMPLEMENTATION
#include "vehicle_state.h"
#include "os3_glyphs_4bit.h"

/* ---------- Verified TFT 1945 LVGL v9.1 & Hardware Symbols ---------- */
#define LV_OBJ_FLAG_HIDDEN       0x00000001u
#define LV_OBJ_FLAG_CLICKABLE    0x00000002u
#define LV_OBJ_FLAG_SCROLLABLE   0x00000010u

#define AOS_STYLE_RADIUS         12u  /* lv_obj_set_style_radius (0x401B2DB8) */
#define AOS_STYLE_CLIP_CORNER    45u  /* lv_obj_set_style_clip_corner (0x401B2DC6) */
#define AOS_STYLE_IMAGE_OPA      84u  /* lv_obj_set_style_image_opa (0x401B2D50) */

/* Vehicle exchanged_data N3_PROP_* IDs are centralized in vehicle_state.h */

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
static __attribute__((noinline)) int32_t aos_thunk_lwip_sendto(int32_t s, const void *d, uint32_t sz, int32_t fl, const void *to, uint32_t tl) {
    return ((n3_lwip_sendto_fn)0x4015BBF4u)(s, d, sz, fl, to, tl);
}
#define n3_lwip_sendto           aos_thunk_lwip_sendto

typedef void (*lv_label_set_long_mode_fn)(lv_obj_t *label, uint32_t long_mode);
#define lv_label_set_long_mode ((lv_label_set_long_mode_fn)0x401CF5A8u)
#define LV_LABEL_LONG_DOT      1u
/* Verified stock TFT 1945 load_fonts (0x4006B952) MiSans_Demibold.ttf FreeType lv_font_t* */
#define N3_MISANS_10_PTR       (*(const void *volatile *)0x40394578u)
#define N3_MISANS_12_PTR       (*(const void *volatile *)0x4039457Cu)
static __attribute__((noinline)) const void *lv_image_get_src(lv_obj_t *obj){
    return ((lv_image_get_src_fn)0x401CE0E4u)(obj);
}
static __attribute__((noinline)) void aos_thunk_cache_drop(const void *src) {
    ((lv_image_cache_drop_fn)0x401C7ED6u)(src);
}
static __attribute__((noinline)) void aos_thunk_cache_drop_all(void) {
    aos_thunk_cache_drop(NULL);
}
static __attribute__((noinline)) void aos_thunk_invalidate(const lv_obj_t *obj) {
    ((lv_obj_invalidate_fn)0x401AF4B0u)(obj);
}
#define lv_image_cache_drop(p) (__builtin_constant_p(p) && (const void *)(p) == NULL ? aos_thunk_cache_drop_all() : aos_thunk_cache_drop(p))
#define lv_obj_invalidate     aos_thunk_invalidate
static __attribute__((noinline)) void aos_thunk_disp_en(int32_t e) { ((n3_display_enable_fn)0x400A0052u)(e); }
static __attribute__((noinline)) void aos_thunk_pwm_set(int32_t p) { ((n3_pwm_backlight_fn)0x400A016Cu)(p); }
static __attribute__((noinline)) int32_t aos_thunk_navi_ctrl(void *c, int32_t cmd) { return ((n3_navi_video_ctrl_fn)0x40198522u)(c, cmd); }
static __attribute__((noinline)) int32_t aos_thunk_wifi_conn(void) { return ((n3_wifi_conn_fn)0x4002745Eu)(); }
static __attribute__((noinline)) int32_t aos_thunk_romfs_mount(const char *r, const char *v, int32_t o) { return ((n3_lv_fs_romfs_mount_fn)0x401C4310u)(r, v, o); }
static __attribute__((noinline)) void aos_thunk_upg_setup(void) { ((n3_void_fn)0x40030EF4u)(); }
#define n3_display_enable     aos_thunk_disp_en
#define n3_pwm_backlight_set  aos_thunk_pwm_set
#define n3_system_reboot      ((n3_int_void_fn)0x400A07C6u)
#define n3_lv_fs_romfs_mount  aos_thunk_romfs_mount
#define n3_fw_env_open        ((n3_int_void_ret_fn)0x401AB5D0u)
#define n3_fw_getenv          ((n3_getenv_fn)0x401AB2B6u)
#define n3_fw_env_close       ((n3_void_fn)0x401AB88Au)
#define n3_navi_video_ctrl    aos_thunk_navi_ctrl
#define n3_periodic_2d8aa     ((n3_periodic_2d8aa_fn)0x4002D8AAu)
#define n3_wifi_is_connected  aos_thunk_wifi_conn
#define n3_update_devid       ((n3_void_fn)0x401A8C56u)
#define n3_tft_upgrade_setup  aos_thunk_upg_setup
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

typedef struct {
    lv_obj_t *root;
    lv_obj_t *bg_img;
    lv_obj_t *carwithin_img;
    lv_obj_t *tt_turn_l;
    lv_obj_t *tt_turn_r;
    lv_obj_t *tt_rail;
    lv_obj_t *tt_slot[4];
    lv_obj_t *toast_box;
    lv_obj_t *toast_bar;
    lv_obj_t *toast_img;
    lv_obj_t *glow_l;
    lv_obj_t *glow_r;
    lv_obj_t *ota_box;
    lv_obj_t *ota_card;
    lv_obj_t *ota_ico;
    lv_obj_t *ota_title_img;
    lv_obj_t *ota_sub_img;
    lv_obj_t *ota_bar_bg;
    lv_obj_t *ota_bar_fg;
    lv_obj_t *pwd_box;
    lv_obj_t *pwd_card;
    lv_obj_t *pwd_title_img;
    lv_obj_t *pwd_sub_img;
    lv_obj_t *pwd_slot[6];
    lv_obj_t *pwd_dig[6];
    lv_obj_t *pwd_dot[6];
} AsukaUI;

typedef struct {
    unsigned diag_last, diag_errors;
    unsigned loop_samples, loop_over16, loop_peak, loop_relaxed;
    unsigned music_ms, music_n, music_gui, music_slow, music_swaps, cp_raw_n, cp_direct_ms;
    unsigned home_active_ms, home_ticks, home_swaps, home_park_loops;
    unsigned cp_loops, cp_wall, cp_relaxed, cp_peak;
    uint32_t diag_ge2d_s2_last_ms, diag_ge2d_sum_last_ms;
    uint32_t diag_ui_refresh_cnt, diag_ui_gui_frames, diag_ui_gui_sum_ms;
    uint32_t diag_cp_enter_cnt, diag_cp_no_mem_total;
    unsigned boot_first_ms, boot_last_ms, boot_holds, boot_route;
    unsigned cp_start_tick, cp_seen_total, cp_shown_total, cp_duration, cp_gui_peak, cp_copy_peak;
    unsigned diag_retry_at;
    uint16_t diag_ui_gui_max_ms;
} DiagHeapCounters;
static DiagHeapCounters *g_dc;
#define ASUKA_DIAG_HEAP_COUNTERS 1

typedef struct {
    LvImgDsc image;
    lv_obj_t *obj;
    uintptr_t raw;
    uint32_t start,last,elapsed,flip;
    int dir,prev;
    unsigned valid,safe,provider;
} PageSnapshot;
typedef struct {
    LvImgDsc dsc[4];
    lv_obj_t *fx_obj[7];
    unsigned fx_ok[6];
    const char *tt_slot_src[4];
    AsukaUI ui;
    int32_t tprops[32];
    PageSnapshot snapshot;
    LvImgDsc glow_pair[2];
    uintptr_t glow_base;
} MiscRtBlock;
_Static_assert(__builtin_offsetof(MiscRtBlock,snapshot)==468 && __builtin_offsetof(MiscRtBlock,glow_pair)==536,"observer layout");
static MiscRtBlock *g_misc_p;
static inline MiscRtBlock *misc_rt_get(void) { return g_misc_p; }
#define MISC_RT_CACHE() MiscRtBlock *const g_misc_p = misc_rt_get(); (void)g_misc_p
#define g_cov_dsc      (g_misc_p->dsc[0])
#define g_cov_lg_dsc   (g_misc_p->dsc[1])
#define g_hge_wp_dsc   (g_misc_p->dsc[2])
#define g_hge_anim_dsc (g_misc_p->dsc[3])
#define fx_obj         (g_misc_p->fx_obj)
#define fx_ok          (g_misc_p->fx_ok)
#define g_tt_slot_src  (g_misc_p->tt_slot_src)
#define g_ui           (g_misc_p->ui)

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
    static ArgbField name##_fld = {0x0919u, (width), (height), (uint16_t)I4_STRIDE(width), 0u, I4_BYTES(width, height), NULL, NULL}

typedef union {
    uint32_t mark[I4_WORDS(144, 24)];
    struct {
        uint32_t title[I4_WORDS(224, 13)];
        uint32_t sub[I4_WORDS(224, 13)];
    } ota;
    struct {
        uint32_t toast[I4_WORDS(144, 13)];
        uint32_t crumb[I4_WORDS(54, 13)];
        struct {
            uint32_t status[I4_WORDS(144, 13)];
            uint32_t eta[I4_WORDS(64, 13)];
            uint32_t volt[I4_WORDS(56, 13)];
        } chg;
    } hud;
} PxPool;
#define g_px_pool ((PxPool *)g_rt[RT_px])
#define g_fld     ((ArgbField *)g_rt[RT_fld])
#define toast_fld      (g_fld[0])
#define ota_title_fld  (g_fld[1])
#define ota_sub_fld    (g_fld[2])
#define mark_fld       (g_fld[3])
#define menu_crumb_fld (g_fld[4])
#define chg_status_fld (g_fld[5])
#define chg_eta_fld    (g_fld[6])
#define chg_volt_fld   (g_fld[7])
static uint8_t g_ota_need_hud_redraw = 0;

static int16_t lamp_mask=-1;

static void argb_clear(ArgbField *f) {
    if (!f->data) return;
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

static __attribute__((noinline)) void argb_draw_text3(ArgbField *f, const char *s, uint32_t rgb) {
    if (!f->data) return;
    argb_clear(f);
    uint32_t *pal = (uint32_t *)(void *)f->data;
    uint32_t rgb_masked = rgb & 0x00FFFFFFu;
    for (uint32_t i = 1u; i < 16u; i++) pal[i] = ((i * 17u) << 24) | rgb_masked;
    uint8_t *px = f->data + 64u;
    uint32_t stride = f->stride;

    int tw = measure_text(s);
    int pen_x = ((int)f->w - tw) >> 1;

    while (*s) {
        const aos_glyph_t *g = find_glyph((uint8_t)*s);
        int gw = g->wh >> 4, gh = g->wh & 15;
        int gx = (int)(g->xy_off >> 4) - 4, gy = (int)(g->xy_off & 15);
        if (gw > 0 && gh > 0) {
            const uint8_t *src = &AOS_GLYPH_ALPHA2[g->off];
            for (int y = 0; y < gh; y++) {
                int dy = gy + y;
                if ((unsigned)dy >= f->h) continue;
                uint8_t *row = px + (unsigned)dy * stride;
                int row_off = y * gw;
                for (int x = 0; x < gw; x++) {
                    int dx = pen_x + gx + x;
                    if ((unsigned)dx >= f->w) continue;
                    int idx = row_off + x;
                    uint8_t q = (uint8_t)((src[idx >> 2] >> (6 - 2 * (idx & 3))) & 3u);
                    if (!q) continue;
                    uint8_t a = (uint8_t)(q * 5u);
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
#define argb_draw_text(f, s, rgb, align) argb_draw_text3((f), (s), (rgb))

/* ---------- Asset Paths (Dedicated Safe-Slot ROMFS: /data/asuka/asuka_os26.rfs) ---------- */
/* Stock /data/romfs/default.rfs is NEVER modified or overwritten! */
#define ASUKA_ROMFS_FILE "/data/asuka/asuka_os26.rfs"
#define ASUKA_ROMFS_VOL  "asuka"
#define PFX "R:asuka/skin/asuka_os/"

static __attribute__((noinline)) const char *aos_pfx(const char *rel) {
    static char p[48] = PFX;
    unsigned i = sizeof(PFX) - 1u;
    while (*rel && i + 1u < sizeof(p)) p[i++] = *rel++;
    p[i] = '\0';
    return p;
}

/* LVGL copies file paths at set_src, as for the ring tile renderer. */
static __attribute__((noinline)) const char *classic_digit(unsigned family, unsigned token) {
    if (family < 2u) {
        char s[9] = "s2_0.png";
        s[1] = (char)('2' + family);
        s[3] = (char)('0' + token);
        return aos_pfx(s);
    }
    char s[16];
    char *q = s;
    const char *pre = "b_ok_";
    while (*pre) *q++ = *pre++;
    if (token == 10u) { *q++ = 'p'; *q++ = 'c'; *q++ = 't'; }
    else *q++ = (char)('0' + token);
    *q++ = '.'; *q++ = 'p'; *q++ = 'n'; *q++ = 'g'; *q = '\0';
    return aos_pfx(s);
}
static const char PATH_TCS_ON[]      = "tcs_on.png";
static const char PATH_TCS_OFF[]     = "tcs_off.png";
static const char PATH_TT_TURN_L[]   = "tt_turn_l.png";
static const char PATH_TT_TURN_R[]   = "tt_turn_r.png";
static const char PATH_TT_CRUISE[]   = "tt_cruise.png";
static const char PATH_TT_CHARGE[]   = "tt_charge.png";
static const char PATH_TT_CHG_ERR[]  = "tt_chg_err.png";
static const char PATH_TT_ABS_ERR[]  = "tt_abs_err.png";
static const char PATH_TT_ECU_ERR[]  = "tt_ecu_err.png";
static const char PATH_TT_OTA[]      = "tt_ota.png";

/* AsukaUI lives in MiscRtBlock (g_ui -> g_misc_p->ui). */
static uint8_t g_ui_built;

/* Hardware & Power State */
static int8_t g_hw_disp_on = -1, g_hw_pwm_pct = -1;
static uint8_t g_was_powered, ride_intro_done, start_after_intro, boot_foreground, g_was_proj, g_rtp_running;
static uint32_t g_proj_enter_ms = 0;
static uint32_t g_last_recover_ms = 0;

/* OTA, Boot Password & Off-Charging Screen-Off State */
static uint32_t g_ota_last_val = 0;
static uint32_t g_ota_err_t0 = 0;
static uint8_t g_ota_visible, g_pwd_visible, g_offchg_active, g_chg_need_hud;
static int8_t g_last_power_mode;
#include "charge_sleep.h"

/* Motion / Easing / Animation State */
#include "home_rate.h"
#include "ride.h"
static void accept_home_rate(int parked, uint32_t word) {
    uint32_t ts=N3_NAVI_FRAME_TS_MS;
    if(!rate_pair(word,ts,parked))return;
    int ring=(word>>16)==0x5233u;
    unsigned fps=(word>>8)&255u;
    if(ring){ ring_rate=fps; ring_credit=0; }
    else { wallpaper_limit=fps; home_rate=fps; }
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
static uint8_t g_boot_active, shift_hold, g_tt_slot_cnt, g_toast_active, wake_refresh, allow_local_pwm, ready_blocked;
static int16_t g_disp_spd_x16 = -1, g_drawn_spd = -1, g_last_gear_code = -999, g_last_tcs = -99;
static int16_t g_tt_rail_y = -32, g_tt_rail_w, g_tt_tl_opa, g_tt_tr_opa, g_tt_tl_x = 500, g_tt_tr_x = 500;
static int16_t g_glow_l_cur, g_glow_r_cur, g_glow_l_src, g_glow_r_src, g_toast_last_y = -34;
static uint32_t g_gear_anim_ms, shift_started;
static uint32_t g_last_ind_mask = 0xFFFFFFFFu;
static uint8_t g_tt_slot_kind[4], g_tt_slot_opa[4];
static uint32_t g_radar_phase = 0;
static uint32_t g_toast_start_ms = 0;

/* ---------- Integer Easing & Color Helpers ---------- */
static __attribute__((noinline)) int ease_out_cubic(int t256) {
    if (t256 <= 0) return 0;
    if (t256 >= 256) return 256;
    int inv = 256 - t256;
    int inv3 = (inv * inv * inv) >> 16;
    return 256 - inv3;
}

static __attribute__((noinline)) int ease_out_back(int t256) {
    if (t256 <= 0) return 0;
    if (t256 >= 256) return 256;
    int inv = t256 - 256;
    int inv2 = (inv * inv) >> 8;
    int inv3 = (inv2 * inv) >> 8;
    int res = 256 + ((602 * inv3) >> 8) + ((346 * inv2) >> 8);
    if (res > 282) res = 282;
    return res;
}

static __attribute__((noinline)) uint32_t ha_lerp_rgb_q10(uint32_t c0, uint32_t c1, int32_t p_q10);
static inline uint32_t lerp_rgb(uint32_t c0, uint32_t c1, int t256) {
    return ha_lerp_rgb_q10(c0, c1, (int32_t)t256 << 2);
}

static __attribute__((noinline)) uint32_t wave_smooth_255(uint32_t phase256) {
    uint32_t p = phase256 & 255u;
    uint32_t x = (p < 128u) ? (p * 2u) : ((255u - p) * 2u);
    return (x * x * (765u - 2u * x)) / (255u * 255u * 3u);
}

/* ---------- Minimal LVGL Helpers ---------- */
/* Count successful, parent-owned LVGL creations without inventing byte
 * costs or intercepting recursive teardown inside the stock library. */
static unsigned am_widgets[3];
static lv_obj_t *am_widget(lv_obj_t *o,unsigned kind){
    if(o)am_widgets[kind]++;
    return o;
}
static void clear_interactive_flags(lv_obj_t *obj) {
    n3_lv_object *o = (n3_lv_object *)obj;
    o->flags &= ~(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
}

static __attribute__((noinline)) void set_radius(lv_obj_t *obj, uint32_t r) {
    lv_obj_set_local_style_prop(obj, AOS_STYLE_RADIUS, r, LV_PART_MAIN);
    lv_obj_set_local_style_prop(obj, AOS_STYLE_CLIP_CORNER, r ? 1u : 0u, LV_PART_MAIN);
}

static __attribute__((noinline)) void place(lv_obj_t *obj, int32_t x, int32_t y) {
    if (!obj) return;

    n3_lv_set_pos(obj, x, y);
}

static __attribute__((noinline)) void init_obj(lv_obj_t *o) {
    clear_interactive_flags(o);
    lv_obj_set_local_style_prop(o, LV_STYLE_ALIGN, 0u, LV_PART_MAIN);
    n3_lv_set_pad_all(o, 0);
}

static __attribute__((noinline)) lv_obj_t *make_box(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h,
                          uint32_t bg, uint8_t bg_opa, uint32_t radius,
                          int32_t bw, uint32_t bc, uint8_t b_opa) {
    if (!parent) return NULL;
    lv_obj_t *o = am_widget(lv_obj_create(parent),0);
    if (!o) return NULL;
    init_obj(o);
    set_radius(o, radius);
    n3_lv_set_bg_color(o, bg, bg_opa);
    n3_lv_set_border(o, bw, bc, b_opa);
    n3_lv_set_size(o, w, h);
    place(o, x, y);
    return o;
}

static __attribute__((noinline)) lv_obj_t *make_img(lv_obj_t *parent, int32_t x, int32_t y, const void *src) {
    if (!parent) return NULL;
    lv_obj_t *im = am_widget(lv_image_create(parent),1);
    if (!im) return NULL;
    init_obj(im);
    n3_lv_set_bg_color(im, 0x000000u, 0u);
    n3_lv_set_border(im, 0, 0x000000u, 0u);
    if (src) lv_image_set_src(im, src);
    place(im, x, y);
    return im;
}

static __attribute__((noinline)) void hide_obj(lv_obj_t *o) { place(o, 500, 0); }
static __attribute__((noinline)) void clear_img(lv_obj_t *o) { lv_image_set_src(o, NULL); place(o, 500, 0); }
static __attribute__((noinline)) lv_obj_t *mk_img_h(lv_obj_t *p) { return make_img(p, 500, 0, NULL); }
static __attribute__((noinline)) lv_obj_t *mk_b(lv_obj_t *p, int x, int y, int w, int h, uint32_t bg, uint8_t opa, uint32_t r) {
    return make_box(p, x, y, w, h, bg, opa, r, 0, 0u, 0u);
}
static __attribute__((noinline)) lv_obj_t *mk_img0(lv_obj_t *p, int x, int y, const void *src) {
    lv_obj_t *im = make_img(p, x, y, src);
    if (im) aos_thunk_img_opa(im, 0u);
    return im;
}
#define place(o, x, y) (__builtin_constant_p(x) && (x) == 500 ? hide_obj(o) : place((o), (x), (y)))
#define make_box(p, x, y, w, h, bg, opa, r, bw, bc, bo) \
    (__builtin_constant_p(bw) && (bw) == 0 && __builtin_constant_p(bc) && (bc) == 0 && __builtin_constant_p(bo) && (bo) == 0 ? \
     mk_b((p), (x), (y), (w), (h), (bg), (opa), (r)) : make_box((p), (x), (y), (w), (h), (bg), (opa), (r), (bw), (bc), (bo)))
#define make_img(p, x, y, src) \
    (__builtin_constant_p(x) && (x) == 500 && __builtin_constant_p(src) && (const void *)(src) == NULL ? \
     mk_img_h(p) : make_img((p), (x), (y), (src)))

/* 1945 lv_display_create: 0x401b4b78..94 sets the 20 ms refresh timer.
 * lv_timer_ready schedules dispatch in the normal GUI loop. Never call flush
 * recursively or write to the DE registers while stock owns the buffers. */
static __attribute__((noinline)) void set_refresh_period(uint32_t period_ms, int ready_now) {
    uintptr_t d=*(volatile uint32_t *)0x404a6d9cu;
    if((d&3u) || d<0x40300000u || d>0x4065fc00u) return;
    uintptr_t t=*(volatile uint32_t *)(d+0x2f8u);
    if((t&3u) || t<0x40300000u || t>0x4065ffe0u) return;
    volatile uint32_t *timer=(volatile uint32_t *)t;
    uint32_t p = timer[0];
    if(timer[2]==0x401b3ed0u && timer[3]==d && (p==20u || p==16u || p==24u)) {
        if(p != period_ms) timer[0] = period_ms;
        if(ready_now) ((void (*)(uintptr_t))0x401cb92cu)(t);
    }
}
static void request_refresh(void) { set_refresh_period(16u, 1); }

static lv_obj_t *badge_img;
static int16_t badge_id=-1, badge_x, badge_y;
static __attribute__((noinline)) void show_badge(int id,int x,int y) {
    if (!badge_img) return;
    if(id!=badge_id){
        char p[12] = "v39_0.png";
        if(id>=0 && id<=7) p[4]=(char)('0'+id);
        const char *src=id<0?NULL:aos_pfx(id==16?"v39_22.png":id==15?"v39_19.png":p);
        const void *old=lv_image_get_src(badge_img);
        if(old) lv_image_cache_drop(old);
        lv_image_set_src(badge_img,src);
        if(id>=6) aos_thunk_img_opa(badge_img, 255u);
        badge_id=id;
        badge_x=-1;
    }
    if(id<0) {x=500;y=0;}
    if(x!=badge_x || y!=badge_y){ place(badge_img,x,y);badge_x=x;badge_y=y; }
}
#define V59_CP_ONLY 1
#define ASUKA_GE2D_STAGE3_COMPILE_ENABLE 1
static int asuka_cache_reclaim_cma(uint32_t need_contig, uint32_t q[4]);
#define ASUKA_CMA_RECLAIM_FN asuka_cache_reclaim_cma
#include "ge2d_accel.h"
#include "v141_fence.h"
#include "de_dual_layer.h"
#include "lv_vsync.h"
#include "display_handoff.h"
#include "mem_budget.h"
#include "page_sched.h"
#include "home_perf_roi.h"
#include "boot_idle_audit.h"
#include "poll_policy.h"
#define MR_GOV 1
static int mr_adaptive(void);
static int mr_trim_due(int busy);
static void mr_trim_done(void);
#pragma clang attribute push (__attribute__((noinline)), apply_to=function)
#include "cma_cache_gov.h"
#pragma clang attribute pop
#include "ge2d_selftest.h"
#include "gear_fx.h"

static void __attribute__((noinline)) asuka_fx_stop(void) {
    shift_hold=0;
}
#include "fps_governor.h"
#include "v140_media.h"
static uint8_t intro_visible;
static unsigned theme_rate(unsigned src) {
    unsigned limit=wallpaper_limit && wallpaper_limit<src ? wallpaper_limit : src;
    return fps_gov_effective(limit,0);
}
#include "router.h"
#include "decoder_pool.h"
#define V66_THEME_GE 1
#include "ve_surface.h"
static int asuka_home_ge_prepare_wallpaper(lv_obj_t *bg_img, const char *path);
static void asuka_home_ge_release_obj(lv_obj_t *bg_img);
#include "motion_clock.h"
static MotionClock ui_clock;
#include "theme_engine.h"
static void theme_net_before_swap(void);
#include "slot_snapshot.h"
#include "home_ge_stats.h"
#define FX94 1
static uint8_t critical_hot;
static unsigned fx_err,fx_skip;
#include "theme_net.h"
static int g_custom_theme_rendering = 0;
static uint8_t g_theme_anim_live = 0u;

static __attribute__((used, noinline)) uint32_t asuka_os3_pp_snap_navi(void) {
    return asuka_de_pp_snapshot((uint32_t)(uintptr_t)N3_NAVI_FRAME_BUF, 480u, 272u);
}

static __attribute__((used, noinline)) int asuka_os3_de_present_navi(uint32_t snapshot) {
    return asuka_de_vi_present_rgb565(snapshot,480u,272u,1);
}

/* ---------- String Formatters (No sprintf/libc) ---------- */
static __attribute__((noinline)) char *put_uint(char *p, unsigned v) {
    char tmp[10];
    int n = 0;
    do { tmp[n++] = (char)('0' + (v % 10u)); v /= 10u; } while (v && n < 10);
    while (n > 0) *p++ = tmp[--n];
    return p;
}

static __attribute__((noinline)) char *put_str(char *p, const char *s) {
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

static void sample_budget(void){
    uint32_t a[4],b[4];
    if(pp_info(1,a) && pp_info(0,b)){
        mem_budget_sample(&g_mem_budget,a[2],a[3],b[2],b[3],g_ge2d.stage2.quarantined_count,0);
        if(g_de_dual.pp_ready)mem_budget_on_recover(&g_mem_budget,N3_RT_TICK_MS,
            pp_fb_idle ? MEM_TIER_1CMA_FB_IDLE : (g_de_dual.pp_mode>=2 ? MEM_TIER_2CMA_PINGPONG:MEM_TIER_1CMA_SINGLE));
    }
}
static uint32_t seen_ts, arrival;
static uint8_t has_frame;
static __attribute__((noinline)) int read_carwithin_state(int *proj_live_out) {
    int32_t nav = n3_get_exchanged_data(N3_PROP_BT_NAVI_STATUS);
    int32_t rdy = n3_get_exchanged_data(N3_PROP_NAVI_FRAME_RDY);
    int dirty = (N3_NAVI_FRAME_DIRTY != 0u) ? 1 : 0;

    uint32_t ts = N3_NAVI_FRAME_TS_MS, now = N3_RT_TICK_MS;
    if (nav <= 0 && rdy <= 0) {
        has_frame = 0;
        /* Keep a brief frame-before-status window, never revive an old mailbox. */
        if (!dirty || (int32_t)(now-ts)>120) seen_ts=ts;
    } else if (dirty && ts != seen_ts && (has_frame || (int32_t)(now-ts)<=120 || g_was_proj)) {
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

static uint8_t cover_ring;
#include "trip_stats.h"
static void os39_meta_detach_cover(void);
#define OS39_META_HAS_DETACH_HOOK 1
#include "os39_meta.h"
#include "home_anim.h"
#include "fx.h"
static uint8_t g_key_this_tick;
#include "amm/core.h"
#include "amm/presenter.h"
#include "hud.h"
#include "home_ge_comp.h"
static void asuka_home_ge_release_cb(void) { fx_release(); ring_cache_reset();eq_frame_cur=99; asuka_home_ge_release_obj(g_ui.bg_img); asuka_home_ge_release_obj(g_te.bg_base); }
static int read_range_km(void) {
    int32_t rem01 = n3_get_exchanged_data(N3_PROP_REMAIN_MILEAGE);
    if (rem01 < 0 || rem01 == 0xFFFF) return -1;
    if (rem01 > 9998) return 999;
    return (int)((rem01 + 5) / 10);
}

/* ---------- Dual-Protocol 24GHz Radar UART Parser (HLK-LD2451 + N3-RADAR) ---------- */
static uint8_t g_radar_ever_linked;
#ifdef ASUKA_QEMU
static uint8_t g_rx_state = 0;
static uint8_t g_rx_buf[64];
static uint16_t g_rx_len = 0;
static uint16_t g_rx_pos = 0;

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
#endif

static __attribute__((noinline)) int uart_radar_poll(uint32_t now_ms) {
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

static __attribute__((noinline)) void compute_radar_snapshot(uint32_t now_ms, int *l_lvl, int *r_lvl, int *l_m, int *r_m) {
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

static int8_t g_ota_trial_boot = -1;   /* -1=unchecked, 0=normal, 1=trial boot (upgrade_available=="1") */

/* ---------- P0-B Restored Stock Backend Non-UI Side Effects ---------- */
static uint32_t last_vcu_poll_ms;
static __attribute__((noinline)) void pump_stock_backend_side_effects(uint32_t now_ms, int powered, int flipped) {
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
    /* Only coalesce the periodic read during steady direct scanout.
       Keep a 301 ms deadline, bounded to one frame of slack. The UART
       pump, heartbeat and all other callbacks still run on every pass. */
    unsigned elapsed=now_ms-last_vcu_poll_ms;
    int pace=powered && g_de_dual.direct_hooked && !critical_hot && now_ms-cp_last_commit<20u;
    if ((powered && elapsed>300u && (!pace || flipped || elapsed>=317u)) ||
        (g_ota_trial_boot == 1 && !powered && now_ms < 8000u && (now_ms - last_vcu_poll_ms) > 500u)) {
        last_vcu_poll_ms = pace && elapsed<=317u ? last_vcu_poll_ms+301u : now_ms;
        n3_vcu_poll_31260();
    }

    /* 4. Stock Wi-Fi connect status sync (0x4004888E -> 0x4002745E) */
    static int8_t last_wifi = -1;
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

static uint8_t g_bg_live;
static unsigned pp_home_check,pp_home_next;
static int pp_home_can_decode(unsigned now){
    if(!pp_home_check) return 1;
    if(pp_home_check==2 && (int32_t)(now-pp_home_next)<0) return 0;
    unsigned q[4]={0};
    if(pp_info(1,q) && (q[2]<500u*1024u || q[3]<261120u)){
        pp_home_check=2; pp_home_next=now+40u;
        return 0;
    }
    pp_home_check=0;
    return 1;
}
static void release_bg_cache(void);
#include "custom_boot.h"

static int8_t g_asuka_romfs_state = 0; /* 0=unmounted, 1=mounted, -1=missing/recovery */

static int check_ota_trial_boot(void) {
    if (g_ota_trial_boot >= 0) return g_ota_trial_boot;
    g_ota_trial_boot = 0;
    if (n3_fw_env_open() == 0) {
        const char *ua = n3_fw_getenv("upgrade_available");
        if (ua != NULL && ua[0] == '1' && ua[1] == '\0') g_ota_trial_boot = 1;
        slot_sample(ua,n3_fw_getenv);
        n3_fw_env_close();
    }
    return g_ota_trial_boot;
}

static __attribute__((noinline)) void set_card_texts(lv_obj_t *ti, const char *t, uint32_t tc, lv_obj_t *si, const char *s, uint32_t sc) {
    argb_draw_text(&ota_title_fld, t, tc, 1);
    argb_draw_text(&ota_sub_fld, s, sc, 1);
    if (ti) { lv_image_set_src(ti, &ota_title_fld); lv_obj_invalidate(ti); }
    if (si) { lv_image_set_src(si, &ota_sub_fld); lv_obj_invalidate(si); }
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
        set_card_texts(NULL, "ASUKA ASSET MISSING", 0xFF7040u, NULL, "REFLASH VIA WIFI 16868", 0xF2F5FAu);
        (void)make_img(card, 88, 34, &ota_title_fld);
        (void)make_img(card, 88, 66, &ota_sub_fld);
    }
    return 0;
}

#define UI_O(f) ((uint8_t)(offsetof(AsukaUI, f) / sizeof(lv_obj_t *)))
#define UI_SCR  253u
#define UI_TOP  254u
#define UI_NONE 255u

static __attribute__((noinline)) int build_ui_once(void) {
    MISC_RT_CACHE();
    if (g_ui_built) return 1;
    lv_obj_t *scr = lv_display_get_screen_active(NULL);
    lv_obj_t *top = lv_display_get_layer_top(NULL);
    if (!scr || !top) return 0;
    if (!ensure_asuka_romfs_mounted(scr)) return 0;

    n3_lv_set_bg_color(scr, 0x000000u, 255u);
    n3_lv_set_pad_all(scr, 0);

    static const uint32_t pal[8] = {
        0x000000u, 0xFF3E2Cu, 0x1A0C10u, 0xFF5630u, 0x090E16u, 0x141F2Cu, 0x263240u, 0x57E6C1u
    };
    static const struct { uint8_t dst, par, col, opa, r, b_opa; int16_t x, y, w, h; } bx[] = {
        { UI_O(tt_rail),    UI_O(root),       0x00,   0,  0,   0,  240, -32,  40,  26 },
        { UI_O(glow_l),     UI_TOP,           0x01,   0,  0,   0,  -24,   0,  12, 272 },
        { UI_O(glow_r),     UI_TOP,           0x01,   0,  0,   0,  500,   0,  12, 272 },
        { UI_O(toast_box),  UI_TOP,           0x32, 222,  8, 215,  163, -34, 154,  22 },
        { UI_O(toast_bar),  UI_O(toast_box),  0x03, 255,  2,   0,    5,   4,   3,  12 },
        { UI_O(ota_box),    UI_TOP,           0x04, 255,  0,   0,  500,   0, 480, 272 },
        { UI_O(ota_card),   UI_O(ota_box),    0x35, 255, 14, 220,   70,  48, 340, 176 },
        { UI_O(ota_bar_bg), UI_O(ota_card),   0x06, 255,  7,   0,   40, 126, 260,  14 },
        { UI_O(ota_bar_fg), UI_O(ota_card),   0x07, 255,  7,   0,   40, 126,   0,  14 },
        { UI_O(pwd_box),    UI_TOP,           0x04, 255,  0,   0,  500,   0, 480, 272 },
        { UI_O(pwd_card),   UI_O(pwd_box),    0x35, 255, 14, 220,   40,  34, 400, 204 },
    };
    lv_obj_t **u = (lv_obj_t **)&g_ui;
    if (!g_ui.root) g_ui.root = mk_b(scr, 0, 0, 480, 272, 0u, 255u, 0);
    if (!g_ui.root) return 0;
    if (!g_ui.bg_img) g_ui.bg_img = mk_img0(g_ui.root, 500, 0, NULL);
    if (!g_ui.carwithin_img) g_ui.carwithin_img = mk_img0(g_ui.root, 500, 0, &g_carwithin_dsc);
    if (g_ui.bg_img) n3_lv_set_size(g_ui.bg_img, 192, 272);
    if (g_ui.carwithin_img) n3_lv_set_size(g_ui.carwithin_img, 480, 272);

    if (!hud && !(hud = mk_b(g_ui.root, 500, 0, 480, 272, 0u, 0u, 0))) return 0;
    theme_init(g_ui.root);
    if (!badge_img && !(badge_img = mk_img_h(g_ui.root))) return 0;
    if (!g_te.root) return 0;

    for (unsigned i = 0u; i < sizeof(bx) / sizeof(bx[0]); i++) {
        lv_obj_t *par = (bx[i].par == UI_TOP) ? top : u[bx[i].par];
        lv_obj_t **slot = &u[bx[i].dst];
        if (!*slot) {
            uint8_t bc_i = bx[i].col >> 4;
            *slot = make_box(par, bx[i].x, bx[i].y, bx[i].w, bx[i].h,
                             pal[bx[i].col & 15u], bx[i].opa, bx[i].r, bc_i ? 1 : 0, pal[bc_i], bx[i].b_opa);
            if (!*slot) return 0;
        }
    }

    argb_draw_text(&toast_fld, "UNIT-02 ONLINE", 0xFFF4ECu, 1);
    static const char *const im_p[3] = { PATH_TT_TURN_L, PATH_TT_TURN_R, PATH_TT_OTA };
    static const struct { uint8_t dst, par, flags, s_idx; int16_t x, y; } im[] = {
        { UI_O(tt_turn_l),     UI_O(root),       3, 0, 500,   6 },
        { UI_O(tt_turn_r),     UI_O(root),       3, 1, 500,   6 },
        { UI_O(toast_img),     UI_O(toast_box),  0, 0,   6,   2 },
        { UI_O(ota_ico),       UI_O(ota_card),   2, 2, 153,  16 },
        { UI_O(ota_title_img), UI_O(ota_card),   0, 1,  58,  56 },
        { UI_O(ota_sub_img),   UI_O(ota_card),   0, 2,  58,  84 },
        { UI_O(pwd_title_img), UI_O(pwd_card),   0, 1,  88,  22 },
        { UI_O(pwd_sub_img),   UI_O(pwd_card),   0, 2,  88, 160 },
    };
    for (unsigned i = 0u; i < sizeof(im) / sizeof(im[0]); i++) {
        if (!u[im[i].dst]) {
            const void *src = (im[i].flags & 2u) ? (const void *)aos_pfx(im_p[im[i].s_idx]) : (const void *)&g_fld[im[i].s_idx];
            u[im[i].dst] = (im[i].flags & 1u) ? mk_img0(u[im[i].par], im[i].x, im[i].y, src)
                                              : make_img(u[im[i].par], im[i].x, im[i].y, src);
        }
    }
    for (int i = 0; i < 4; i++) {
        if (!g_ui.tt_slot[i]) { g_ui.tt_slot[i] = mk_img0(g_ui.tt_rail, 500, 0, NULL); g_tt_slot_src[i] = NULL; }
    }
    for (int i = 0; i < 6; i++) {
        if (!g_ui.pwd_slot[i]) g_ui.pwd_slot[i] = make_box(g_ui.pwd_card, 500, 68, 46, 60, 0x0C131Du, 255u, 10, 2, 0x334458u, 230u);
        if (g_ui.pwd_slot[i]) {
            if (!g_ui.pwd_dig[i]) g_ui.pwd_dig[i] = mk_img0(g_ui.pwd_slot[i], 500, 12, NULL);
            if (!g_ui.pwd_dot[i]) g_ui.pwd_dot[i] = mk_b(g_ui.pwd_slot[i], 15, 28, 16, 3, 0x6A7A90u, 220u, 2);
        }
    }
    for (unsigned i = 0u; i < sizeof(AsukaUI) / sizeof(lv_obj_t *); i++) if (!u[i]) return 0;

    theme_restore_on_boot();
    ha_reset();
    asuka_ge2d_sched_register_home_release(asuka_home_ge_release_cb);
    (void)asuka_cache_set_budget(ASUKA_CACHE_BUDGET_HOME, 1u);
    request_refresh();
    intro_init(g_ui.root);
    g_ui_built = 1;
    N3_CUSTOM_STATUS->overlay_ok = 1u;
    N3_CUSTOM_STATUS->badge_ptr = (uint32_t)(uintptr_t)g_ui.root;
    N3_CUSTOM_STATUS->label_ptr = (uint32_t)(uintptr_t)top;
    return 1;
}

/* ---------- Hardware Backlight & Display Power Control ---------- */
static __attribute__((noinline)) void update_hardware_display(int powered, uint32_t now_ms) {
    if (!powered) {
        /* Match stock 0x40048A72: force PWM backlight duty to 0% BEFORE disabling
         * aicfb so approach/standby wake never leaves the LCD backlight glowing.
         * Defer AICFB_POWEROFF during the first 2.5s of boot (matching stock 1945
         * power-off debounce) so hot OTA reboots never glitch the LCD panel. */
        if (g_hw_pwm_pct != 0) {
            n3_pwm_backlight_set(0);
            g_hw_pwm_pct = 0;
        }
        if (g_hw_disp_on != 0 && !de_retiring && !g_de_dual.vi_active && (g_hw_disp_on == 1 || now_ms >= 2500u)) {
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

static int ring_layout;

static __attribute__((noinline)) void update_toast_anim(uint32_t now_ms, int force) {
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

/* Edge radar glows (HUD / Radar pages ONLY — strictly suppressed during CarPlay or when Radar UI hidden!) */
static __attribute__((noinline)) void step_edge_glow(lv_obj_t *obj, int x_on, int x_off, int active, int lvl, uint32_t w_in, int force,
                                                     int16_t *cur, int16_t *src, int16_t *shown, uint32_t *lcol) {
    int tgt = 0;
    if (active) tgt = (lvl >= 2) ? (int)(165u + ((w_in * 90u) >> 8)) : ((lvl == 1) ? (int)(92u + ((w_in * 80u) >> 8)) : 0);
    if (!active && force) *cur = 0;
    else {
        int d = tgt - *cur;
        if (d != 0) *cur += (d > 0) ? ((d + 1) >> 1) : ((d - 2) / 3);
        if (tgt == 0 && *cur < 8) *cur = 0;
    }
    if (*cur > 0) {
        if (lvl > 0) *src = (int16_t)lvl;
        uint32_t col = (*src >= 2) ? 0xFF3E2Cu : 0xFFA82Au;
        int opa = (((int)*cur * 180) >> 8) & ~3;
        if (*shown <= 0) place(obj, x_on, 0);
        if (opa != *shown || col != *lcol) {
            n3_lv_set_bg_color(obj, col, (uint8_t)opa);
            *shown = (int16_t)opa; *lcol = col;
        }
    } else if (force || *src != 0 || *shown != 0) {
        place(obj, x_off, 0);
        n3_lv_set_bg_color(obj, 0xFF3E2Cu, 0u);
        *src = 0; *shown = 0;
    }
}

static __attribute__((noinline)) void update_edge_radar_glows(int active, int l_lvl, int r_lvl, uint32_t w_in, int force) {
    static int16_t g_glow_l_shown = -1, g_glow_r_shown = -1;
    static uint32_t g_glow_l_col = 0u, g_glow_r_col = 0u;
    if (!radar_ui_enabled()) active = 0;
    step_edge_glow(g_ui.glow_l, 0, -24, active, l_lvl, w_in, force, &g_glow_l_cur, &g_glow_l_src, &g_glow_l_shown, &g_glow_l_col);
    step_edge_glow(g_ui.glow_r, 468, 500, active, r_lvl, w_in, force, &g_glow_r_cur, &g_glow_r_src, &g_glow_r_shown, &g_glow_r_col);
}

/* P1 CMA Fix: Release Home full-screen wallpaper from LVGL CMA cache when off Home */

static int16_t bg_last_dx = 999, bg_last_dy = 999, bg_last_opa = -1;
static void set_bg_opa(uint8_t opa) {
    if (!g_ui.bg_img || bg_last_opa == (int)opa) return;
    aos_thunk_img_opa(g_ui.bg_img, (uint32_t)opa);
    bg_last_opa = (int16_t)opa;
}

static __attribute__((noinline)) void release_bg_cache(void) {
    MISC_RT_CACHE();
    asuka_home_ge_release_obj(g_ui.bg_img);
    hide_hud();
    theme_hide();
    bg_last_dx = 999; bg_last_dy = 999; bg_last_opa = 0;
    if (g_ui.bg_img) {
        const void *old = lv_image_get_src(g_ui.bg_img);
        hide_obj(g_ui.bg_img);
        aos_thunk_img_opa(g_ui.bg_img, 0u);
        /* LVGL owns file source strings only until set_src replaces them. */
        if (old) lv_image_cache_drop(old);
        lv_image_set_src(g_ui.bg_img, NULL);
    }
    g_bg_live = 0;
}

static __attribute__((noinline)) int any_ecu_err_flag(void);
static __attribute__((noinline)) void stop_rtp_if_running(void);
static __attribute__((noinline)) void hide_carwithin_img(void);

/* ---------- P0-A Full OTA Upgrade Lifecycle Overlay & 5-Second Failure Cleanup ---------- */
static __attribute__((noinline)) void ota_clear(void) {
    if (g_ota_visible) g_ota_need_hud_redraw = 1;
    g_ota_visible = 0; g_ota_last_val = 0u; g_ota_err_t0 = 0u;
    N3_OTA_VIEW_CACHE = 0u; N3_OTA_VIEW_T0 = 0u;
    if (g_ui_built) hide_obj(g_ui.ota_box);
}
static __attribute__((noinline)) int update_ota_lifecycle(uint32_t now_ms) {
    MISC_RT_CACHE();
    int32_t raw_s = n3_get_exchanged_data(N3_PROP_TFT_UPG_STATUS);
    uint32_t raw = (raw_s > 0) ? (uint32_t)raw_s : 0u;
    /* Pause before OTA teardown, even when cockpit processing returns early. */
    g_ge2d.ota_paused = (raw != 0u || g_offchg_active);
    if (raw == 0u) {
        if (g_ota_visible || g_ota_last_val != 0u || g_ota_err_t0 != 0u) ota_clear();
        return 0;
    }

    uint32_t pct  = raw & 0x7Fu;
    if (pct > 100u) pct = 100u;
    uint32_t step = (raw >> 7) & 0x1Fu;
    uint32_t err  = (raw >> 12) & 0x0Fu;

    /* Force stop CarPlay RTP cleanly if an OTA upgrade starts */
    if (g_ui_built && g_rtp_running) {
        stop_rtp_if_running();
        g_was_proj = 0;
        hide_carwithin_img();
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
            if (g_ota_err_t0 == 0u) { g_ota_err_t0 = now_ms ? now_ms : 1u; N3_OTA_VIEW_T0 = g_ota_err_t0; }
        } else {
            g_ota_err_t0 = 0u; N3_OTA_VIEW_T0 = 0u;
        }
        if (g_ui_built) {
            uint32_t col = err ? 0xFF3E2Cu : 0x57E6C1u;
            n3_lv_set_border(g_ui.ota_card, 1, col, err ? 240u : 225u);
            n3_lv_set_bg_color(g_ui.ota_bar_fg, col, 255u);
            n3_lv_set_size(g_ui.ota_bar_fg, err ? 260 : (int32_t)((pct * 260u) / 100u), 14);
            char buf[32];
            const char *tit = err ? "OTA UPGRADE FAILED" : (step >= 6u ? "OTA FINALIZING" : buf);
            if (!err && step < 6u) {
                char *p = put_uint(put_str(buf, "UPGRADING "), pct);
                *p++ = '%'; *p = '\0';
            }
            set_card_texts(g_ui.ota_title_img, tit, err ? 0xFF5630u : 0x57E6C1u,
                           g_ui.ota_sub_img, err ? "CHECK DEVICE STATUS" : "KEEP POWER STABLE", 0xE8EEF6u);
        }
    }

    /* Exact stock 0x4003B3D8..0x4003B3F0 timeout: > 5000 ms (0x1388) clears tft_upgrade_status = 0 */
    if (err != 0u && g_ota_err_t0 != 0u && (int32_t)(now_ms - g_ota_err_t0) > 5000) {
        n3_set_exchanged_data(N3_PROP_TFT_UPG_STATUS, 0);
        ota_clear();
        if (N3_TFT_UPG_TIMER_PTR == NULL) n3_tft_upgrade_setup();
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

static __attribute__((noinline)) void update_password_overlay(int32_t power_mode, int active) {
    MISC_RT_CACHE();
    static int32_t s_last_mode = -1;
    static uint32_t s_last_raw = 0xFFFFFFFFu;
    static uint32_t s_last_fb = 0xFFFFFFFFu;
    static int32_t s_last_cd = -1;

    if (!active || g_ota_visible) {
        if (g_pwd_visible) {
            g_pwd_visible = 0;
            if (g_ui_built) hide_obj(g_ui.pwd_box);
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

        char sbuf[28];
        const char *sub_txt = sbuf;
        uint32_t sub_col = 0xFFA424u;
        if (cd > 0) {
            char *p = put_uint(put_str(sbuf, "LOCKED "), (unsigned)((cd > 59) ? (cd / 60) : cd));
            *p++ = (cd > 59) ? 'M' : 'S'; *p = '\0';
        } else if (is_locked_mode) {
            sub_txt = "PASSWORD DISABLED";
        } else if (wrong_pwd) {
            sub_txt = "WRONG PASSWORD"; sub_col = 0xFF5630u;
        } else {
            sub_txt = "ROLL WHEEL  PRESS OK"; sub_col = 0xDCE6F2u;
        }
        set_card_texts(g_ui_built ? g_ui.pwd_title_img : NULL,
                       is_six ? "BOOT PASSWORD (6)" : "BOOT PASSWORD", 0xF8F6F5u,
                       g_ui_built ? g_ui.pwd_sub_img : NULL, sub_txt, sub_col);

        /* Layout 4 or 6 centered digit boxes inside 400px card */
        int slot_w = 46, gap = is_six ? 12 : 22;
        int x0 = (400 - (ndig * slot_w + (ndig - 1) * gap)) >> 1;
        for (int i = 0; i < 6; i++) {
            if (i >= ndig) { place(g_ui.pwd_slot[i], 500, 68); continue; }
            place(g_ui.pwd_slot[i], x0 + i * (slot_w + gap), 68);
            uint32_t nib = (is_locked_mode || cd > 0) ? 10u : ((raw >> (i * 4)) & 0xFu);
            int is_dig = (nib <= 9u), is_ok = (nib == 11u);
            n3_lv_set_border(g_ui.pwd_slot[i], 2, is_dig ? 0xFF7638u : (is_ok ? 0x46EE96u : (wrong_pwd ? 0xFF5630u : 0x334458u)),
                             is_dig ? 255u : (is_ok ? 235u : 230u));
            if (is_dig) lv_image_set_src(g_ui.pwd_dig[i], classic_digit(2u, nib));
            place(g_ui.pwd_dig[i], is_dig ? ((slot_w - (int)AOS_SOC_W[nib]) >> 1) : 500, is_dig ? 13 : 12);
            aos_thunk_img_opa(g_ui.pwd_dig[i], is_dig ? 255u : 0u);
            if (!is_dig) {
                n3_lv_set_size(g_ui.pwd_dot[i], is_ok ? 12 : 16, is_ok ? 12 : 3);
                set_radius(g_ui.pwd_dot[i], is_ok ? 6u : 2u);
                n3_lv_set_bg_color(g_ui.pwd_dot[i], is_ok ? 0x46EE96u : 0x6A7A90u, is_ok ? 255u : 220u);
            }
            place(g_ui.pwd_dot[i], is_dig ? 500 : (is_ok ? 17 : 15), is_ok ? 24 : 28);
        }
        if (g_ui_built) lv_obj_invalidate(g_ui.pwd_box);
    }
    AOS_IPC->motion_phase = 10u; /* Boot password UI active */
}

/* ---------- Home HUD Top-Sky Floating OEM Automotive Telltales & Animations ---------- */
/* Animation kinds: 0=steady crisp, 1=calm park breathe, 2=charge breathe, 3=fault attention pulse */
static __attribute__((noinline)) void step_turn_arrow(lv_obj_t *img, int on, int x_on, int opa_on, int16_t *x_cur, int16_t *opa_cur) {
    if (on) {
        if (x_on != *x_cur) { place(img, x_on, 6); *x_cur = x_on; }
        if (opa_on != *opa_cur) { aos_thunk_img_opa(img, (uint32_t)opa_on); *opa_cur = opa_on; }
    } else if (*opa_cur > 0) {
        *opa_cur = (*opa_cur > 48) ? (*opa_cur - 48) : 0;
        aos_thunk_img_opa(img, (uint32_t)*opa_cur);
        if (*opa_cur == 0) { place(img, 500, 6); *x_cur = 500; }
    }
}

static __attribute__((noinline)) void hide_turn_arrow(lv_obj_t *img, int16_t *x_cur, int16_t *opa_cur) {
    if (*x_cur != 500 || *opa_cur != 0) {
        place(img, 500, 6);
        aos_thunk_img_opa(img, 0u);
        *x_cur = 500; *opa_cur = 0;
    }
}

static __attribute__((noinline)) void update_vehicle_indicators(int show_on_home, uint32_t now_ms) {
    MISC_RT_CACHE();
    int turns_only = (show_on_home >= 2);
    if (!show_on_home || turns_only) {
        lamp_mask = -1;
        if (g_tt_rail_y != -32) { place(g_ui.tt_rail, 240, -32); g_tt_rail_y = -32; }
        g_last_ind_mask = 0xFFFFFFFFu;
        if (!show_on_home) {
            hide_turn_arrow(g_ui.tt_turn_l, &g_tt_tl_x, &g_tt_tl_opa);
            hide_turn_arrow(g_ui.tt_turn_r, &g_tt_tr_x, &g_tt_tr_opa);
            return;
        }
    }

    int tl  = asuka_is_turn_left_on();
    int tr  = asuka_is_turn_right_on();
    /* Ring owns its compact arrows. */
    if (show_on_home!=3 && ring_layout && !g_custom_theme_rendering) tl=tr=0;
    int hb  = asuka_is_lamp_high_beam_on();
    if (!turns_only) lamp_mask = (int)asuka_get_lamp_mask();
    int cr  = n3_get_exchanged_data(N3_PROP_CRUISE_ONOFF) > 0;
    int charge_state=n3_get_exchanged_data(N3_PROP_CHARGING_STATUS);
    int chg=charge_state>0;
    int ach = n3_get_exchanged_data(N3_PROP_ABNORMAL_CHARGER) > 0;
    int abs_f = n3_get_exchanged_data(N3_PROP_ABS_FAULT) > 0;
    int ecu_f = any_ecu_err_flag();

    static uint8_t prev_flt, prev_ach;
    int any_flt = abs_f || ecu_f;
    ready_blocked=any_flt || ach || charge_state!=0;
    if (any_flt && !prev_flt) trigger_toast("ECU/ABS FAULT", 0xFF3E2Cu, now_ms);
    else if (ach && !prev_ach) trigger_toast("CHARGER FAULT", 0xFF3E2Cu, now_ms);
    prev_flt = (uint8_t)(any_flt && !critical_hot);
    prev_ach = (uint8_t)(ach && !critical_hot);

    /* 1. Synchronized Automotive Turn Signal Chevrons (skip math when both off; quantize alpha to cut redraws) */
    int turn_opa = 0, turn_shift = 0;
    /* Shape the pulse at ~30 Hz. State edges and faults remain immediate. */
    static uint32_t last_pulse;
    static int8_t last_turns = -1;
    static uint8_t previous_alpha, previous_shift;
    int turns=tl | (tr<<1);
    if (turns && turns==last_turns && now_ms-last_pulse<32u) {
        turn_opa=previous_alpha;
        turn_shift=previous_shift;
    } else if (turns) {
        uint32_t turn_wave = wave_smooth_255(((now_ms % 720u) << 8) / 720u);
        turn_opa = (int)(48u + ((turn_wave * 207u) >> 8)) & ~7;
        if (turn_opa > 255) turn_opa = 255;
        turn_shift = (int)((turn_wave * 4u) >> 8);
        last_pulse=now_ms;
        previous_alpha=(uint8_t)turn_opa;
        previous_shift=(uint8_t)turn_shift;
    }
    last_turns=(int8_t)turns;

    step_turn_arrow(g_ui.tt_turn_l, tl, 151 - turn_shift, turn_opa, &g_tt_tl_x, &g_tt_tl_opa);
    step_turn_arrow(g_ui.tt_turn_r, tr, 301 + turn_shift, turn_opa, &g_tt_tr_x, &g_tt_tr_opa);

    if (turns_only) return;

    /* 2. Transparent rail for live OEM alerts only */
    uint32_t mask = (uint32_t)((hb << 1) | (cr << 2) | (chg << 3) | (ach << 4) | (abs_f << 5) | (ecu_f << 6));
    if (mask != g_last_ind_mask) {
        g_last_ind_mask = mask;
        static const char *const tt_p[5] = { PATH_TT_CHG_ERR, PATH_TT_ECU_ERR, PATH_TT_ABS_ERR, PATH_TT_CRUISE, PATH_TT_CHARGE };
        static const uint8_t tt_k[5] = { 3, 3, 3, 0, 2 };
        const char *srcs[4];
        uint8_t kinds[4];
        int cnt = 0, flg = (ach ? 1 : 0) | (ecu_f ? 2 : 0) | (abs_f ? 4 : 0) | (cr ? 8 : 0) | ((chg && !ach) ? 16 : 0);
        for (int i = 0; i < 5 && cnt < 4; i++) if (flg & (1 << i)) { srcs[cnt] = tt_p[i]; kinds[cnt++] = tt_k[i]; }

        g_tt_slot_cnt = cnt;
        if (cnt > 0) {
            int w = cnt * 28 + 12;
            n3_lv_set_size(g_ui.tt_rail, w, 26);
            g_tt_rail_w = w;
            for (int i = 0; i < 4; i++) {
                if (i < cnt) {
                    if (g_tt_slot_src[i] != srcs[i]) {
                        lv_image_set_src(g_ui.tt_slot[i], aos_pfx(srcs[i]));
                        g_tt_slot_src[i] = srcs[i];
                    }
                    g_tt_slot_kind[i] = kinds[i];
                    g_tt_slot_opa[i] = 255u;
                    place(g_ui.tt_slot[i], 6 + i * 28, 0);
                    aos_thunk_img_opa(g_ui.tt_slot[i], 255u);
                } else {
                    hide_obj(g_ui.tt_slot[i]);
                    aos_thunk_img_opa(g_ui.tt_slot[i], 0u);
                }
            }
        }
    }

    /* Hide icons during a toast */
    int want_rail = (g_tt_slot_cnt > 0 && !g_toast_active);
    int tgt_y = want_rail ? 6 : -32;
    static int16_t last_width;
    if(g_tt_rail_y!=tgt_y || last_width!=g_tt_rail_w) {
        last_width=(int16_t)g_tt_rail_w;
        g_tt_rail_y=tgt_y;
        place(g_ui.tt_rail,240-(g_tt_rail_w>>1),tgt_y);
    }

    /* Per-icon refined optical animations (charge pulse / fault alert) */
    if (want_rail && g_tt_rail_y > -20) {
        uint32_t w_chg   = wave_smooth_255(((now_ms % 1400u) << 8) / 1400u);
        uint32_t w_fault = wave_smooth_255(((now_ms % 640u)  << 8) / 640u);
        for (int i = 0; i < g_tt_slot_cnt; i++) {
            uint32_t opa = 255u;
            if (g_tt_slot_kind[i] == 2u) opa = 155u + ((w_chg * 100u) >> 8);
            else if (g_tt_slot_kind[i] == 3u) opa = 120u + ((w_fault * 135u) >> 8);
            /* Retain full brightness and original pulse period; coalesce
               tiny alpha steps without delaying safety state changes. */
            opa |= 7u;
            if (opa != g_tt_slot_opa[i]) {
                g_tt_slot_opa[i]=(uint8_t)opa;
                aos_thunk_img_opa(g_ui.tt_slot[i], opa);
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
            hide_obj(panel);
        }
        oldpage = 0;
        panel_anim_live = 0;
    }
    if (g_bg_live || hud_live) release_bg_cache();
    fx_release();
}
#include "voltage.h"
#include "prefs_store.h"
#include "charge_view.h"
#include "radar_policy.h"
#include "perf.h"
typedef struct {
    PxPool px;
    PerfWindow perf_win;
    uint32_t pp_trace_buf[6][8];
    ThemeStats v66_st;
    ThemeStats roi_st;
    AsukaHomeAnim ha;
    ThemeRfsState trfs;
    PrefsStoreState prefs;
    ChargeViewState chg_view;
    ThemeNetState tnet;
    AsukaCacheGovState cgov;
    MemBudgetTracker mem_budget;
    CpLatencyStats cp_lat;
    RadarPolicyState radar_pol;
    VeSurface ve_surf[2];
    DisplayHandoffState handoff;
    HomePerfMeter home_perf;
    BootIdleAudit boot_audit;
    PageSchedState psched;
    FpsGovernorState fps_gov;
    MiosFxState mios_fx;
    MiosMotionState mios_mot;
    MiosDockState mios_dock;
    TripStatsState trip;
    RoiSlot roi_slots[ROI_MAX_SLOTS];
    ArgbField fld[8];
    MiscRtBlock misc;
    VeMetrics ve_metrics_blk;
    VeCmaStats ve_cma_blk;
    DiagHeapCounters dc_blk;
    MrBlock decoder_slots[MR_SLOTS];
    unsigned decoder_log[MR_COUNT];
} BootHeapBlock;
static __attribute__((noinline)) void px_pool_init(void) {
    if (g_px_pool) return;
    BootHeapBlock *b = (BootHeapBlock *)(uintptr_t)PP_MALLOC(sizeof(BootHeapBlock));
    if (!b) return;
    fx_zero(b, sizeof(BootHeapBlock));
    _Static_assert(sizeof(BootHeapBlock)<=65535,"runtime offset width");
#define OFFSET(n) __builtin_offsetof(BootHeapBlock,n),
    static const uint16_t poffs[]={AM_FIELDS(OFFSET)};
#undef OFFSET
    _Static_assert(sizeof poffs/sizeof *poffs==RT_COUNT,"runtime slots");
    for (int i=1;i<RT_COUNT;i++)g_rt[i]=(uint8_t*)b+poffs[i];
    md=b->decoder_log;
    mr_slots = b->decoder_slots;
    am_start((uintptr_t)b,sizeof(*b));
    if(amc)init_amm();
    g_misc_p = &b->misc;
    g_tnet_p = &b->tnet; g_mios_mot_p = &b->mios_mot;
    ve_metrics_p = &b->ve_metrics_blk; ve_cma_p = &b->ve_cma_blk; g_dc = &b->dc_blk;
    mios_mot_reset_caches();
    mios_mot_reset_signals();
    mios_mot_install_rx_hook();
    mios_dock_reset();
    g_mios_fx.wth.last_ico = -1;
    g_mios_fx.wth.last_temp = -127;
    g_mios_fx.wth.last_vis = -1;
    g_fps_gov.tier_idx = 4u;
    g_fps_gov.baseline_idx = 4u;
    for (int i = 0; i < 4; i++) {
        LvImgDsc *d = &b->misc.dsc[i];
        d->header0 = 0x00001219u;
        d->w = i ? 480u : (uint16_t)OS39_COVER_W;
        d->h = i ? 272u : (uint16_t)OS39_COVER_H;
        d->stride = (uint16_t)(d->w * 2u);
        d->data_size = i ? 261120u : (uint32_t)OS39_COVER_BYTES;
    }
    static const struct { uint8_t w, h; uint16_t off; } fspec[8] = {
        { 144, 13, __builtin_offsetof(PxPool, hud.toast) },
        { 224, 13, __builtin_offsetof(PxPool, ota.title) },
        { 224, 13, __builtin_offsetof(PxPool, ota.sub) },
        { 144, 24, __builtin_offsetof(PxPool, mark) },
        {  54, 13, __builtin_offsetof(PxPool, hud.crumb) },
        { 144, 13, __builtin_offsetof(PxPool, hud.chg.status) },
        {  64, 13, __builtin_offsetof(PxPool, hud.chg.eta) },
        {  56, 13, __builtin_offsetof(PxPool, hud.chg.volt) },
    };
    for (int i = 0; i < 8; i++) {
        ArgbField *f = &b->fld[i];
        f->format = 0x0919u;
        f->w = fspec[i].w; f->h = fspec[i].h;
        f->stride = (uint16_t)I4_STRIDE(fspec[i].w);
        f->size = I4_BYTES(fspec[i].w, fspec[i].h);
        f->data = (uint8_t *)b + fspec[i].off;
    }
    __asm__ volatile("" ::: "memory");
    g_rt[RT_px]=&b->px; /* publish readiness last */
}


#include "key_dedup.h"
#include "os31_priority.h"

/* Built-in modes retain legacy upload destination A. Never transfer
 * a partially received package across a slot change.
 * V112: WALLPAPER_MIOS mounts embedded skin/asuka_os/mios.rfs without touching user slots A/B/C. */
static uint8_t theme_loaded_mode; /* 0=uninit, 1=builtin MiOS, 2..4=user slot A..C */
static __attribute__((noinline)) int sync_theme_slot(void) {
    unsigned paper = profile.opt[OPT_WALLPAPER];
    uint8_t want = (paper == WALLPAPER_MIOS) ? 1u :
                   (paper >= WALLPAPER_CUSTOM ? (uint8_t)(2u + (paper - WALLPAPER_CUSTOM)) : 2u);
    if (want == theme_loaded_mode && (want != 1u || g_theme.is_builtin)) return 0;
    tnet_suspend();
    if (intro_visible) intro_stop();
    theme_hide();
    mios_fx_reset();
    mios_dock_hide();
    mios_dock_reset();
    ve_clear_backoff();
    if (want == 1u) {
        theme_slot = 0u;
        (void)theme_load_builtin_mios();
    } else {
        theme_slot = (unsigned)(want - 2u);
        theme_restore_on_boot();
    }
    theme_loaded_mode = want;
    (void)asuka_cache_set_budget(ASUKA_CACHE_BUDGET_HOME, 1u);
    return 1;
}
static inline int custom_theme_selected(void) {
    unsigned wp = profile.opt[OPT_WALLPAPER];
    return ((wp == WALLPAPER_MIOS) || (wp >= WALLPAPER_CUSTOM)) && theme_is_active();
}

static __attribute__((noinline)) int mios_update_weather(uint32_t now, int radar_busy) {
    if (!g_te.root || !g_mios_fx_p) return 0;
    int vis = g_theme.is_builtin && !radar_busy;
    if (vis) {
        if (!g_mios_fx.wth_ico) g_mios_fx.wth_ico = make_img(g_te.root, 500, 249, NULL);
        if (!g_mios_fx.wth_lbl) g_mios_fx.wth_lbl = make_cjk_lbl(g_te.root, 500, 249, 44, 16, 0xDCE6F4u, 1, &g_mios_fx.wth.font_ok);
    }
    return update_weather_slot(&g_mios_fx.wth, g_mios_fx.wth_ico, g_mios_fx.wth_lbl,
                               now, vis && !g_mios_fx.enter_active, 0, 375, 12, 392, 12);
}

static __attribute__((noinline)) void run_boot_choreo(uint32_t el) {
    int bg_opa = (el >= 384u) ? 255 : (16 + (int)((el * 160u) >> 8));
    if (bg_opa > 255) bg_opa = 255;
    set_bg_opa((uint8_t)bg_opa);
}


/* V78: Unified lifecycle & status helpers (eliminates asymmetric duplicated branches). */
static __attribute__((noinline)) int any_prop_gt0(const uint16_t *props, int n) {
    for (int i = 0; i < n; i++) if (aos_thunk_get_prop_c(props[i]) > 0) return 1;
    return 0;
}
static __attribute__((noinline)) int any_prop_nz(const uint16_t *props, int n) {
    for (int i = 0; i < n; i++) if (aos_thunk_get_prop_c(props[i]) != 0) return 1;
    return 0;
}
static __attribute__((noinline)) int any_ecu_err_flag(void) {
    static const uint16_t ep[5] = {
        AOS_PCODE(N3_PROP_ERR_FLAG1), AOS_PCODE(N3_PROP_ERR_FLAG2), AOS_PCODE(N3_PROP_ERR_FLAG3),
        AOS_PCODE(N3_PROP_ERR_FLAG4), AOS_PCODE(N3_PROP_ERR_FLAG5)
    };
    return any_prop_gt0(ep, 5);
}
static __attribute__((noinline)) void stop_rtp_if_running(void) {
    if (g_rtp_running) {
        void *ctx = N3_NAVI_VIDEO_CTX;
        if (ctx) (void)n3_navi_video_ctrl(ctx, 4);
        g_rtp_running = 0;
    }
}
static __attribute__((noinline)) void hide_carwithin_img(void) {
    hide_obj(g_ui.carwithin_img);
    aos_thunk_img_opa(g_ui.carwithin_img, 0u);
}
static __attribute__((noinline)) void show_carwithin_img(const void *data) {
    g_carwithin_dsc.data = data;
    place(g_ui.carwithin_img, 0, 0);
    aos_thunk_img_opa(g_ui.carwithin_img, 255u);
    lv_obj_invalidate(g_ui.carwithin_img);
}
static __attribute__((noinline)) void suspend_ring_urgent(void) {
    ring_bar_active = 0;
    mios_dock_active = 0u;
    mios_dock_hide();
    router_on_urgent();
    ring_anim_reset();
}
static __attribute__((noinline)) void silence_home_overlays(uint32_t now_ms, int clr_toast, int force_glow) {
    update_vehicle_indicators(0, now_ms);
    update_edge_radar_glows(0, 0, 0, 0, force_glow);
    if (clr_toast) g_toast_active = 0;
    update_toast_anim(now_ms, clr_toast);
}
static __attribute__((noinline)) int de_present_sync_slot(uint32_t snap, uint8_t cur_slot, int is_slot3, int skip_clean) {
    if (is_slot3) __atomic_store_n(&pp_pending_slot, cur_slot, __ATOMIC_RELEASE);
    int rc = skip_clean ? asuka_de_vi_present_rgb565_ex(snap, 480u, 272u, 1, 1)
                        : asuka_os3_de_present_navi(snap);
    if (rc != 0) return 0;
    if (is_slot3) de_set(DE_IDLE);
    int synced=asuka_de_sync();
#if V140_PACE
    media_complete(N3_RT_TICK_MS,__atomic_load_n(&cp_busy_n,__ATOMIC_RELAXED),synced);
#endif
    if (!synced) return is_slot3 ? -1 : 0;
    if (is_slot3) __atomic_store_n(&pp_disp_slot, cur_slot, __ATOMIC_RELEASE);
    return 1;
}
static __attribute__((noinline)) void check_tcs_toast(int tcs_state, uint32_t now_ms) {
    if (tcs_state >= 0 && g_last_tcs >= 0 && tcs_state != g_last_tcs)
        trigger_toast(tcs_state ? "TCS ENABLED" : "TCS OFF", tcs_state ? 0x46EE96u : 0xFFA424u, now_ms);
    g_last_tcs = tcs_state;
}
static __attribute__((noinline)) void cp_record_shown_frame(void) {
    cp_count(&cp_stats.shown); ++cp_shown_total; perf.video++;
    cp_lat_record_shown(&g_cp_lat, N3_RT_TICK_MS, cp_start_tick, cp_stats.copy_ms, cp_wake_max_ms, cp_sync_max_ms);
}
static __attribute__((noinline)) void proj_teardown_common(void) {
    g_was_proj = 0;
    hide_carwithin_img();
    stop_rtp_if_running();
    g_carwithin_dsc.data = (const void *)0x403270BCu;
    asuka_de_dual_teardown();
}
static __attribute__((noinline)) void hide_home_chrome(uint32_t now_ms, int drop_bg) {
    asuka_fx_stop();
    if (drop_bg && (g_bg_live || hud_live || g_te.live)) release_bg_cache();
    show_voltage(-1, 500, 0, now_ms);
    show_badge(-1, 0, 0);
}
static __attribute__((noinline)) void upd_max16(unsigned *dst, uint32_t v) {
    if (v > *dst) *dst = v > 65535u ? 65535u : v;
}
static __attribute__((noinline)) int calc_ring_bar_active(int layout_ok) {
    int wp = (profile.opt[OPT_WALLPAPER] == 2u || profile.opt[OPT_WALLPAPER] == 3u) || !theme_is_active();
    return g_os39_feat.new_ring_ui && wp && layout_ok && !g_ota_visible && !g_offchg_active;
}
static __attribute__((noinline)) void release_home_for_cma(int set_low) {
    asuka_home_ge_release_cb();
    if (set_low) (void)asuka_cache_set_budget(ASUKA_CACHE_BUDGET_LOW, 3u);
    theme_hide();
    if (g_bg_live) release_bg_cache();
    lv_image_cache_drop(NULL);
}
static __attribute__((noinline)) void apply_page_budget(uint32_t base, uint32_t mr_bonus, int is_proj, uint8_t scene) {
    uint32_t eff = is_proj ? 0u : v139_decor_effective_bonus(mr_bonus, V139_DECOR_BONUS_MODE);
    uint32_t bud = v139_decor_page_budget(base, mr_bonus, is_proj, V139_DECOR_BONUS_MODE, ASUKA_CACHE_BUDGET_LOW);
    v139_diag_record_budget(&g_cgov.v139, base, mr_bonus, eff, bud, V139_DECOR_BONUS_MODE);
    (void)asuka_cache_set_budget(bud, scene);
}
static void navi_recover(uint32_t now_ms) {
    void *ctx = N3_NAVI_VIDEO_CTX;
    if (ctx) (void)n3_navi_video_ctrl(ctx, 16);
    g_last_recover_ms = now_ms;
}

#include "page_slide.h"
static void update_cockpit(int powered, uint32_t now_ms, uint32_t dt_ms, int radar_just_linked) {
    am_sample();
    DIAG_DC_CACHE();
    MISC_RT_CACHE();
    static int8_t prior_page, resume_hud;
    tnet_init_once();

    /* P0-A Highest Priority: Handle active OTA overlay & 5s failure timeout EVEN during screen-off or CarPlay */
    if (g_ota_visible) {
        suspend_ring_urgent();
        rate_candidate=0;
        stop_settings();
        key_dedup_clear(&pending_cp_ctrl);
        intro_stop();
        charge_view_hide();
        theme_hide();
        if (g_bg_live) release_bg_cache();
        silence_home_overlays(now_ms, 1, 1);
        return;
    }

    /* Standby (power_on_mode == 0 or > 24, e.g. 0xFF): clean black low-power screen */
    if (!powered) {
        suspend_ring_urgent();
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
#ifdef ASUKA_QEMU
            resume_hud = (*(volatile uint8_t *)0x4067ffc7u == 1);
#endif
            if (panel) {
                release_panel_cache();
                hide_obj(panel);
            }
            oldpage = -1;
            was_live = 0;
            clear_phone_state();
            g_boot_active = 0;
            stop_rtp_if_running();
            g_was_proj = 0;
            set_bg_opa(0u);
            hide_carwithin_img();
            silence_home_overlays(now_ms, 1, 1);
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
        ring_bar_active = calc_ring_bar_active(ring_layout || prepare_hud());
        start_after_intro=(!resume_hud && !ride_intro_done && (effects>>5)!=2) ? profile.opt[OPT_START_PAGE] : 0;
        open_dest(resume_hud || start_after_intro ? 0 : profile.opt[OPT_START_PAGE]);
        manual_exit = resume_hud;
        auto_live = 0;
        lv_obj_invalidate(g_ui.root);
        g_boot_start_ms = now_ms;
        g_boot_active = g_last_power_mode==1 && !resume_hud && !(AOS_IPC->radar.flags & 8u);
        resume_hud = 0;
        set_bg_opa(g_boot_active ? 40u : 255u);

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

    /* Update Ring & MiOS Dock eligibility BEFORE reading keys so input uses true visible UI */
    ring_bar_active = calc_ring_bar_active(ring_layout);
    mios_dock_active = (uint8_t)(profile.opt[OPT_WALLPAPER] == WALLPAPER_MIOS &&
                                 g_theme.is_builtin && theme_is_active() &&
                                 !g_ota_visible && !g_offchg_active && !g_pwd_visible);
    if (!ring_bar_active && !mios_dock_active && ring_menu_open) router_on_urgent();

    int spd_valid = 0, soc_valid = 0;
    int speed01 = read_valid_speed01(&spd_valid);
    int soc = read_valid_soc(&soc_valid);
    int moving = (spd_valid && speed01 != 0);
    asuka_vehicle_state_poll(now_ms, spd_valid, moving);
    int32_t trip_raw_pwr = n3_get_exchanged_data(N3_PROP_POWER_WATTS);
    trip_tick(now_ms, powered, spd_valid, speed01, trip_raw_pwr != -1,
              (trip_raw_pwr == -1) ? 0 : (int32_t)(int16_t)(trip_raw_pwr & 0xFFFF), voltage_dv);

    if ((moving||!spd_valid) && page == 4 && depth) { depth = cursor = 0; }

    int intro_preparing=0;
    if ((g_last_power_mode==1 || g_last_power_mode==3) && !ride_intro_done && (!intro_started || intro_visible)) {
        int kc=asuka_get_key_code(), ks=asuka_get_key_status();
        int key_act=(kc>0 && kc<32) || (ks>0 && ks<16);
        int cancel=moving || page || proj_live || g_offchg_active || asuka_is_reverse_gear()==1 ||
            intro_key_unsafe(now_ms,g_power_on_ms,intro_visible,key_act);
        int turn=asuka_get_turn_signal_mask()!=0;
        static const uint16_t blk_p[5] = {
            AOS_PCODE(N3_PROP_HIGH_TEMP_WARN), AOS_PCODE(N3_PROP_LOW_TEMP_WARN), AOS_PCODE(N3_PROP_HIGH_BEAM),
            AOS_PCODE(N3_PROP_ABNORMAL_CHARGER), AOS_PCODE(N3_PROP_ABS_FAULT)
        };
        int blocked=g_toast_active || l_lvl || r_lvl || critical_hot ||
            any_prop_gt0(blk_p, 5) || any_ecu_err_flag();
        int was_visible=intro_visible;
        /* During the short welcome pulse, keep physical turn indicators live
         * without mounting the wallpaper. Never delay the vehicle event pump. */
        int grace=now_ms-g_power_on_ms<1200u;
        if(g_last_power_mode==1)
            intro_gate(now_ms,spd_valid && g_hw_disp_on==1 && g_hw_pwm_pct>0,
                       cancel || blocked || ((!grace || g_bg_live || g_te.live || hud_live) && !intro_visible), turn || key_act);
        intro_preparing=grace && !intro_started && !cancel && !blocked && !key_act &&
            spd_valid && (effects>>5)!=2 && !g_bg_live && !g_te.live;
        if(intro_visible && !was_visible){
            /* The intro owns the foreground. No wallpaper, test-speed sweep or
             * decoder-backed home surface should remain alive under it. */
            hide_home_chrome(now_ms, 0);
            g_boot_active=shift_hold=0;
            ring_anim_reset();
            boot_foreground=1;
        }
        if(intro_started && !intro_visible){
            ride_intro_done=1;
            if(start_after_intro && !page && !cancel && !blocked && !key_act && spd_valid)
                open_dest(start_after_intro);
            start_after_intro=0;
        }
    }
    static unsigned last_preview;
    static int8_t preview_cursor=-1;
    if(page==4 && depth==OPTION_PICKER && option_id==23){
        if(preview_cursor!=cursor){preview_cursor=cursor;last_preview=now_ms;}
        else if(now_ms-last_preview>=8000u)back();
    }else preview_cursor=-1;
    /* M1 Same-tick safety: route local keys using PREVIOUS visible frame BEFORE link_change */
    read_keys(moving||!spd_valid);
    if(sync_theme_slot()) force_hud=1;
    if(page || ring_menu_open || ring_sub || proj_live || g_ota_visible){
        if(intro_visible) intro_stop();
        intro_preparing=0;
        start_after_intro=0;
    }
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
        ve_clear_backoff();
        force_hud = 1;
        wake_refresh = 1;
    }
    int page_changed = (page != prior_page);
    {
        static uint8_t v138_prev_ui = 0xFFu;
        uint8_t cur_ui = (uint8_t)(page ? page : (8u + (unsigned)ring_sub));
        if (v138_prev_ui != 0xFFu && cur_ui != v138_prev_ui) {
            v138_menu_on_change(&g_cgov.menu, now_ms, v138_prev_ui, cur_ui,
                g_lv_vsync_flushes, md ? md[STOCK_FAIL] : 0u, g_lv_vsync_timeouts,
                g_lv_last_submit_id, g_lv_last_scanout_id);
        }
        v138_prev_ui = cur_ui;
    }
    prior_page = page;
    N3_CUSTOM_STATUS->last_speed01 = spd_valid ? speed01 : -1;
    N3_CUSTOM_STATUS->last_soc = soc_valid ? soc : -1;

    /* OS3.9.17 (v49) Per-Page CMA Mutual Exclusion: Release Home 480x272 JPEG + HUD on ALL non-home pages
     * (CarPlay, Radar, Info, AND Built-in Menu/Settings) so menu never alpha-blends ring.jpg & frees 261KB CMA */
    if(proj_live && page==1 && !g_was_proj && !de_retiring)
        pp_sample(1,now_ms,ve_owner!=0);
    /* Park only clean, invisible page work. Input, warning evaluation,
       backend, trip, radar and projection ownership continue every pass. */
    int parked=proj_live && page==1 && g_was_proj && !page_changed &&
        !de_retiring && !loss_pending && !g_bg_live && !hud_live && !g_te.live &&
        !g_chg_view.visible && oldpage<=0 && !panel_anim_live &&
        g_tnet.listen_fd<0 && g_tnet.client_fd<0 && g_tnet.stage_fd<0 && !g_tnet.pkt_buf;
    int was_parked = home_parked;
    home_parked=parked;
    uint16_t ui_mask=page_sched_eval(&g_psched, now_ms,
                          g_ota_visible || g_offchg_active || critical_hot,
                          parked, (page == 1 && !proj_live), (de_retiring || loss_pending));
    if (!wifi_seen || loss_pending || (ui_mask&SCHED_UI_META_CARD))
        os39_meta_tick(now_ms,wifi_seen && !loss_pending);
    if (was_parked && !parked) ring_credit = 0;
    /* One budget at both sites, so MiOS never oscillates between limits.
     * V139 P1: Route decorative page bonus through v139_decor_page_budget() (default mode 0 = V138). */
    unsigned mr_bonus = mr_cache_bonus();
    uint32_t home_base = (g_theme.is_builtin && ring_sub!=2 ? 672u*1024u : ASUKA_CACHE_BUDGET_HOME);
    if(parked)++home_park_loops;
    else if (page != 0) {
        if (g_chg_view.visible) { charge_view_hide(); g_chg_need_hud = 1; }
        hide_home_chrome(now_ms, 1);
        if (page_changed && proj_live && page == 1) lv_image_cache_drop(NULL);
        int is_proj = (proj_live && page == 1);
        apply_page_budget(is_proj ? ASUKA_CACHE_BUDGET_LOW : (page >= 4 ? ASUKA_CACHE_BUDGET_MENU : ASUKA_CACHE_BUDGET_HOME),
                          mr_bonus, is_proj, is_proj ? 3u : (page >= 4 ? 2u : 1u));
    } else { /* V90: restore the Home cache before the first redraw, even on projection teardown. */
        apply_page_budget(home_base, mr_bonus, 0, 1u);
        if (!g_was_proj && page_changed && !g_boot_active) ha_trigger_enter(now_ms, (uint8_t)profile.opt[OPT_ANIM_FAST]);
    }
    {
        unsigned cgov_flags =
            ((g_was_proj || (proj_live && page == 1) || g_de_dual.direct_hooked || g_de_dual.vi_active) ? CGOV_F_PROJ_DISP : 0u) |
            (de_retiring ? CGOV_F_DE_RETIRING : 0u) |
            (g_ota_visible ? CGOV_F_OTA : 0u) |
            (g_offchg_active ? CGOV_F_OFFCHG : 0u) |
            (g_rtp_running ? CGOV_F_RTP_BG : 0u) |
            (moving ? CGOV_F_MOVING : 0u) |
            (spd_valid ? CGOV_F_SPD_VALID : 0u);
        asuka_cache_tick_pressure(now_ms, (int)cgov_flags);
    }

    if(!parked) voltage_tick(now_ms,!g_ota_visible && !g_offchg_active && !(proj_live && page==1) && wifi_seen && !loss_pending);
    if(!parked) draw_panel(now_ms, proj_live, cp_state, l_lvl, r_lvl, l_m, r_m, moving||!spd_valid);

    static uint8_t announced;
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

    am_display_busy=g_was_proj || (proj_live && page == 1) || de_retiring || g_de_dual.direct_hooked || g_de_dual.vi_active;
    pg.safe=powered && spd_valid && speed01==0 && !moving && !l_lvl && !r_lvl &&
        !h && !c && !asuka_is_reverse_gear() && !(page==1 && proj_live) &&
        !any_ecu_err_flag() && n3_get_exchanged_data(N3_PROP_ABS_FAULT)<=0 &&
        n3_get_exchanged_data(N3_PROP_ABNORMAL_CHARGER)<=0;
    /* P1 Checked n3_navi_video_ctrl pipeline control */
    int pending = (n3_get_exchanged_data(N3_PROP_BT_NAVI_STATUS) > 0) ||
                  (n3_get_exchanged_data(N3_PROP_NAVI_FRAME_RDY) > 0);
    if (pending && !manual_exit && !proj_live && g_rtp_running && (page == 1 || profile.opt[OPT_CP_AUTO_IN]) &&
        (now_ms - g_last_recover_ms) > 5000u) navi_recover(now_ms);
    static uint32_t last_rtp_start_try_ms;
    if (pending && !proj_live && !g_rtp_running && !manual_exit && (page == 1 || profile.opt[OPT_CP_AUTO_IN]) && boot_audit_allow_retry(&g_boot_audit,now_ms,1000u) && (!last_rtp_start_try_ms || (now_ms - last_rtp_start_try_ms) >= 1000u)) {
        last_rtp_start_try_ms = now_ms;
        void *ctx = N3_NAVI_VIDEO_CTX;
        if(ctx){
            /* V62+V74: Release Home GE2D PSRAM & defragment CMA BEFORE stock RTP allocates 305 KiB. */
            release_home_for_cma(page == 1);
            pp_sample(0,now_ms,ve_owner!=0);
        }
        if (ctx && n3_navi_video_ctrl(ctx, 8) == 0) {
            g_rtp_running = 1;
            g_last_recover_ms = now_ms;
        } else boot_audit_on_fault(&g_boot_audit,now_ms);
    }
    if (!pending && !g_was_proj) stop_rtp_if_running();

    /* ---------- Wireless Hot-Loadable Custom Theme Server (TCP 16870, Non-Blocking) ---------- */
    static unsigned consent_since;
    if(!diag_allowed)consent_since=now_ms;
    if(page==4 && depth==7 && now_ms-consent_since>=180000u)back();
    if(!mrp_mode){
        if(g_mem_reclaim_on){
            mr_steps=0;
            g_mem_reclaim_on=0;
            asuka_home_ge_release_obj(NULL);
        }
    }else if(!g_mem_reclaim_on && spd_valid && !moving && !(proj_live && page==1) && !g_was_proj && !de_retiring && !g_offchg_active && g_tnet.stage_fd<0){
        mr_enable();
        if(g_mem_reclaim_on) g_hge_stats.wp_tried=0u;
    }
    if(spd_valid && !moving && !page && !g_rtp_running && !intro_visible &&
       !intro_preparing && g_tnet.stage_fd<0 && !g_misc_p->snapshot.raw)amm_compact(now_ms);
    slot_allowed=spd_valid&&!moving&&!g_ota_visible&&!(proj_live && page==1)&&!g_offchg_active;
    diag_allowed=slot_allowed&&page==4&&depth==7;
    /* Do not synchronously write a multi-record LOG2 group mid-morph. */
    if(!(g_ha.mus_active && !page && hud_live && now_ms-diag_last<31000u && !g_ota_visible) &&
       !diag_allowed&&!intro_visible&&!intro_preparing&&!g_ota_visible&&(!proj_live || page==4)&&g_tnet.stage_fd<0&&!g_offchg_active){
        diag_group=1;
        static uint32_t mr_last;
        unsigned mr_prev=md[SCENE];
        unsigned flags=mrp_mode | (g_mem_reclaim_on<<1) | (g_ext_inited<<2);
        unsigned scene=flags|(page<<8)|(g_rtp_running<<16)|(mr_steps<<24);
        if(now_ms-mr_last>=(scene!=mr_prev?1000u:5000u)){
            diag_now=now_ms;
            mr_last=now_ms;
            diag_emit(mr_used,mr_borrow,mr_peak,dp8(202u,flags,mr_bad&255u,mr_bad>>8),mr_hits);
            mr_snapshot(scene);
            {
                const AsukaCacheGovState *cg = &g_cgov;
                diag_emit139(cg->before_cma_contig, cg->after_cma_contig,
                    dp8(cg->skip_reason, cg->last_evicted, cg->last_dur_ms, cg->budget_overruns),
                    200u, (uint16_t)(cg->last_flags | ((uint16_t)((page & 0x0Fu) | ((cg->cadence_tier & 0x0Fu) << 4)) << 8)),
                    dp16(cg->reclaim_runs, cg->reclaim_evicts));
#if V140_DIAG
                diag_emit(vs_early,vs_defers,vs_peak_ms,dp8(188u,146u,vs_holding,0),vs_late);
                diag_emit(g_lv_vsync_flushes,g_lv_vsync_timeouts,__atomic_load_n(&cp_busy_n,__ATOMIC_RELAXED),
                    dp8(187u,146u,vs_result,g_lv_last_scanout_id),__atomic_load_n(&cp_band_n,__ATOMIC_RELAXED));
#endif
                diag_emit139(cg->v139.raw_bonus_last, cg->v139.eff_bonus_last,
                    cg->v139.sys_free_min,
                    212u, (uint16_t)(cg->v139.bonus_mode | ((uint16_t)cg->v139.p2_flags << 8)),
                    cg->v139.sys_contig_min);
            }
            if(amc){
                __typeof__(amc) ac = amc;
                diag_emit139(ac->live[0],ac->live[1],ac->live[2],204u,(uint16_t)(ac->count|((uint16_t)ac->max_count<<8)),ac->sp_top-ac->sp_bottom);
                diag_emit139(ac->peak[0],ac->peak[1],ac->peak[2],206u,(uint16_t)(am_widgets[0]|((uint16_t)am_widgets[2]<<8)),ac->failed);
                diag_emit139(ac->overflow,ac->invalid,ac->foreign,207u,am_widgets[1],ac->collisions);
            }
            if(arena){
                __typeof__(arena) ar = arena;
                amm_stats st;
                amm_get_stats(&st);
                diag_emit139(ar->used,st.free_bytes,st.largest,199u,ar->reason,ar->peak);
                diag_emit139(ar->ok[0],ar->ok[1],ar->fail,201u,(uint16_t)(ar->glows|((uint16_t)ar->moved<<8)),ar->fallback);
                diag_emit139(st.pinned,st.retiring,st.stale,203u,ar->split,st.deferred);
            }
        }
        if (g_cgov.menu.pending_log && (now_ms - g_cgov.menu.last_flush_ms) >= 250u) {
            V138MenuDiag *mm = &g_cgov.menu;
            diag_now = now_ms;
            mm->last_flush_ms = now_ms;
            mm->pending_log = 0u;
            diag_emit(dp16(mm->trans_seq, mm->first_vis_ms),
                dp16(mm->dt_p95_ms, mm->dt_max_ms),
                dp16(mm->dt_gt33, mm->dt_gt50),
                dp8(211u, 146u,
                    (uint8_t)((mm->from_page & 0x0Fu) | ((mm->to_page & 0x0Fu) << 4)),
                    (uint8_t)((mm->submit_id & 0x0Fu) | ((mm->scanout_id & 0x0Fu) << 4))),
                dp16((uint16_t)mm->anom_flags | ((uint16_t)mm->slide_reason << 8), mm->stock_fail_delta));
        }
        if(diag_transition_pending && !g_was_proj && !de_retiring){
            diag_write_transition(now_ms);
        }
        diag_write_ge2d_probe(now_ms);
#if ASUKA_GE2D_STAGE2_SELFTEST_ENABLE
        if(ge_requested && spd_valid && !moving && !g_was_proj && !de_retiring && de_state()==DE_CLOSED && g_ge2d.stage1.stage1_ready && !g_ge2d.stage2.ran){
            /* V74: On non-projection pages (e.g. Settings page=4), stop standby RTP even if CarPlay auto-connected so CMA frees 305 KiB! */
            if (!g_was_proj && page != 1) stop_rtp_if_running();
            release_home_for_cma(1);
            diag_finish();
            (void)asuka_ge2d_stage2_run_once(now_ms);
            apply_page_budget(page >= 4 ? ASUKA_CACHE_BUDGET_MENU : ASUKA_CACHE_BUDGET_HOME, mr_bonus, 0, page >= 4 ? 2u : 1u);
            diag_write_ge2d_probe(now_ms);
        }
#endif
        {
            static uint32_t cov_log_ms, cov_log_sig;
            const Os39MetaState *m = &g_meta;
            uint32_t csig = (m->cover_gen << 16) ^ (m->cover_rx_mask << 4) ^
                            ((uint32_t)(m->music.valid & 1u)) ^
                            ((uint32_t)(m->music.has_cover & 1u) << 1) ^
                            ((uint32_t)(g_cov_lg_buf != NULL) << 2);
            if ((m->rx_ok || m->music.valid || m->cover_gen) &&
                (csig != cov_log_sig || (uint32_t)(now_ms - cov_log_ms) >= 30000u)) {
                cov_log_sig = csig; cov_log_ms = now_ms;
                uint8_t cf = (uint8_t)((m->music.has_cover & 1u) |
                    ((g_cov_lg_buf != NULL ? 1u : 0u) << 1) |
                    ((m->cover_rgb565 != NULL ? 1u : 0u) << 2));
                diag_now = now_ms;
                (void)diag_emit(m->rx_ok, m->cover_rx_mask, m->cover_gen,
                    dp8(205u, m->music.valid & 1u, cf, m->music.play_state),
                    m->music.track_id);
            }
        }
        diag_write(now_ms,spd_valid?speed01:-1,soc_valid?soc:-1,(int16_t)trip_raw_pwr,
                   cp_state,(l_lvl&15)|((r_lvl&15)<<4),g_hw_pwm_pct,read_tcs_state());
        diag_finish(); diag_group=0;
    }
    if (!parked && !intro_visible && theme_net_poll(now_ms, n3_wifi_is_connected() > 0, g_ota_visible || (proj_live && page == 1))) {
        if (theme_is_active()) {
            profile.opt[OPT_WALLPAPER] = WALLPAPER_CUSTOM+theme_slot;
            theme_loaded_mode = (uint8_t)(2u + theme_slot);
        }
        force_hud = 1;
    }

    /* ---------- CarPlay Projection Mode: 100% Pure 480x272 Video, ZERO Occlusion ---------- */
    if (!proj_live || page!=1 || loss_pending) rate_candidate=0;
    if (proj_live && page == 1 && (!de_retiring || g_was_proj)) {
        AsukaDeDualState *dd = &g_de_dual;
        if (de_retiring) {
            AOS_IPC->motion_phase = 3u;
            return;
        }
        if (!g_was_proj) {
            ring_anim_reset();
            ring_credit=0;
            fx_zero(&cp_raw_n, 2u * sizeof(unsigned));
            cp_start_tick=now_ms;
            cp_seen_total=cp_shown_total=cp_gui_peak=cp_copy_peak=0;
            pp_watch_start(now_ms);
#if V140_PACE
            media_reset(now_ms);
#endif
            cp_dup_n=cp_race_n=cp_band_n=cp_busy_n=0;
            cp_cb_total=cp_cb_copy_max_ms=cp_ready_tick=cp_wake_max_ms=cp_sync_max_ms=cp_fast_flips=0;
            cp_ge_ok=cp_ge_fb_count=cp_ge_fb_reason=cp_ge_src_addr=cp_ge_max_ms=0;
            cp_backend_max_ms=cp_cockpit_max_ms=cp_sleep_max_ms=0;
            fx_zero(&cp_loops, 4u * sizeof(unsigned));
            cp_lat_reset(&g_cp_lat);
            fx_zero(&g_mem_budget, sizeof g_mem_budget);
            pp_fb_idle_ever=0;
            pp_fb_idle_defer=1u;
            ge_live_base=g_ge2d.s3_carplay_blits;
            ge_live_skip=ge_live_attempt=ge_live_max=0;
            pp_retry_start(now_ms);
            asuka_home_ge_release_cb();
            lv_image_cache_drop(NULL);
            pp_reason=0;
            pp_sample(2,now_ms,ve_owner!=0);
            dd->pp_alloc_failed = 0;
            if (!asuka_de_pp_ensure(0x3fc00u)) {
                cp_count(&cp_stats.no_mem);
                diag_cp_no_mem_total++;
                mem_budget_on_oom(&g_mem_budget, now_ms);
            } else {
                mem_budget_on_recover(&g_mem_budget, now_ms,
                    dd->pp_mode >= 2u ? MEM_TIER_2CMA_PINGPONG : MEM_TIER_1CMA_SINGLE);
            }
            pp_sample(3,now_ms,ve_owner!=0);
            sample_budget();
            diag_cp_initial_mode = diag_cp_last_mode = dd->pp_mode;
            diag_cp_enter_cnt++;
            diag_transition_pending=1;
        }
        if(g_was_proj && (pp_watch(now_ms) ||
           (dd->pp_mode==2u && de_state()==DE_IDLE && g_ge2d.ownership_paused &&
            (asuka_ge2d_is_quarantined(dd->pp_buf[0]) ||
             asuka_ge2d_is_quarantined(dd->pp_buf[1]))))){
            dd->vi_ui_hidden=0u;
            show_carwithin_img((const void *)(uintptr_t)N3_NAVI_FRAME_BUF);
            wake_refresh=1;
            diag_cp_last_mode=0;
            diag_transition_pending=1;
            pp_retry_start(now_ms);
            (void)asuka_de_retire();
            AOS_IPC->motion_phase = 3u;
            return;
        }
        unsigned prev_tries=pp_retries;
        if(g_was_proj && pp_upgrade(now_ms)){
            diag_cp_last_mode=dd->pp_mode;
            diag_transition_pending=1;
        }
        if(prev_tries!=pp_retries){ pp_sample(4,now_ms,ve_owner!=0); sample_budget(); }
        if (!g_was_proj) {
            g_was_proj = 1;
            g_boot_active = 0;
            g_proj_enter_ms = now_ms;
            g_last_recover_ms = now_ms;
            void *ctx = N3_NAVI_VIDEO_CTX;
            if (ctx && !g_rtp_running) {
                if (n3_navi_video_ctrl(ctx, 8) == 0) g_rtp_running = 1;
            }
            update_vehicle_indicators(0, now_ms);
            if (!critical_hot) g_toast_active = 0;
            update_toast_anim(now_ms, 1);
            update_edge_radar_glows(0, 0, 0, 0, 1);
        }
        if ((critical_hot || dd->disabled_by_fault) && dd->vi_active) {
            if (asuka_de_stop_vi()) {
                if (critical_hot) g_handoff.alarm_reentry_pending = 1u;
                dd->vi_ui_hidden = 0u;
                if (cp_valid) show_carwithin_img((const void *)(uintptr_t)dd->pp_buf[dd->pp_front]);
                wake_refresh = 1;
            }
        } else if (!de_sync_pending && (!dd->direct_hooked || de_state()==DE_IDLE) &&
                   disp_handoff_can_reenter_direct(
                       g_handoff.alarm_reentry_pending, critical_hot, proj_live, page,
                       g_was_proj, de_retiring, dd->vi_active, cp_valid,
                       dd->pp_mode, dd->opt_in, dd->disabled_by_fault, 0)) {
            uint32_t snap_re = dd->pp_buf[dd->pp_front];
            if (snap_re && asuka_de_vi_present_rgb565_ex(snap_re, 480u, 272u, 1, 1) == 0 && asuka_de_sync()) {
                dd->vi_ui_hidden = 1u;
                cp_last_commit = now_ms;
            } else if (de_sync_pending) {
                dd->disabled_by_fault=1u;
                g_handoff.alarm_reentry_pending=0u;
                if (!asuka_de_stop_vi()) return;
                lv_obj_invalidate(g_ui.carwithin_img);
                wake_refresh=1;
            }
        }
        uint32_t fts=N3_NAVI_FRAME_TS_MS;
        int direct=dd->direct_hooked;
        int has_direct=direct && de_state()==DE_READY;
#if V140_PACE
        /* Keep DE_READY owned. Never defer urgent UI or transition work. */
        if(has_direct && !critical_hot && dd->vi_active && dd->vi_ui_hidden &&
           !dd->disabled_by_fault && !de_retiring && !media_due(now_ms)) return;
#endif
        if(has_direct || N3_NAVI_FRAME_DIRTY!=0u){
            N3_NAVI_FRAME_DIRTY=0u;
            accept_home_rate(spd_valid && !moving,direct?
                __atomic_load_n(&de_rate_word,__ATOMIC_ACQUIRE):
                decode_rate_card((const volatile uint16_t *)N3_NAVI_FRAME_BUF));
            if(direct && !has_direct) return;
            cp_count(&cp_stats.seen); ++cp_seen_total;
            int first=!cp_valid;
            uint32_t snap;
            int skip_clean=has_direct;
            int mailbox_fallback = !dd->pp_ready;
            if(has_direct){
                snap=dd->pp_buf[dd->pp_front];
                dd->direct_shown=dd->direct_seq;
                cp_last_commit=now_ms;
            }else if(mailbox_fallback){
                ++cp_raw_n;
                snap=(uint32_t)(uintptr_t)N3_NAVI_FRAME_BUF;
                cp_valid=1;
                cp_last_commit=now_ms;
            }else{
                snap=asuka_os3_pp_snap_navi();
            }
            if(snap){
                if(!critical_hot && dd->pp_mode==1u &&
                   !de_retiring && !dd->direct_hooked && !dd->vi_active &&
                   de_state()==DE_CLOSED && !de_sync_pending){
                    pp_fb_idle_defer=0u;
                    if(asuka_de_pp_upgrade_fb_idle()){
                        diag_cp_last_mode=dd->pp_mode;
                        diag_transition_pending=1;
                        pp_sample(3,now_ms,ve_owner!=0);
                        sample_budget();
                    }
                }
                uint32_t t_s0=N3_RT_TICK_MS;
                if(has_direct && cp_ready_tick) upd_max16(&cp_wake_max_ms, t_s0-cp_ready_tick);
                uint8_t cur_slot = dd->pp_front;
                int slot3_released = 0;
                int de_ok = 0;
                if(dd->pp_mode>=2u && dd->opt_in && !dd->disabled_by_fault && !critical_hot){
                    int pr = de_present_sync_slot(snap, cur_slot, has_direct && dd->pp_mode == 3u, skip_clean);
                    de_ok = (pr > 0);
                    slot3_released = (pr != 0 && has_direct && dd->pp_mode == 3u);
                }
                if(has_direct) upd_max16(&cp_sync_max_ms, N3_RT_TICK_MS-t_s0);
                if(de_ok){
                    if(!cp_direct_ms) cp_direct_ms=N3_RT_TICK_MS-cp_start_tick+1u;
                    dd->vi_ui_hidden=1u;
                }else if(cp_valid){
                    if(de_sync_pending) dd->disabled_by_fault=1;
                    if(dd->vi_active && !asuka_de_stop_vi()) return;
                    dd->vi_ui_hidden=0u;
                    if(first || dd->pp_mode>=2u) show_carwithin_img((const void *)(uintptr_t)snap);
                    else { g_carwithin_dsc.data=(const void *)(uintptr_t)snap; lv_obj_invalidate(g_ui.carwithin_img); }
                    wake_refresh=1;
                }
                if(cp_valid) cp_record_shown_frame();
                if(has_direct){ if(!slot3_released) de_set(DE_IDLE); }
                else if(dd->pp_mode>=2u) asuka_de_direct_arm();
            }
        } else if (g_rtp_running && (now_ms - g_last_recover_ms) > 5000u) {
            uint32_t ref_ms = (fts != 0u) ? fts : g_proj_enter_ms;
            if ((now_ms - ref_ms) > 5000u) navi_recover(now_ms);
        }
        if(proj_live && page==1){ mios_dock_hide(); }
        AOS_IPC->motion_phase = 3u;
        return;
    }

    /* Returning from CarPlay -> teardown DE VI layer, restore HUD */
    if (g_was_proj) {
        sample_budget();
        cp_duration=now_ms-cp_start_tick;
        diag_transition_pending=1;
        proj_teardown_common();
        pp_sample(5,now_ms,ve_owner!=0);
        pp_home_check=1;
        if (g_ui.root) lv_obj_invalidate(g_ui.root);
        has_frame=0;
        seen_ts=N3_NAVI_FRAME_TS_MS;
        N3_NAVI_FRAME_DIRTY = 0u;
        force_hud = wake_refresh = 1;
    }

    /* Non-home pages (1=CP standby, 2=Radar, 3=Info, 4=Settings, 5=Menu) */
    if (page) {
        update_vehicle_indicators(0, now_ms);
        update_edge_radar_glows(page == 2, l_lvl, r_lvl, w_in, page != 2 && (g_glow_l_cur || g_glow_r_cur));
        update_toast_anim(now_ms, 0);
        if (mios_dock_step(now_ms, !(l_lvl || r_lvl || critical_hot || (page == 1 && proj_live)), 0, 256)) wake_refresh = 1;
        if (mios_dock_anim_busy()) panel_anim_live = 1;
        AOS_IPC->motion_phase = (uint8_t)(3 + page);
        return;
    }

    /* V18-02 Dedicated Charging Page (pauses wallpaper animations, preserves backend poll) */
    if (g_offchg_active) {
        suspend_ring_urgent();
        g_boot_active = 0;
        hide_home_chrome(now_ms, 1);
        silence_home_overlays(now_ms, 0, g_glow_l_cur || g_glow_r_cur);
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

    if(intro_visible || (intro_preparing && !ring_menu_open && !ring_sub && !g_toast_active && !critical_hot)){
        /* Preserve keys, networking, alerts, radar and stock events above.
         * Only the foreground frame is scheduled until the last image exits. */
        mios_dock_hide();
        update_vehicle_indicators(intro_preparing?3:0,now_ms);
        update_edge_radar_glows(0,0,0,0,g_glow_l_cur || g_glow_r_cur);
        update_toast_anim(now_ms,1);
        AOS_IPC->motion_phase=1u;
        return;
    }
    if(boot_foreground){
        boot_foreground=0;
        force_hud=wake_refresh=1;
        lv_obj_invalidate(g_ui.root);
    }

    /* ---------- 1. Gear and wallpaper state ---------- */
    int gear=map_gear_index(n3_get_exchanged_data(N3_PROP_GEAR_STATE));
    if(force_hud || gear!=g_last_gear_code) {
        int was_valid = !force_hud && g_last_gear_code>=0 && g_last_gear_code<6 && gear<6;
        if(!shift_hold) shift_started=now_ms;
        shift_hold=was_valid;
        g_gear_anim_ms=now_ms;
        g_last_gear_code=gear;
    }
    int cust_sel = custom_theme_selected();
    if(cust_sel && ring_sub != 2){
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
        dy=(ease*14)>>8;
        int alpha=age<128u?(ease>0?255-(ease>>1):255):255+((ease*3)>>2);
        aos_thunk_img_opa(badge_img, (uint32_t)alpha);
    }
    if(!volt_img) volt_img=make_img(g_ui.root,500,0,&menu_crumb_fld);
    int32_t pwr_w = (trip_raw_pwr == -1) ? 0 : (int32_t)(int16_t)(trip_raw_pwr & 0xFFFF);
    int tcs_state = read_tcs_state();
    int target_spd = spd_valid ? (int)((speed01 + 5) / 10) : -1;
    if (target_spd > 199) target_spd = 199;
    check_tcs_toast(tcs_state, now_ms);
    /* ---------- Custom Hot-Loaded Theme Path (Isolated, Auto-Fallback to Built-in) ---------- */
    if (cust_sel && ring_sub != 2) {
        g_custom_theme_rendering = 1;
        apply_page_budget(reuse_tiles ? home_base : ASUKA_CACHE_BUDGET_CUSTOM, mr_bonus, 0, reuse_tiles ? 1u : 4u);
        if (g_bg_live) release_bg_cache();
        else if (hud_live) hide_hud();
        g_boot_active = 0;
        AOS_IPC->motion_phase = 2u;
        uint32_t needs=(g_te.built && g_te.applied_gen==g_theme.generation)?used_inputs:~0u;
#define NEED(k) (needs & (1u<<(k)))
        static int32_t g_theme_pwr_x16;
        static uint8_t g_theme_pwr_init, g_theme_smooth_busy;
        int32_t disp_pwr = pwr_w;
        if (theme_hdr()->flags & THFLAG_SMOOTH_TELEM) {
            int32_t tgt_p = pwr_w * 16;
            if (force_hud || !g_theme_pwr_init) { g_theme_pwr_x16 = tgt_p; g_theme_pwr_init = 1u; }
            else {
                int32_t diff = tgt_p - g_theme_pwr_x16;
                int32_t step = g_theme.is_builtin ? diff*(int32_t)dt_ms/44 : (diff*(int32_t)dt_ms)>>6;
                if (diff && !step) step = (diff > 0) ? 16 : -16;
                if ((diff > 0) ? (step > diff) : (step < diff)) step = diff;
                g_theme_pwr_x16 += step;
            }
            disp_pwr = (g_theme_pwr_x16 + 8) >> 4;
        } else { g_theme_pwr_init = 0u; g_theme_pwr_x16 = pwr_w * 16; }
        uint32_t ts_sec = (NEED(TPROP_HOUR)||NEED(TPROP_MINUTE))?(uint32_t)n3_get_exchanged_data(N3_PROP_TIMESTAMP):0;
        int range_km    = NEED(TPROP_RANGE_KM)?read_range_km():-1;
        if (!spd_valid) {
            g_drawn_spd = -2;
            g_disp_spd_x16 = -1;
            g_theme_spd_x16 = -1;
        } else {
            g_disp_spd_x16 = speed_step_x16(g_disp_spd_x16,target_spd,dt_ms,force_hud);
            g_drawn_spd = (g_disp_spd_x16 + 8) >> 4;
            if(g_theme.is_builtin){
                int rail=(int)(speed01*16+5)/10;
                if(rail>1600)rail=1600;
                int delta=rail-g_theme_spd_x16;
                int step=delta*(int)dt_ms/(int)(58u+dt_ms);
                if(force_hud || !g_te.live || g_theme_spd_x16<0)g_theme_spd_x16=rail;
                else g_theme_spd_x16+=step ? step : (delta>0)-(delta<0);
            }else g_theme_spd_x16 = g_disp_spd_x16;
        }
        g_theme_smooth_busy = (uint8_t)((spd_valid && g_disp_spd_x16 != target_spd * 16) ||
                                        (g_theme_pwr_init && g_theme_pwr_x16 != pwr_w * 16));
        int32_t t_hh = -1, t_mm = -1;
        if (ts_sec != 0u && ts_sec != 0xFFFFFFFFu) {
            uint32_t sec_day = (ts_sec + 28800u) % 86400u;
            t_hh = (int32_t)(sec_day / 3600u);
            t_mm = (int32_t)((sec_day % 3600u) / 60u);
        }
        int32_t fmask = (any_ecu_err_flag() ? 1 : 0) |
                        ((n3_get_exchanged_data(N3_PROP_ABS_FAULT) > 0) ? 2 : 0) |
                        ((n3_get_exchanged_data(N3_PROP_ABNORMAL_CHARGER) > 0) ? 4 : 0) |
                        (h ? 8 : 0) | (c ? 16 : 0);
        int32_t *tprops = g_misc_p->tprops;
        tprops[TPROP_NONE]        = 0;
        tprops[TPROP_SPEED_KMH]   = spd_valid ? g_drawn_spd : -1;
        tprops[TPROP_GEAR]        = gear;
        tprops[TPROP_SOC]         = soc_valid ? soc : -1;
        tprops[TPROP_RANGE_KM]    = range_km;
        tprops[TPROP_POWER_W]     = disp_pwr;
        tprops[TPROP_REGEN]       = (pwr_w < -30) ? 1 : 0;
        tprops[TPROP_HOUR]        = t_hh;
        tprops[TPROP_MINUTE]      = t_mm;
        tprops[TPROP_TURN_L]      = NEED(TPROP_TURN_L) && asuka_is_turn_left_on();
        tprops[TPROP_TURN_R]      = NEED(TPROP_TURN_R) && asuka_is_turn_right_on();
        static const uint8_t tp_id[7] = {
            TPROP_LAMP_POS, TPROP_LAMP_LOW, TPROP_LAMP_HIGH, TPROP_LAMP_FOG,
            TPROP_CRUISE, TPROP_CHARGING, TPROP_BT_CONN
        };
        static const uint16_t tp_pr[7] = {
            AOS_PCODE(N3_PROP_LAMP_POS), AOS_PCODE(N3_PROP_LAMP_LOW), AOS_PCODE(N3_PROP_HIGH_BEAM), AOS_PCODE(N3_PROP_LAMP_FOG),
            AOS_PCODE(N3_PROP_CRUISE_ONOFF), AOS_PCODE(N3_PROP_CHARGING_STATUS), AOS_PCODE(N3_PROP_BT_BLE_CONN)
        };
        for (int i = 0; i < 7; i++)
            tprops[tp_id[i]] = (i == 6 || NEED(tp_id[i])) && (aos_thunk_get_prop_c(tp_pr[i]) > 0);
        tprops[TPROP_PARK]        = asuka_is_parking_gear();
        tprops[TPROP_TCS]         = tcs_state;
        tprops[TPROP_FAULT_MASK]  = fmask;
        tprops[TPROP_WIFI_CONN]   = (n3_get_exchanged_data(N3_PROP_WIFI_CONN_STATUS) == 2) ? 1 : 0;
        tprops[TPROP_CP_STATE]    = cp_state;
        tprops[TPROP_RADAR_L_LVL] = l_lvl;
        tprops[TPROP_RADAR_R_LVL] = r_lvl;
        tprops[TPROP_SHIFT_HOLD]  = shift_hold;
        tprops[TPROP_VOLTAGE_DV]  = voltage_dv;
        tprops[TPROP_TRIP_KM10]   = trip_distance_km10();
        tprops[TPROP_TRIP_MIN]    = trip_minutes();
        (void)os31_arbitrate(now_ms, wifi_seen && !loss_pending,
                             g_ota_visible || g_pwd_visible || (fmask != 0),
                             critical_hot || l_lvl || r_lvl);
        tprops[TPROP_NAV_DIR]     = (int32_t)g_os31.nav_dir;
        tprops[TPROP_MUSIC_ON]    = (int32_t)g_os31.music_capsule_vis;
#undef NEED
        v66_window=ge_requested && !proj_live && !loss_pending && !g_pwd_visible &&
            !intro_preparing && !critical_hot && !l_lvl && !r_lvl &&
            spd_valid && (!moving || asuka_ge2d_cap_mask()==ASUKA_HOME_GE_FULL_CAPS) && !fmask && g_tnet.stage_fd<0;
        int was_te_live = g_te.live;
        if (de_retiring || !pp_home_can_decode(now_ms)) {
            if (g_te.live) theme_hide();
            v66_window = 0;
            g_theme_anim_live = 0u;
            g_custom_theme_rendering = 0u;
            return;
        }
        if (g_theme.is_builtin) {
            int n2o = n3_get_exchanged_data(N3_PROP_NITROGEN_BOOSTING) > 0;
            if ((force_hud || !was_te_live) && !g_boot_active) {
                mios_fx_trigger_enter(now_ms, (uint8_t)profile.opt[OPT_ANIM_FAST]);
            }
            mios_fx_tick(now_ms, dt_ms, (uint8_t)profile.opt[OPT_ANIM_FAST],
                         gear, tprops[TPROP_PARK], (disp_pwr >= 2000 || n2o));
            int32_t odo=asuka_get_odo_total();
            tprops[TPROP_TRIP_KM10]=(unsigned)odo>=1000000000u ? -1 : odo/1000;
            static int16_t soc16;
            int target=tprops[TPROP_SOC]*16;
            if(!was_te_live || force_hud || target<0 || soc16<0) soc16=target;
            else {
                int delta=target-soc16;
                int step=delta*(int)dt_ms/180;
                if(dt_ms>=180)soc16=target;
                else soc16+=step ? step : (delta>0)-(delta<0);
            }
            tprops[TPROP_TRIP_MIN]=soc16;
            g_theme_smooth_busy |= soc16!=target;
            tprops[TPROP_GEAR]=mios_gear(gear,reverse,tprops[TPROP_PARK],
                spd_valid && !moving && !asuka_is_parking_raw(), n3_get_exchanged_data(N3_PROP_DRIVE_RAMP_ASSIST));
            mios_mot_tick(now_ms, dt_ms, tprops[TPROP_GEAR], speed01, (uint8_t)(
                (tprops[TPROP_PARK] ? MIOS_MOT_FL_PARK : 0u) |
                (reverse ? MIOS_MOT_FL_REV : 0u) |
                (spd_valid ? MIOS_MOT_FL_SPD_OK : 0u) |
                ((critical_hot || l_lvl || r_lvl || fmask != 0) ? MIOS_MOT_FL_BLOCK : 0u) |
                (profile.opt[OPT_ANIM_FAST] == 2u ? MIOS_MOT_FL_SNAP : 0u)));
        }
        int changed=theme_render(now_ms,tprops,force_hud);
        v66_window=0;
        MiosFxState *mf = &g_mios_fx;
        if (g_theme.is_builtin) {
            int ent_p = (mf->enter_active && mf->enter_dur)
                ? mios_sub_p256(now_ms - mf->enter_t0, (mf->enter_dur * 77u) >> 8, (mf->enter_dur * 179u) >> 8)
                : 256;
            changed |= mios_mot_render(g_theme_spd_x16, force_hud || !was_te_live);
            changed |= mios_update_weather(now_ms, l_lvl || r_lvl);
            /* An open dock overlaps the last two rows of the glow. */
            if(changed && g_mios_dock.last_vis && g_mios_dock.open_p && g_mios_dock.anim_busy)
                lv_obj_invalidate(g_mios_dock.o[0]);
            changed |= mios_dock_step(now_ms, !(l_lvl || r_lvl || critical_hot || g_toast_active || g_boot_active), 1, ent_p);
        } else {
            mios_dock_hide();
        }
        static uint8_t s_te_ent; static uint32_t s_te_t0; static int16_t s_te_dy;
        if (!g_theme.is_builtin && (force_hud || !was_te_live) && profile.opt[OPT_ANIM_FAST] != 2 && !g_boot_active) {
            s_te_ent = 1u; s_te_t0 = now_ms - 16u;
        } else if (g_theme.is_builtin) {
            s_te_ent = 0u;
        }
        if (s_te_ent && g_te.live && g_te.root) {
            uint32_t el = now_ms - s_te_t0;
            uint32_t td = profile.opt[OPT_ANIM_FAST] ? 160u : 220u;
            int16_t dy_t = (el >= td) ? 0 : (int16_t)((page_dir * 16 * (256 - ease_out_cubic((int)(el * 256u / td)))) >> 8);
            if (dy_t != s_te_dy) { place(g_te.root, 0, dy_t); s_te_dy = dy_t; changed = 1; }
            if (el >= td) s_te_ent = 0u;
        } else if (s_te_dy && g_te.live && g_te.root) {
            place(g_te.root, 0, 0); s_te_dy = 0; changed = 1;
        }
        perf.wall+=changed;
        if (changed) {wake_refresh=1; ++g_home_perf.composed_frames;}
        g_theme_anim_live = (uint8_t)(g_te.live && theme_is_active() &&
            ((theme_hdr()->bg_mode >= TBG_ANIM_FULL && theme_hdr()->bg_frame_count > 1u) ||
             ((used_inputs & (1u << 31)) != 0u) || g_theme_smooth_busy || s_te_ent ||
             (g_theme.is_builtin && (mf->any_active || mios_mot_is_anim_busy() || mios_dock_anim_busy()))));
        show_badge(-1, 208, 33);
        int hide_def_volt = !(effects&8) || ((used_inputs & (1u << TPROP_VOLTAGE_DV)) != 0u);
        show_voltage(voltage_dv, hide_def_volt ? 500 : 374, 31, now_ms);
        int theme_has_turns = (used_inputs & ((1u << TPROP_TURN_L) | (1u << TPROP_TURN_R))) != 0u;
        int ind_mode = (theme_hdr()->flags & THFLAG_SAFETY_BAR) ? 1 : (theme_has_turns ? 0 : 2);
        update_vehicle_indicators(ind_mode, now_ms);
        update_edge_radar_glows(1,l_lvl,r_lvl,(effects&16)?w_in:128u,0);
        update_toast_anim(now_ms, force_hud);
        return;
    }
    if (g_custom_theme_rendering) {
        g_custom_theme_rendering = 0;
        apply_page_budget(ASUKA_CACHE_BUDGET_HOME, mr_bonus, 0, 1u);
    }
    g_theme_anim_live = 0u;
    theme_hide();

    static int8_t paper = -1, prev_de_retiring = 0;
    if (prev_de_retiring && !de_retiring) {
        ha_trigger_enter(now_ms, (uint8_t)profile.opt[OPT_ANIM_FAST]);
        force_hud = 1;
        wake_refresh = 1;
        if (g_ui.root) lv_obj_invalidate(g_ui.root);
    }
    prev_de_retiring = de_retiring;
    int wp_opt = (int)profile.opt[OPT_WALLPAPER];
    int eff_paper = (ring_sub == 2 && cust_sel) ? 4 : (wp_opt <= 2 ? 2 : 3);
    if (paper != eff_paper || force_hud || !ring_layout || (!g_bg_live && eff_paper == 3 && !de_retiring)) {
        if (paper != eff_paper) {
            if (g_bg_live || (eff_paper == 2 && hud_live)) release_bg_cache();
            paper = eff_paper;
        }
        if (!ring_layout) {
            ring_layout = prepare_hud();
            force_hud=1;
        }
        ring_bar_active = g_os39_feat.new_ring_ui && (paper == 3 || paper == 2) && ring_layout;
        if (paper == 3 && ring_layout) {

            /* OS3.9.17 (v49): Wait until CarPlay CMA is retired before decoding 261KB ring.jpg */
            if (!g_bg_live && !de_retiring && pp_home_can_decode(now_ms)) {
                n3_lv_set_size(g_ui.bg_img,480,272);
                /* V74: When GE2D is ready, offload ring.jpg directly to PSRAM via GE2D BITBLT
                 * (1 decode instead of 2, 0 KiB CMA cache footprint, prevents CarPlay CMA fragmentation!). */
                if (!asuka_home_ge_prepare_wallpaper(g_ui.bg_img, aos_pfx("ring.jpg"))) {
                    lv_image_set_src(g_ui.bg_img, aos_pfx("ring.jpg"));
                    lv_obj_invalidate(g_ui.bg_img);
                }
                place(g_ui.bg_img,ring_dx,g_ha.ring_dy);
                bg_last_dx = ring_dx; bg_last_dy = g_ha.ring_dy;
                g_bg_live=1;
                wake_refresh=1;
            }

        } else if (paper == 3) {
            /* HUD allocation failed. Keep the black background and retry later. */
            release_bg_cache();
        }
    }

    /* V7 display-only self check. Never feed its samples to the live filter. */
    int test_speed=-1, test_soc=-1;
    if (g_boot_active && (g_last_power_mode!=1 || paper != 3 || moving || !spd_valid || l_lvl || r_lvl || g_offchg_active || reverse==1 || critical_hot)) {
        g_boot_active = 0;
        force_hud=1;
        set_bg_opa(paper != 3 ? 0u : 255u);
    }
    if (g_boot_active) {
        uint32_t el = now_ms - g_boot_start_ms;
        if(el<2208u) el=el*2048u/2208u;
        if (el < 2048u) {
            int phase=el<768u || el>=1920u?0:el<1344u?(int)el-768:1920-(int)el;
            test_speed=(phase*44)>>8;
            if(el<1920u) {
                test_soc=(phase*45)>>8;
                if(test_soc>100) test_soc=100;
            }
            run_boot_choreo(el);
            AOS_IPC->motion_phase = 1u;
        } else {
            g_boot_active = 0;
            set_bg_opa(255u);
            force_hud = 1;
            AOS_IPC->motion_phase = 2u;
        }
    } else {
        AOS_IPC->motion_phase = 2u;
    }

    /* ---------- 3. Real Vehicle Telemetry (Validated) ---------- */
    uint32_t ts_sec  = (uint32_t)n3_get_exchanged_data(N3_PROP_TIMESTAMP);
    int range_km = read_range_km();
    if (!spd_valid) {
        if (force_hud || g_drawn_spd != -2) {
            g_drawn_spd = -2;
            g_disp_spd_x16 = -1;
        }
    } else {
        g_disp_spd_x16 = speed_step_x16(g_disp_spd_x16,target_spd,dt_ms,force_hud);
        int shown_spd = test_speed>=0?test_speed:(g_disp_spd_x16 + 8) >> 4;
        if (force_hud || shown_spd != g_drawn_spd) g_drawn_spd = shown_spd;
    }

    if(test_soc>=0){ soc=test_soc; soc_valid=1; }

    update_vehicle_indicators(1, now_ms);
    if(shift_hold && (ready_blocked || g_toast_active)){
        shift_hold=cover=0;
        badge=-1;
    }
    AsukaHomeAnim *ha = &g_ha;
    if (ring_layout) {
        ring_anim_tick(now_ms);
        if (g_bg_live) {
            int ge_wp = asuka_home_ge_prepare_wallpaper(g_ui.bg_img, aos_pfx("ring.jpg"));
            (void)(ge_wp ? asuka_home_ge_compose_bg(g_ui.bg_img, now_ms, ha->bg_scale_q10, (ha->mus_p && ha->bg_scale_q10==1024)?255u:ha->ring_opa, critical_hot || g_ota_visible || l_lvl || r_lvl) : 0);
            if (!g_boot_active) set_bg_opa((uint8_t)mp_lerp(255, 36));
            if (ring_dx != bg_last_dx || ha->ring_dy != bg_last_dy) {
                place(g_ui.bg_img, ring_dx, ha->ring_dy);
                bg_last_dx = ring_dx;
                bg_last_dy = ha->ring_dy;
            }
        }
    }
    /* A parked music view has a dedicated gear slot in the moving dock. */
    if (ring_layout && ha->mus_p && badge==6)
        show_badge(16,134+ring_mus_sh,276-((50*ha->mus_p)>>10)+5+ha->mus_ent_dy);
    else show_badge(badge,cover?(172+ring_dx):208,cover?(82+dy):62);
    cover_ring=cover;
    {
        int vx = ring_layout ? mp_lerp(323, 368 + ring_mus_sh) : 374;
        int vy = ring_layout ? (mp_lerp(246, 236) + ha->mus_ent_dy) : 31;
        show_voltage(voltage_dv, vx, vy, now_ms);
    }
    if(ring_layout){
        int hud_dirty=draw_hud(now_ms,gear,g_drawn_spd,soc_valid?soc:-1,range_km,ts_sec,
                            pwr_w < -30,l_lvl,r_lvl,(effects&1)?-1:tcs_state,shift_hold,
                            !g_boot_active && !ready_blocked && !critical_hot &&
                            !parking && !reverse && spd_valid && gear<6 && !g_toast_active && !g_tt_slot_cnt,
                            g_toast_active || critical_hot || l_lvl || r_lvl);
        perf.wall+=hud_dirty;
        if(hud_dirty) wake_refresh=1;
        if(hud_dirty) ++g_home_perf.composed_frames;
    }
    if (mios_dock_step(now_ms, ring_sub == 2 && !(l_lvl || r_lvl || critical_hot), 0, 256)) wake_refresh = 1;
    if (mios_dock_anim_busy()) ring_anim_active = 1;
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

#include "frame_dispatch.h"

/* ---------- Entry Point at 0x40074900 (DEAD_TEXT) ---------- */
static uint8_t g_loop_delay_ms;
__attribute__((section(".entry"), used, noinline))
uint32_t custom_lvgl_hook(uint32_t early_tag) {
    if (early_tag == 0x40222824u) {
        install_safe_view_vtable();
        return 0u;
    }
    if (early_tag == 1u) {
        uint32_t d = g_loop_delay_ms ? g_loop_delay_ms : 10u;
        g_loop_delay_ms = 10u;
        ((void (*)(uint32_t))0x4016FADEu)(d);
        return 0u;
    }
    g_key_this_tick = 0u;
    morph_render=0;

    uint32_t now_ms = N3_RT_TICK_MS;
    /* Boot telemetry and every runtime state pointer depend on this allocation. */
    if (!g_px_pool) {
        static uint32_t retry;
        if (retry && now_ms-retry < 250u) return 0u;
        retry = now_ms;
        px_pool_init();
        if (!g_px_pool) return 0u;
    }
    am_sample();
    DIAG_DC_CACHE();
    MISC_RT_CACHE();
    if(!g_boot_audit.marks)boot_audit_mark(&g_boot_audit,now_ms,0,0,0);
    uint32_t dt_ms = (g_motion_last_ms == 0u) ? 16u : (now_ms - g_motion_last_ms);
    if (dt_ms > 100u) dt_ms = 100u;
    g_motion_last_ms = now_ms;

    if (N3_CUSTOM_STATUS->magic != 0x4E334346u) {
        install_safe_view_vtable();
        N3_CUSTOM_STATUS->magic = 0x4E334346u;
        N3_CUSTOM_STATUS->version = AOS_VERSION;
    }
    static uint8_t once;
    static uint32_t cp_last_exit_ms;
    if (!once) { tnet_init_once(); reset_all(); once = 1; }
    if (g_was_proj && cp_last_exit_ms) upd_max16(&cp_sleep_max_ms, now_ms - cp_last_exit_ms);
    N3_CUSTOM_STATUS->tick_count++;
    AOS_IPC->guest_tick_ms = now_ms;

    /* Match stock 0x4004F85C / 0x400408BA / 0x40048A00:
     * 0 / >24 (0xFF) = off/standby; 5 = stock silent/screen-off charging state;
     * 2 = off-charging (poweroff_charge_view: auto-sleep after 30s, wake on key);
     * {4,6,12,18,19,20,22,23,24} = VCU boot password entry/lockout UI. */
    int32_t power_mode = asuka_get_power_on_mode();
    int pwd_mode = is_pwd_power_mode(power_mode);
    int powered = (power_mode > 0 && power_mode <= 24 && power_mode != 5) ? 1 : 0;
    /* Charging and power mode are separate VCU signals. Keep vehicle polling
       alive while a powered, parked vehicle only blanks its display. */
    int backend_powered = powered;
    int charging = powered && !pwd_mode && (power_mode == 2 ||
        (n3_get_exchanged_data(N3_PROP_CHARGING_STATUS)==1 &&
         n3_get_exchanged_data(N3_PROP_PARKING_STATE)==1));
    static const uint16_t chg_nz[6] = {
        AOS_PCODE(N3_PROP_DISPLAY_SPEED), AOS_PCODE(N3_PROP_REVERSE_MODE), AOS_PCODE(N3_PROP_ABNORMAL_CHARGER),
        AOS_PCODE(N3_PROP_HIGH_TEMP_WARN), AOS_PCODE(N3_PROP_LOW_TEMP_WARN), AOS_PCODE(N3_PROP_ABS_FAULT)
    };
    int eligible = charging && !any_ecu_err_flag() && !any_prop_nz(chg_nz, 6);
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
    int active_ui = powered && !pwd_mode && !g_ota_visible;
    int flipped=0;
    /* V60 Fast-Present: in steady-state 2x ping-pong CarPlay, flip DE and release DE_IDLE
     * BEFORE UART/CAN/LVGL work so the decoder thread can copy the next frame in parallel.
     * Stock backend side effects still execute unconditionally right below on the same tick. */
    if (g_ui_built && active_ui &&
        g_was_proj && page == 1 && !critical_hot && !de_retiring &&
        g_de_dual.direct_hooked && g_de_dual.vi_active && g_de_dual.pp_mode >= 2u &&
        g_de_dual.opt_in && !g_de_dual.disabled_by_fault && de_state() == DE_READY &&
#if V140_PACE
        media_due(N3_RT_TICK_MS) &&
#endif
        asuka_get_key_code() <= 0) {
        uint32_t t_wake = N3_RT_TICK_MS;
        if (cp_ready_tick) upd_max16(&cp_wake_max_ms, t_wake - cp_ready_tick);
        uint8_t cur_slot = g_de_dual.pp_front;
        uint32_t snap = g_de_dual.pp_buf[cur_slot];
        uint32_t t_s0 = N3_RT_TICK_MS;
        int is_slot3 = (g_de_dual.pp_mode == 3u);
        int fast_ok = (de_present_sync_slot(snap, cur_slot, is_slot3, 1) > 0);
        upd_max16(&cp_sync_max_ms, N3_RT_TICK_MS - t_s0);
        if (fast_ok) {
            flipped=1;
            g_de_dual.vi_ui_hidden = 1u;
            g_de_dual.direct_shown = g_de_dual.direct_seq;
            cp_last_commit = t_wake;
            cp_count(&cp_stats.seen); ++cp_seen_total;
            cp_record_shown_frame();
            cp_fast_flips++;
            if (!is_slot3) de_set(DE_IDLE);
        } else if (de_sync_pending) {
            g_de_dual.disabled_by_fault = 1u;
        }
    }

    /* P0-B: Always preserve stock UART/CAN event pump, 300ms VCU poll, heartbeat, Wi-Fi/SOS/key unpack & devid sync */
    uint32_t t_bk0 = N3_RT_TICK_MS;
    pump_stock_backend_side_effects(now_ms, backend_powered || pwd_mode, flipped);
    if (g_was_proj) upd_max16(&cp_backend_max_ms, N3_RT_TICK_MS - t_bk0);

    int radar_just_linked = uart_radar_poll(now_ms);
    static uint8_t theme_boot_synced;
    if(fx && (!powered||pwd_mode||g_was_proj||critical_hot||g_ota_visible||!ge_requested||fx_err||(page>=1&&page<=3))) {
        fx_release(); ring_cache_reset(); eq_frame_cur=99;
    }
    pg.safe=0;
    int ready = build_ui_once();
    /* OTA state also runs in the resource-free recovery view. */
    int upgrading = update_ota_lifecycle(now_ms);
    if (upgrading) { active_ui = 0; voltage_stop(); }
    if (upgrading || !ready || !powered || pwd_mode)
        tnet_suspend();
    if(de_retiring && active_ui) {
        if (asuka_de_retire()) { wake_refresh = 1; if (g_ui.root) lv_obj_invalidate(g_ui.root); }
    }
    if (ready) {
        if (!theme_boot_synced) {
            prefs_load_on_boot(theme_is_active());
            sync_theme_slot();
            theme_boot_synced = 1;
        }
        wake_refresh=0;
        if (!active_ui) {
            home_parked=0;
            
            critical_hot=0;
            g_toast_active=0;
            update_toast_anim(now_ms,1);
            proj_teardown_common();
            charge_view_hide();
            voltage_stop();
            hide_home_chrome(now_ms, 0);
            stop_settings();
        }
        if(pwd_mode){suspend_ring_urgent();intro_stop();theme_hide();}
        update_password_overlay(power_mode, pwd_mode);
        /* OS3.9.1: Re-arm boot intro on BT proximity/welcome/password/off-charge -> ride power_mode==1 */
        {
            static uint8_t prev_intro_pm, prev_intro_pwd, prev_intro_chg;
            if(!powered || pwd_mode || g_offchg_active){
                ride_intro_done=boot_foreground=start_after_intro=0;
            }
            if(power_mode!=1 && intro_visible) intro_stop();
            if (powered && !g_ota_visible &&
                boot_ride_edge(prev_intro_pm,(int)power_mode,prev_intro_pwd,pwd_mode,prev_intro_chg,g_offchg_active,ride_intro_done)) {
                ride_intro_done=0;
                intro_reset();
                g_power_on_ms = now_ms;
            }
            prev_intro_pm = powered ? power_mode : 0u;
            prev_intro_pwd = (uint8_t)pwd_mode;
            prev_intro_chg = g_offchg_active;
        }
        if (!pwd_mode) {
            uint32_t t_ck0 = N3_RT_TICK_MS;
            update_cockpit(powered, now_ms, dt_ms, radar_just_linked);
            if (g_was_proj) upd_max16(&cp_cockpit_max_ms, N3_RT_TICK_MS - t_ck0);
        }
        prefs_poll(now_ms, active_ui && !g_was_proj && g_tnet.stage_fd < 0);
    }

    int sliding=page_slide(now_ms,ready && active_ui && !de_retiring && !pwd_mode);
    v138_menu_on_tick(&g_cgov.menu, now_ms, g_lv_vsync_flushes,
        md ? md[STOCK_FAIL] : 0u, g_lv_vsync_timeouts,
        g_cgov.cma_contig_now, g_cgov.budget_overruns, sliding,
        g_lv_last_submit_id, g_lv_last_scanout_id);
    int any_anim=dispatch_animation(now_ms,ready,powered,pwd_mode) || sliding;
    diag_ring_wp_opt = profile.opt[OPT_WALLPAPER];
    diag_ring_flags = (uint8_t)((ring_layout ? 1u : 0u) | (ring_bar_active ? 2u : 0u) |
                      (hud_live ? 4u : 0u) | (g_offchg_active ? 8u : 0u) |
                      (ring_menu_open ? 16u : 0u) | ((ring_sub & 1u) << 5) |
                      (g_bg_live ? 64u : 0u) | (theme_is_active() ? 128u : 0u));
    /* V77: DE owns the physical UI plane until stop/retire. The hidden
       LVGL timer can submit a blank UI buffer even when no widget is visible.
       No periodic redraw while direct scanout owns it. Safety and lifecycle
       code above runs before this decision on every pass. */
    int cp_ok = active_ui && !critical_hot && !de_retiring;
    if (pp_fb_idle != 0u && (!g_was_proj || !g_de_dual.vi_ui_hidden || !cp_ok)) {
        pp_fb_idle_defer = 1u;
        (void)asuka_de_retire();
    }
    (void)disp_handoff_step(&g_handoff, now_ms, powered, pwd_mode || g_ota_visible, page,
                            (page == 1 && g_was_proj), g_was_proj, de_retiring, critical_hot,
                            g_de_dual.vi_active, cp_valid, g_de_dual.disabled_by_fault);
    int cp_steady_hidden = g_was_proj && g_de_dual.vi_ui_hidden && g_de_dual.direct_hooked && !wake_refresh && cp_ok;
    /* V62: Unconditionally skip LVGL whenever FB_IDLE is borrowed so LVGL can never write to FB_IDLE. */
    /* Keep the last scanned page during a rejected first snapshot. */
    int cp_skip_lvgl = (pp_fb_idle != 0u) || (g_was_proj && page==1 && cp_ok &&
        ((!cp_valid && !cp_shown_total && now_ms-g_proj_enter_ms<120u) ||
         (g_de_dual.vi_active && g_de_dual.vi_ui_hidden)));
    g_lv_vsync_wait_ms = 0u;
#if V140_HOME
    uint32_t failed_before=g_lv_vsync_timeouts;
#endif
    uint32_t vsync_before = g_lv_vsync_flushes;
    uint32_t gui_begin=N3_RT_TICK_MS;
    /* Poll only at GUI dispatch. Stock events and alarm state run above. */
    uint32_t delay = (cp_skip_lvgl || v141_defer(gui_begin)) ? 4u : lv_timer_handler();
    int lv_vsync_flipped = (g_lv_vsync_flushes != vsync_before);
    uint32_t gui_spent = lv_vsync_adjust_gui_spent(N3_RT_TICK_MS - gui_begin, g_lv_vsync_wait_ms);
    diag_ui_gui_frames++;
    diag_ui_gui_sum_ms += gui_spent;
    if (gui_spent > diag_ui_gui_max_ms) diag_ui_gui_max_ms = (gui_spent > 65535u) ? 65535u : (uint16_t)gui_spent;
    if (gui_spent >= 33u) diag_ui_slow_cnt++;
    if(g_was_proj){
        cp_max(&cp_stats.gui_ms,gui_spent);
        if(g_de_dual.direct_hooked){
            unsigned cap=cp_poll_delay(N3_RT_TICK_MS,cp_last_commit,cp_steady_hidden && cp_skip_lvgl,
                N3_NAVI_FRAME_DIRTY || de_state()!=DE_IDLE || de_sync_pending || loss_pending);
            if(delay>cap)delay=cap;
            if(delay>1u)++cp_relaxed;
        }
        else if((N3_NAVI_FRAME_DIRTY || de_state()==DE_READY) && delay>1u) delay=1u;
        else if(delay>4u) delay=4u; /* Also poll single-buffer and mailbox paths. */
        if(cp_stats.gui_ms>cp_gui_peak) cp_gui_peak=cp_stats.gui_ms;
        if(cp_stats.copy_ms>cp_copy_peak) cp_copy_peak=cp_stats.copy_ms;
    }
    int is_static_ui = (!page && !g_boot_active && !shift_hold && !ring_anim_active && !g_theme_anim_live && g_drawn_spd <= 0);
    boot_audit_mark(&g_boot_audit, now_ms, active_ui && N3_CUSTOM_STATUS->last_speed01 >= 0, ready && active_ui && !page && !g_boot_active && !intro_visible, g_was_proj && cp_shown_total);
    boot_audit_idle_tick(&g_boot_audit, is_static_ui && active_ui, any_anim);
    /* Projection stalls must not reduce the next wallpaper session's tier. */
    if(!g_was_proj && !page && active_ui && !sliding && !intro_visible && !g_boot_active)
#if V140_HOME
        fps_gov_tick(now_ms,gui_spent+ve_elapsed,failed_before!=g_lv_vsync_timeouts,
                     vs_result!=VS_PAN_ERROR && vs_result!=VS_TIMEOUT,is_static_ui);
#else
        fps_gov_tick(now_ms,gui_spent+ve_elapsed,0,1,is_static_ui);
#endif
    ve_elapsed=0;
    unsigned target_rate=ring_anim_active?home_rate:fps_gov_effective(ring_layout?ring_rate:home_rate, is_static_ui);
    if (active_ui && !page) {
        unsigned spent=N3_RT_TICK_MS-now_ms;
        if (ready && g_te.live && !intro_visible && theme_is_active() && g_theme_anim_live) {
            unsigned due=home_delay(16u,spent);
            if (theme_hdr()->bg_mode>=TBG_ANIM_FULL && theme_hdr()->bg_frame_count>1) {
                unsigned fps=theme_rate(theme_hdr()->bg_fps);
                target_rate=fps;
                unsigned bdue=(1000u-g_te.clock.budget%1000u+fps-1u)/fps;
                bdue=spent>=bdue?1u:bdue-spent;
                if(bdue<due) due=bdue;
            } else {
                target_rate=home_rate;
            }
            if(delay>due) delay=due;
        }
        if (hud_live && g_drawn_spd > 0) {
            uint32_t due = (1000u - ring_credit + ring_rate - 1) / ring_rate;
            due=home_delay(due,spent);
            if (delay > due) delay = due;
        }
        if(shift_hold || ring_anim_active){
            unsigned due=g_ha.mus_active ? motion_wait(&morph_clock,N3_RT_TICK_MS) : home_delay(16u,spent);
            if(ring_anim_active && g_hge_anim_buf){
                unsigned next=home_wait(&hge_clock,N3_RT_TICK_MS,home_rate);
                if(next && next<due)due=next;
            }
            if(delay>due)delay=due;
        }
    }
    sample_home_frame(now_ms,powered,pwd_mode,gui_spent);
    if(page || g_was_proj || !active_ui)g_home_perf.last_submit_ms=0;
    int disp_on = powered || pwd_mode || g_ota_visible;
    allow_local_pwm=powered&&!pwd_mode&&ready;
    update_hardware_display(disp_on, now_ms);

    /* Wake precisely for the stock poll instead of starting a long
       backend pass several ticks late. Never spin or skip the pump. */
    if (de_retiring || (powered && (g_ha.mus_active || g_was_proj || mios_dock_anim_busy()) &&
        (N3_RT_TICK_MS-last_vcu_poll_ms>=297u || N3_RT_TICK_MS-now_ms>=10u))) delay = 1u;
    else if (disp_on) {
        unsigned cap = g_was_proj ? 16u : 4u;
        if(!g_was_proj && ready && active_ui){
            unsigned t=N3_RT_TICK_MS;
            if(any_anim && (!page || panel_anim_live || sliding)){
                set_refresh_period(16u, 0);
                unsigned due=lv_vsync_flipped ? 1u : motion_wait(&ui_clock,t);
                if(due && due<cap)cap=due;
            }else if(!any_anim && (is_static_ui || page>=4) &&
                !g_key_this_tick && !critical_hot && !g_toast_active &&
                !g_chg_view.visible && !g_boot_active && !intro_visible && !loss_pending &&
                N3_CUSTOM_STATUS->last_speed01==0 && g_tnet.client_fd<0 &&
                !g_de_dual.direct_hooked && !N3_NAVI_FRAME_DIRTY){
                set_refresh_period(24u, 0);
                cap=idle_cap(t-last_vcu_poll_ms);
            }else{
                set_refresh_period(16u, 0);
            }
            if(verifying)cap=1;
        }
        if (delay > cap) delay = cap;
    }
    #ifdef ASUKA_QEMU
    if (!disp_on && delay > 40u) delay = 40u;
#else
    if (!disp_on && charging && delay > 40u) delay = 40u;
#endif
    g_loop_delay_ms = (uint8_t)(delay < 1u ? 1u : (delay > 40u ? 40u : delay));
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
    if(active_ui && ready && !g_was_proj){
        unsigned work=N3_RT_TICK_MS-now_ms;
        ++loop_samples;
        if(work>16u)++loop_over16;
        if(work>loop_peak)loop_peak=work;
        if(g_loop_delay_ms>4u)++loop_relaxed;
    }
    cp_last_exit_ms = g_was_proj ? N3_RT_TICK_MS : 0u;
    if(g_was_proj){
        unsigned wall=cp_last_exit_ms-now_ms;
        ++cp_loops; cp_wall+=wall; if(wall>cp_peak)cp_peak=wall;
    }
    return delay;
}
