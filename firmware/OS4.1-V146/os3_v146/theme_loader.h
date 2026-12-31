/*
 * Custom Theme Loader & Validator (Milestone 3)
 *
 * Uses dedicated LVGL 'U:' ROMFS driver (theme_romfs_drv.h) backed by verified
 * stock TFT 1945 POSIX file symbols. Never touches stock /data/romfs/default.rfs,
 * /data/asuka/asuka_os26.rfs, recovery, BL, or BLE.
 */
#ifndef N3_THEME_LOADER_H
#define N3_THEME_LOADER_H

#include "theme_format.h"
#include "theme_crc.h"
#include "theme_romfs_drv.h"

typedef enum {
    TLOAD_OK            = 0,
    TLOAD_ERR_NO_FILE   = 1,
    TLOAD_ERR_SHORT     = 2,
    TLOAD_ERR_MAGIC     = 3,
    TLOAD_ERR_VERSION   = 4,
    TLOAD_ERR_BOUNDS    = 5,
    TLOAD_ERR_CRC       = 6,
    TLOAD_ERR_MOUNT     = 7,
} ThemeLoadError;

#define THEME_BYTES (sizeof(ThemeHeader)+N3_THEME_MAX_WIDGETS*sizeof(ThemeWidgetDesc)+N3_THEME_MAX_RULES*sizeof(ThemeRuleDesc))
typedef struct {
#ifdef PP_MALLOC
    uint8_t *raw;
#else
    uint8_t raw[THEME_BYTES];
#endif
     /* omit padding to ROMFS */
    uint8_t  valid;                       /* 1 when raw[] passed full validation */
    uint8_t  mounted;                     /* 1 when /data/themes/active.rfs is mounted on 'U:' */
    uint8_t  enabled;                     /* 1 when custom theme should render on Home */
    uint8_t  last_err;                    /* ThemeLoadError */
    uint8_t  boot_frames;                 /* V20: validated custom boot animation frames (0 = built-in) */
    uint8_t  boot_fps;                    /* V20: validated custom boot animation FPS (15/20/24/30) */
    uint8_t  bg_yuv420_ok;                /* V106: 1 when static/base JPEG is D13x VE-safe baseline YUV 4:2:0 */
    uint8_t  is_builtin;                  /* V112: 1 when built-in MiOS Light Field theme is mounted */
    uint32_t generation;                  /* Incremented on every load/live-layout swap */
} ThemeStore;

static ThemeStore g_theme;
/* Keep one stable allocation for the lifetime of any layout references. */
static int theme_storage(void){
#ifdef PP_MALLOC
    if(!g_theme.raw)g_theme.raw=(uint8_t*)(uintptr_t)PP_MALLOC(THEME_BYTES);
    return g_theme.raw!=NULL;
#else
    return 1;
#endif
}
static int reuse_tiles;
/* Restrict cache retention to small, aligned baseline JFIF tiles. Look for
 * the first SOF in a bounded prefix. Unknown encoders keep eager eviction. */
static int tile_matches(const uint8_t *b,unsigned n,unsigned w,unsigned h) {
    for(unsigned i=2;i+19<=n;){
        if(b[i]!=255) return 0;
        unsigned marker=b[i+1],len=b[i+2]*256u+b[i+3];
        if(marker==192) return len==17 && b[i+4]==8 && b[i+5]*256u+b[i+6]==h &&
            b[i+7]*256u+b[i+8]==w && b[i+9]==3 &&
            b[i+11]==0x22u && b[i+14]==0x11u && b[i+17]==0x11u;
        if(len<2 || !(marker==224 || marker==219 || marker==196)) return 0;
        i+=2+len;
    }
    return 0;
}

static inline const ThemeHeader *theme_hdr(void) {
    return (const ThemeHeader *)(const void *)g_theme.raw;
}

static inline const ThemeWidgetDesc *theme_widgets(void) {
    return (const ThemeWidgetDesc *)(const void *)(g_theme.raw + sizeof(ThemeHeader));
}

