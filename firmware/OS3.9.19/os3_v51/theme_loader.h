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

typedef struct {
    uint8_t  raw[sizeof(ThemeHeader)+N3_THEME_MAX_WIDGETS*sizeof(ThemeWidgetDesc)+N3_THEME_MAX_RULES*sizeof(ThemeRuleDesc)]; /* omit padding to ROMFS */
    uint8_t  valid;                       /* 1 when raw[] passed full validation */
    uint8_t  mounted;                     /* 1 when /data/themes/active.rfs is mounted on 'U:' */
    uint8_t  enabled;                     /* 1 when custom theme should render on Home */
    uint8_t  last_err;                    /* ThemeLoadError */
    uint8_t  boot_frames;                 /* V20: validated custom boot animation frames (0 = built-in) */
    uint8_t  boot_fps;                    /* V20: validated custom boot animation FPS (15/20/24/30) */
    uint32_t generation;                  /* Incremented on every load/live-layout swap */
} ThemeStore;

static ThemeStore g_theme;
static int reuse_tiles;
/* Restrict cache retention to small, aligned baseline JFIF tiles. Look for
 * the first SOF in a bounded prefix. Unknown encoders keep eager eviction. */
static int tile_matches(const uint8_t *b,unsigned n,unsigned w,unsigned h) {
    for(unsigned i=2;i+10<=n;){
        if(b[i]!=255) return 0;
        unsigned marker=b[i+1],len=b[i+2]*256u+b[i+3];
        if(marker==192) return len==17 && b[i+4]==8 && b[i+5]*256u+b[i+6]==h &&
            b[i+7]*256u+b[i+8]==w && b[i+9]==3;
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
    if (h->widget_count > N3_THEME_MAX_WIDGETS) return TLOAD_ERR_BOUNDS;
    if (h->rule_count > N3_THEME_MAX_RULES) return TLOAD_ERR_BOUNDS;
    if (h->palette_count > 7u) return TLOAD_ERR_BOUNDS;
    if (h->bg_mode > TBG_ANIM_ROI) return TLOAD_ERR_BOUNDS;
    if (h->bg_fps == 0u || h->bg_fps > 60u) return TLOAD_ERR_BOUNDS;
    if (h->bg_frame_count > N3_THEME_MAX_BG_FRAMES) return TLOAD_ERR_BOUNDS;
    if ((h->bg_mode == TBG_ANIM_FULL || h->bg_mode == TBG_ANIM_ROI) && h->bg_frame_count == 0u) {
        return TLOAD_ERR_BOUNDS;
    }

    uint32_t payload_len = (uint32_t)h->widget_count * sizeof(ThemeWidgetDesc) +
                           (uint32_t)h->rule_count * sizeof(ThemeRuleDesc);
    if (sizeof(ThemeHeader) + payload_len > len ||
        sizeof(ThemeHeader) + payload_len > N3_THEME_MAX_BIN_BYTES) {
        return TLOAD_ERR_SHORT;
    }

    uint32_t calc = theme_crc32(buf + sizeof(ThemeHeader), payload_len);
    if (calc != h->payload_crc32) return TLOAD_ERR_CRC;

    const ThemeWidgetDesc *ws = (const ThemeWidgetDesc *)(const void *)(buf + sizeof(ThemeHeader));
    for (uint32_t i = 0; i < h->widget_count; i++) {
        if (ws[i].type > TWIDGET_BOX) return TLOAD_ERR_BOUNDS;
        if (ws[i].prop_id >= TPROP_COUNT) return TLOAD_ERR_BOUNDS;
        if (ws[i].color_idx != 0xFFu && ws[i].color_idx >= 7u) return TLOAD_ERR_BOUNDS;
        if (ws[i].type == TWIDGET_DIGITS && (ws[i].asset_count == 0u || ws[i].asset_count > 4u)) {
            return TLOAD_ERR_BOUNDS;
        }
        if (ws[i].type == TWIDGET_FRAME_GAUGE && ws[i].asset_count == 0u) {
            return TLOAD_ERR_BOUNDS;
        }
    }
    const ThemeRuleDesc *rs = (const ThemeRuleDesc *)(const void *)(
        buf + sizeof(ThemeHeader) + (uint32_t)h->widget_count * sizeof(ThemeWidgetDesc));
    for (uint32_t i = 0; i < h->rule_count; i++) {
        if (rs[i].widget_idx >= h->widget_count) return TLOAD_ERR_BOUNDS;
        if (rs[i].prop_id >= TPROP_COUNT) return TLOAD_ERR_BOUNDS;
        if (rs[i].op > TOP_BIT) return TLOAD_ERR_BOUNDS;
        if (rs[i].action > TACT_PULSE_OPA) return TLOAD_ERR_BOUNDS;
        if (rs[i].action == TACT_SET_COLOR && ((uint16_t)rs[i].param >= 7u)) {
            return TLOAD_ERR_BOUNDS;
        }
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
    reuse_tiles=0;
    for (uint32_t i = 0; i < len && i < sizeof g_theme.raw; i++) {
        g_theme.raw[i] = buf[i];
    }
    g_theme.valid = 1u;
    g_theme.enabled = 1u;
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
    g_theme.generation++;
}

#ifndef N3_THEME_HOST_TEST
/* Load & mount /data/themes/active.rfs on boot or after wireless hot-upload commit. */
static int theme_icon_ok(unsigned id) {
    if (id>N3_THEME_MAX_ASSETS) return 0;
    static char icon[]="a/000.png";
    icon[2]='0'+id/100; icon[3]='0'+id/10%10; icon[4]='0'+id%10;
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

/* Reject non-baseline and non-dashboard boot images before handing off to LVGL. */
static int baseline_ok(unsigned off,unsigned n,unsigned w,unsigned height) {
    uint8_t h[10];
    for (unsigned i=2,steps=0; i+sizeof h<=n && steps<32; ++steps) {
        if (trfs_pread(off+i,h,sizeof h)!=sizeof h || h[0]!=255) return 0;
        unsigned len=h[2]*256u+h[3];
        if (len<2 || i+2+len>n-2) return 0;
        if (h[1]==192) return len==17 && h[4]==8 && (h[5]*256u+h[6])==height &&
            (h[7]*256u+h[8])==w && h[9]==3;
        if (h[1]==218 || (h[1]>=193 && h[1]<=207 && h[1]!=196)) return 0;
        i+=2+len;
    }
    return 0;
}
static int theme_load_path(const char *path) {
    int32_t fd = n3_posix_open(path, N3_O_RDONLY, 0);
    if (fd < 0) {
        theme_romfs_close();
        g_theme.valid = 0u;
        g_theme.enabled = 0u;
        g_theme.mounted = 0u;
        g_theme.last_err = TLOAD_ERR_NO_FILE;
        return TLOAD_ERR_NO_FILE;
    }

    uint32_t got = 0u;
    while (got < sizeof g_theme.raw) {
        int32_t n = n3_posix_read(fd, g_theme.raw + got, sizeof g_theme.raw - got);
        if (n <= 0) break;
        got += (uint32_t)n;
    }
    (void)n3_posix_close(fd);

    int err = got == sizeof g_theme.raw ? theme_validate_bin(g_theme.raw, got) : TLOAD_ERR_SHORT;
    if (err != TLOAD_OK) {
        theme_romfs_close();
        g_theme.valid = 0u;
        g_theme.enabled = 0u;
        g_theme.mounted = 0u;
        g_theme.last_err = (uint8_t)err;
        return err;
    }

    if (!theme_romfs_open(path)) {
        g_theme.valid = 0u;
        g_theme.enabled = 0u;
        g_theme.mounted = 0u;
        g_theme.last_err = TLOAD_ERR_MOUNT;
        return TLOAD_ERR_MOUNT;
    }

    const ThemeHeader *h = theme_hdr();
    uint32_t off, size;
    static char bg[] = "bg/000.jpg";
    if (h->bg_mode == TBG_ANIM_ROI && !theme_jpg_ok("bg/base.jpg", N3_THEME_MAX_STATIC_BG_B, 0, 0)) goto invalid;
    uint32_t frames = h->bg_mode == TBG_SOLID ? 0u : h->bg_mode == TBG_STATIC_FULL ? 1u : h->bg_frame_count;
    unsigned tw=h->bg_roi_w,th=h->bg_roi_h;
    /* OS3.1: Stock lv_image_cache is 1 MiB (0x100000 at 0x401b7852). Doubled VE ROI reuse pool:
     * up to 60 frames, 16px-aligned SOF0 JFIF, <= 196,608 px (~384-576 KiB) for 0-decode 60 FPS! */
    reuse_tiles=h->bg_mode==TBG_ANIM_ROI && frames<=60 && tw && th &&
        tw<=480 && th<=272 && !((tw|th)&15u) && tw*th*frames<=196608u;
    for (uint32_t i = 0; i < frames; ++i) {
        bg[3]='0'+i/100; bg[4]='0'+i/10%10; bg[5]='0'+i%10;
        uint32_t lim = (h->bg_mode == TBG_STATIC_FULL) ? N3_THEME_MAX_STATIC_BG_B : N3_THEME_MAX_ANIM_FRAME_B;
        if (!theme_jpg_ok(bg, lim, &off, &size)) goto invalid;
        if(h->bg_mode==TBG_ANIM_FULL&&!baseline_ok(off,size,480,272))goto invalid;
        if(h->bg_mode==TBG_ANIM_ROI&&!baseline_ok(off,size,tw,th))goto invalid;
        if(reuse_tiles) {
            uint8_t prefix[192];
            reuse_tiles=size>=sizeof prefix && trfs_pread(off,prefix,sizeof prefix)==sizeof prefix &&
                tile_matches(prefix,sizeof prefix,tw,th);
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
            bpath[5] = (char)('0' + i / 100u);
            bpath[6] = (char)('0' + (i / 10u) % 10u);
            bpath[7] = (char)('0' + i % 10u);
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
    g_theme.last_err = TLOAD_OK;
    g_theme.generation++;
    return TLOAD_OK;
invalid:
    theme_romfs_close();
    theme_disable_to_default();
    return TLOAD_ERR_MOUNT;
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