static inline const ThemeRuleDesc *theme_rules(void) {
    const ThemeHeader *h = theme_hdr();
    return (const ThemeRuleDesc *)(const void *)(
        g_theme.raw + sizeof(ThemeHeader) + (uint32_t)h->widget_count * sizeof(ThemeWidgetDesc));
}

/* Strict validation of a theme.bin buffer before activation. Returns TLOAD_OK on pass. */
static int theme_validate_bin(const uint8_t *buf, uint32_t len) {
    if (!buf || len < sizeof(ThemeHeader)) return TLOAD_ERR_SHORT;
    const ThemeHeader *h = (const ThemeHeader *)(const void *)buf;
    if (h->magic != N3_THEME_MAGIC) return TLOAD_ERR_MAGIC;
    if (h->version != N3_THEME_VERSION) return TLOAD_ERR_VERSION;
    if (h->widget_count > N3_THEME_MAX_WIDGETS || h->rule_count > N3_THEME_MAX_RULES ||
        h->palette_count > 7u || h->bg_mode > TBG_ANIM_ROI ||
        h->bg_fps == 0u || h->bg_fps > 60u || h->bg_frame_count > N3_THEME_MAX_BG_FRAMES ||
        (h->bg_mode >= TBG_ANIM_FULL && h->bg_frame_count == 0u)) return TLOAD_ERR_BOUNDS;

    uint32_t payload_len = (uint32_t)h->widget_count * sizeof(ThemeWidgetDesc) +
                           (uint32_t)h->rule_count * sizeof(ThemeRuleDesc);
    if (sizeof(ThemeHeader) + payload_len > len ||
        sizeof(ThemeHeader) + payload_len > N3_THEME_MAX_BIN_BYTES) return TLOAD_ERR_SHORT;

    if (theme_crc32(buf + sizeof(ThemeHeader), payload_len) != h->payload_crc32) return TLOAD_ERR_CRC;

    uint32_t total_digits = 0u;
    const ThemeWidgetDesc *ws = (const ThemeWidgetDesc *)(const void *)(buf + sizeof(ThemeHeader));
    for (uint32_t i = 0; i < h->widget_count; i++) {
        if (ws[i].type > TWIDGET_BOX || ws[i].prop_id >= TPROP_COUNT ||
            (ws[i].color_idx != 0xFFu && ws[i].color_idx >= 7u) ||
            (ws[i].type == TWIDGET_FRAME_GAUGE && ws[i].asset_count == 0u)) return TLOAD_ERR_BOUNDS;
        if (ws[i].type == TWIDGET_DIGITS) {
            if (ws[i].asset_count == 0u || ws[i].asset_count > 4u) return TLOAD_ERR_BOUNDS;
            total_digits += (uint32_t)ws[i].asset_count + ((ws[i].flags & TWFLAG_SHOW_SIGN) ? 1u : 0u) + ((ws[i].flags & TWFLAG_SUFFIX_ASSET) ? 1u : 0u);
            if (total_digits > N3_THEME_MAX_DIGITS_POOL) return TLOAD_ERR_BOUNDS;
        }
    }
    const ThemeRuleDesc *rs = (const ThemeRuleDesc *)(const void *)(
        buf + sizeof(ThemeHeader) + (uint32_t)h->widget_count * sizeof(ThemeWidgetDesc));
    for (uint32_t i = 0; i < h->rule_count; i++) {
        if (rs[i].widget_idx >= h->widget_count || rs[i].prop_id >= TPROP_COUNT ||
            rs[i].op > TOP_BIT || rs[i].action > TACT_ANIM_CYCLE ||
            (rs[i].action == TACT_SET_COLOR && ((uint16_t)rs[i].param >= 7u))) return TLOAD_ERR_BOUNDS;
    }
    return TLOAD_OK;
}

/* Hot-apply a validated theme.bin directly in RAM (used by LIVE_LAYOUT drag preview). */
static int __attribute__((unused)) theme_apply_ram(const uint8_t *buf, uint32_t len) {
    int err = theme_validate_bin(buf, len);
    if (err != TLOAD_OK) {
        g_theme.last_err = (uint8_t)err;
        return err;
    }
    if(!theme_storage()){g_theme.last_err=TLOAD_ERR_SHORT;return TLOAD_ERR_SHORT;}
    reuse_tiles=0;
    for (uint32_t i = 0; i < len && i < THEME_BYTES; i++) {
        g_theme.raw[i] = buf[i];
    }
    g_theme.valid = 1u;
    g_theme.enabled = 1u;
    g_theme.bg_yuv420_ok = 1u;
    g_theme.is_builtin = 0u;
    g_theme.last_err = TLOAD_OK;
    g_theme.generation++;
    return TLOAD_OK;
}

static void __attribute__((unused)) theme_disable_to_default(void) {
    g_theme.enabled = 0u;
    g_theme.valid = 0u;
    g_theme.mounted = 0u;
    g_theme.boot_frames = 0u;
    g_theme.boot_fps = 0u;
    g_theme.bg_yuv420_ok = 0u;
    g_theme.is_builtin = 0u;
    g_theme.generation++;
}

#ifndef N3_THEME_HOST_TEST
static __attribute__((noinline)) void theme_digits(char *p, unsigned id) {
    for (int i = 2; i >= 0; --i) {
        p[i] = (char)('0' + id % 10u);
        id /= 10u;
    }
}

/* Load & mount /data/themes/active.rfs on boot or after wireless hot-upload commit. */
static int theme_icon_ok(unsigned id) {
    if (id>N3_THEME_MAX_ASSETS) return 0;
    static char icon[]="a/000.png";
    theme_digits(icon+2, id);
    uint32_t off,size;
    uint8_t hdr[24];
    if (!trfs_lookup(icon,&off,&size) || size<24 || size>N3_THEME_MAX_ICON_B ||
        trfs_pread(off,hdr,sizeof(hdr))!=24 || trfs_be32(hdr)!=0x89504e47u ||
        trfs_be32(hdr+4)!=0x0d0a1a0au || trfs_be32(hdr+12)!=0x49484452u) return 0;
    uint32_t w=trfs_be32(hdr+16), h=trfs_be32(hdr+20);
    return w && h && w<=480 && h<=272;
}

static __attribute__((noinline)) int theme_jpg_ok(const char *name, uint32_t max_b, uint32_t *out_off, uint32_t *out_size) {
    uint32_t off, size;
    uint8_t sig[2];
    if (!trfs_lookup(name, &off, &size) || size < 4u || size > max_b ||
        trfs_pread(off, sig, 2) != 2 || sig[0] != 255 || sig[1] != 216 ||
        trfs_pread(off + size - 2, sig, 2) != 2 || sig[0] != 255 || sig[1] != 217) return 0;
    if (out_off) *out_off = off;
    if (out_size) *out_size = size;
    return 1;
}

/* Reject non-baseline, non-YUV420, and non-dashboard JPEGs before handing off to D13x VE. */
static int baseline_ok(unsigned off,unsigned n,unsigned w,unsigned height) {
    uint8_t h[19];
    for (unsigned i=2,steps=0; i+4<=n && steps<32; ++steps) {
        unsigned chunk = (n - i < sizeof h) ? (n - i) : (unsigned)sizeof h;
        if (trfs_pread(off+i,h,chunk)!=(int32_t)chunk || h[0]!=255) return 0;
        unsigned len=h[2]*256u+h[3];
        if (len<2 || i+2+len>n-2) return 0;
        if (h[1]==192) return chunk>=19u && len==17 && h[4]==8 && (h[5]*256u+h[6])==height &&
            (h[7]*256u+h[8])==w && h[9]==3 &&
            h[11]==0x22u && h[14]==0x11u && h[17]==0x11u;
        if (h[1]==218 || (h[1]>=193 && h[1]<=207 && h[1]!=196)) return 0;
        i+=2+len;
    }
    return 0;
}
static __attribute__((noinline)) int theme_load_path_ex(const char *path, uint32_t pkg_off, uint32_t pkg_size, uint8_t is_builtin) {
    int err = TLOAD_ERR_NO_FILE;
    int32_t fd = n3_posix_open(path, N3_O_RDONLY, 0);
    if (fd < 0) goto fail_close;

    if(!theme_storage()){n3_posix_close(fd);g_theme.last_err=TLOAD_ERR_SHORT;return TLOAD_ERR_SHORT;}
    if (pkg_off && n3_posix_lseek(fd, (int32_t)pkg_off, 0) != (int32_t)pkg_off) {
        (void)n3_posix_close(fd);
        g_theme.last_err = TLOAD_ERR_SHORT;
        return TLOAD_ERR_SHORT;
    }
    uint32_t got = 0u;
    while (got < THEME_BYTES) {
        int32_t n = n3_posix_read(fd, g_theme.raw + got, THEME_BYTES - got);
        if (n <= 0) break;
        got += (uint32_t)n;
    }
    (void)n3_posix_close(fd);

    err = got == THEME_BYTES ? theme_validate_bin(g_theme.raw, got) : TLOAD_ERR_SHORT;
    if (err != TLOAD_OK) goto fail_close;

    if (!theme_romfs_open_at(path, pkg_off, pkg_size)) {
        err = TLOAD_ERR_MOUNT;
        goto fail_clear;
    }

    const ThemeHeader *h = theme_hdr();
    uint32_t off, size;
    static char bg[] = "bg/000.jpg";
    g_theme.bg_yuv420_ok = 1u;
    if (h->bg_mode == TBG_ANIM_ROI) {
        if (!theme_jpg_ok("bg/base.jpg", N3_THEME_MAX_STATIC_BG_B, &off, &size)) goto invalid;
        g_theme.bg_yuv420_ok = (uint8_t)baseline_ok(off, size, 480u, 272u);
    }
    uint32_t frames = h->bg_mode == TBG_SOLID ? 0u : h->bg_mode == TBG_STATIC_FULL ? 1u : h->bg_frame_count;
    unsigned tw=h->bg_roi_w,th=h->bg_roi_h;
    /* OS3.1: Stock lv_image_cache is 1 MiB (0x100000 at 0x401b7852). Doubled VE ROI reuse pool:
     * up to 60 frames, 16px-aligned SOF0 JFIF, <= 196,608 px (~384-576 KiB) for 0-decode 60 FPS! */
    reuse_tiles=h->bg_mode==TBG_ANIM_ROI && frames<=60 && tw && th &&
        tw<=480 && th<=272 && !((tw|th)&15u) && tw*th*frames<=196608u;
    for (uint32_t i = 0; i < frames; ++i) {
        theme_digits(bg+3, i);
        uint32_t lim = (h->bg_mode == TBG_STATIC_FULL) ? N3_THEME_MAX_STATIC_BG_B : N3_THEME_MAX_ANIM_FRAME_B;
        if (!theme_jpg_ok(bg, lim, &off, &size)) goto invalid;
        int bok = baseline_ok(off, size, h->bg_mode == TBG_ANIM_ROI ? tw : 480u, h->bg_mode == TBG_ANIM_ROI ? th : 272u);
        if (h->bg_mode == TBG_STATIC_FULL) g_theme.bg_yuv420_ok = (uint8_t)bok;
        else if (!bok) goto invalid;
        if(reuse_tiles) {
#ifdef AMM_PORT
            if(!am_take(4)){reuse_tiles=0;continue;}
            uint8_t *prefix=(uint8_t*)amc->prefix;
#else
            uint8_t prefix[192];
#endif
            reuse_tiles=size>=192u && trfs_pread(off,prefix,192u)==192u &&
                tile_matches(prefix,192u,tw,th);
#ifdef AMM_PORT
            am_done(4);
#endif
        }
    }
    const ThemeWidgetDesc *w=theme_widgets();
    unsigned digits=0;
    for (unsigned i=0;i<h->widget_count;i++,w++) {
        unsigned count=0;
        if (w->type==TWIDGET_ICON) count=1;
        if (w->type==TWIDGET_FRAME_GAUGE) count=w->asset_count;
        if (w->type==TWIDGET_DIGITS) {
            count=(w->flags & TWFLAG_SUFFIX_ASSET)?12:11;
            digits+=w->asset_count+!!(w->flags & TWFLAG_SUFFIX_ASSET)+!!(w->flags & TWFLAG_SHOW_SIGN);
            if (digits>N3_THEME_MAX_DIGITS_POOL) goto invalid;
        }
        for (unsigned j=0;j<count;j++) if (!theme_icon_ok(w->asset_base+j)) goto invalid;
    }
    const ThemeRuleDesc *rule=theme_rules();
    for (unsigned i=0;i<h->rule_count;i++,rule++)
        if (rule->action==TACT_SET_ASSET && !theme_icon_ok((uint32_t)rule->param)) goto invalid;
    /* V20: Optional custom boot animation (100% backward compatible with old .nbtheme).
     * Any missing/corrupt boot frame gracefully disables custom boot without failing the theme! */
    g_theme.boot_frames = 0u;
    g_theme.boot_fps = 0u;
    uint8_t bf = theme_boot_frame_count(h->flags, h->reserved0);
    if (bf > 0u) {
        static char bpath[] = "boot/000.jpg";
        int boot_ok = 1;
        for (uint32_t i = 0; i < bf; i++) {
            theme_digits(bpath+5, i);
            if (!theme_jpg_ok(bpath,N3_THEME_MAX_ANIM_FRAME_B,&off,&size)||!baseline_ok(off,size,480,272)) { boot_ok = 0; break; }
        }
        if (boot_ok) {
            g_theme.boot_frames = bf;
            g_theme.boot_fps = theme_boot_fps_val(h->reserved0);
        }
    }
    g_theme.mounted = 1u;
    g_theme.valid = 1u;
    g_theme.enabled = 1u;
    g_theme.is_builtin = is_builtin;
    g_theme.last_err = TLOAD_OK;
    g_theme.generation++;
    return TLOAD_OK;
fail_close:
    theme_romfs_close();
fail_clear:
    g_theme.valid = g_theme.enabled = g_theme.mounted = g_theme.is_builtin = 0u;
    g_theme.last_err = (uint8_t)err;
    return err;
invalid:
    theme_romfs_close();
    theme_disable_to_default();
    return TLOAD_ERR_MOUNT;
}
static int theme_load_path(const char *path) {
    return theme_load_path_ex(path, 0u, 0u, 0u);
}
static __attribute__((noinline)) int theme_load_builtin_mios(void) {
    uint32_t off = 0u, sz = 0u;
    if (!theme_romfs_find_embedded(ASUKA_ROMFS_FILE, 128u, "skin/asuka_os/mios.rfs", &off, &sz)) {
        theme_disable_to_default();
        return TLOAD_ERR_NO_FILE;
    }
    return theme_load_path_ex(ASUKA_ROMFS_FILE, off, sz, 1u);
}
/* A keeps V22 filenames. Independent rollback per slot. */
static unsigned theme_slot;
static const char *const slot_files[3][2]={
    {N3_THEME_FILE,"/data/themes/previous.rfs"},
    {"/data/themes/b.rfs","/data/themes/b.prev"},
    {"/data/themes/c.rfs","/data/themes/c.prev"}
};
#define SLOT_FILE slot_files[theme_slot][0]
#define THEME_BACKUP slot_files[theme_slot][1]
static int using_backup;
static void theme_restore_on_boot(void) {
    using_backup = 0;
    if (theme_load_path(SLOT_FILE) != TLOAD_OK &&
        theme_load_path(THEME_BACKUP) == TLOAD_OK) using_backup = 1;
}
#endif

#endif /* N3_THEME_LOADER_H */

