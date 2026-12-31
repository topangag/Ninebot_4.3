/*
 * Dedicated LVGL v9.1 Read-Only ROMFS Driver on Drive Letter 'U' (Milestone 3)
 *
 * Why a dedicated 'U:' driver instead of stock n3_lv_fs_romfs_mount (0x401C4310)?
 *   1. Stock 1945 ROMFS table (0x404A3D4C) has ONLY 2 slots:
 *        slot 0 = /data/romfs/default.rfs (stock)
 *        slot 1 = /data/asuka/asuka_os26.rfs ("asuka")
 *      Mounting a 3rd volume on 'R:' returns -19 (-ENODEV)!
 *   2. Registering drive 'U:' via verified lv_fs_drv_init (0x401C987A) and
 *      lv_fs_drv_register (0x401C9884) lets "R:asuka/..." and "U:..." coexist 100%
 *      simultaneously with zero slot contention.
 *   3. Atomic wireless hot-reload simply closes our single fd, renames staging.tmp ->
 *      active.rfs, and reopens active.rfs — zero risk to stock ROMFS or recovery.
 *   4. Uses ONLY verified POSIX symbols (open/read/lseek/close) intercepted by both
 *      real 1945 DFS and QEMU emulator/guest_assets.py.
 */
#ifndef N3_THEME_ROMFS_DRV_H
#define N3_THEME_ROMFS_DRV_H

#include <stdint.h>
#include "theme_format.h"

#ifndef N3_THEME_HOST_TEST

/* Verified stock TFT 1945 POSIX file symbols (1945_symbols_dump.txt) */
typedef int32_t (*n3_posix_open_fn)(const char *path, int32_t flags, int32_t mode);
typedef int32_t (*n3_posix_read_fn)(int32_t fd, void *buf, uint32_t len);
typedef int32_t (*n3_posix_write_fn)(int32_t fd, const void *buf, uint32_t len);
typedef int32_t (*n3_posix_lseek_fn)(int32_t fd, int32_t offset, int32_t whence);
typedef int32_t (*n3_posix_close_fn)(int32_t fd);
typedef int32_t (*n3_posix_fsync_fn)(int32_t fd);
typedef int32_t (*n3_posix_rename_fn)(const char *oldpath, const char *newpath);
typedef int32_t (*n3_posix_unlink_fn)(const char *path);
typedef int32_t (*n3_posix_mkdir_fn)(const char *path, uint32_t mode);

static __attribute__((noinline)) int32_t aos_posix_open(const char *p, int32_t f, int32_t m) { return ((n3_posix_open_fn)0x40146ADAu)(p, f, m); }
static __attribute__((noinline)) int32_t aos_posix_close(int32_t fd) { return ((n3_posix_close_fn)0x40146B42u)(fd); }
static __attribute__((noinline)) int32_t aos_posix_read(int32_t fd, void *b, uint32_t n) { return ((n3_posix_read_fn)0x40146B82u)(fd, b, n); }
static __attribute__((noinline)) int32_t aos_posix_write(int32_t fd, const void *b, uint32_t n) { return ((n3_posix_write_fn)0x40146BC8u)(fd, b, n); }
static __attribute__((noinline)) int32_t aos_posix_lseek(int32_t fd, int32_t o, int32_t w) { return ((n3_posix_lseek_fn)0x40146C0Eu)(fd, o, w); }
#define n3_posix_open   aos_posix_open
#define n3_posix_close  aos_posix_close
#define n3_posix_read   aos_posix_read
#define n3_posix_write  aos_posix_write
#define n3_posix_lseek  aos_posix_lseek
static __attribute__((noinline)) int32_t n3_posix_rename(const char *a,const char *b){return ((n3_posix_rename_fn)0x40146C80u)(a,b);}
static __attribute__((noinline)) int32_t n3_posix_unlink(const char *p){return ((n3_posix_unlink_fn)0x40146C9Cu)(p);}
static __attribute__((noinline)) int32_t n3_posix_fsync(int32_t fd){return ((n3_posix_fsync_fn)0x40146D20u)(fd);}
static __attribute__((noinline)) int32_t n3_posix_mkdir(const char *p,uint32_t m){return ((n3_posix_mkdir_fn)0x40146E24u)(p,m);}

/* Verified stock TFT 1945 DFS open flags (from mkdir 0x40146E24 -> 0x200200) */
#define N3_O_RDONLY     0x0000
#define N3_O_WRONLY     0x0001
#define N3_O_RDWR       0x0002
#define N3_O_CREAT      0x0200
#define N3_O_TRUNC      0x0400

/* Verified stock TFT 1945 LVGL v9.1 lv_fs_drv_t layout (0x401C425A..0x401C42CA) */
typedef struct n3_lv_fs_drv {
    char     letter;
    uint8_t  _pad[3];
    uint32_t cache_size;
    uint8_t  (*ready_cb)(struct n3_lv_fs_drv *drv);
    void    *(*open_cb)(struct n3_lv_fs_drv *drv, const char *path, uint32_t mode);
    uint8_t  (*close_cb)(struct n3_lv_fs_drv *drv, void *file_p);
    uint8_t  (*read_cb)(struct n3_lv_fs_drv *drv, void *file_p, void *buf, uint32_t btr, uint32_t *br);
    uint8_t  (*write_cb)(struct n3_lv_fs_drv *drv, void *file_p, const void *buf, uint32_t btw, uint32_t *bw);
    uint8_t  (*seek_cb)(struct n3_lv_fs_drv *drv, void *file_p, uint32_t pos, uint32_t whence);
    uint8_t  (*tell_cb)(struct n3_lv_fs_drv *drv, void *file_p, uint32_t *pos_p);
    void    *(*dir_open_cb)(struct n3_lv_fs_drv *drv, const char *path);
    uint8_t  (*dir_read_cb)(struct n3_lv_fs_drv *drv, void *rddir_p, char *fn, uint32_t fn_len);
    uint8_t  (*dir_close_cb)(struct n3_lv_fs_drv *drv, void *rddir_p);
    void    *user_data;
} n3_lv_fs_drv_t;

typedef void (*n3_lv_fs_drv_init_fn)(n3_lv_fs_drv_t *drv);
typedef void (*n3_lv_fs_drv_register_fn)(n3_lv_fs_drv_t *drv);
#define n3_lv_fs_drv_init     ((n3_lv_fs_drv_init_fn)0x401C987Au)
#define n3_lv_fs_drv_register ((n3_lv_fs_drv_register_fn)0x401C9884u)

#define N3_LV_FS_RES_OK        0u
#define N3_LV_FS_RES_FS_ERR    2u
#define N3_LV_FS_RES_NOT_EX    3u
#define N3_LV_FS_RES_INV_PARAM 11u

typedef struct {
    uint8_t  in_use;
    uint32_t data_off; /* absolute byte offset in active.rfs */
    uint32_t size;
    uint32_t pos;
} ThemeRfsHandle;

typedef struct {
    int32_t        fd;
    uint32_t       base_off;     /* N3_THEME_ROMFS_OFFSET (4096) */
    uint32_t       romfs_size;   /* size field from -rom1fs- header */
    uint32_t       root_off;     /* relative offset of first root entry */
    uint8_t        registered;
    n3_lv_fs_drv_t drv;
    ThemeRfsHandle handles[4];
} ThemeRfsState;

/* V105: Offload g_trfs into BootHeapBlock (0 B static .data/.bss); fd_open tracks live fd. */
#ifdef ASUKA_RT_HEAP
#define g_trfs_p ((ThemeRfsState *)g_rt[RT_trfs])
#define g_trfs (*g_trfs_p)
#else
static ThemeRfsState g_trfs;
#endif
static uint8_t g_trfs_open;
static const uint8_t *g_hd_mem_ptr;
static uint32_t g_hd_mem_len;
static void trfs_set_hd_mem(const uint8_t *ptr, uint32_t len) { g_hd_mem_ptr = ptr; g_hd_mem_len = len; }

static __attribute__((noinline)) uint32_t trfs_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  | (uint32_t)p[3];
}

static uint32_t trfs_cursor = ~0u;
static uint8_t *trfs_rbuf;
static uint32_t trfs_rbuf_off, trfs_rbuf_len;
#define TRFS_RBUF_BYTES 512u
static int trfs_pread_raw(uint32_t abs_off, void *buf, uint32_t len) {
    if (!g_trfs_open) return -1;
    if (trfs_cursor != abs_off &&
        n3_posix_lseek(g_trfs.fd, (int32_t)abs_off, 0) != (int32_t)abs_off) {
        trfs_cursor = ~0u;
        return -1;
    }
    uint8_t *dst = (uint8_t *)buf;
    uint32_t got = 0u;
    while (got < len) {
        int32_t n = n3_posix_read(g_trfs.fd, dst + got, len - got);
        if (n <= 0) break;
        got += (uint32_t)n;
    }
    trfs_cursor = got == len ? abs_off + got : ~0u;
    return (int)got;
}
/* V105: 512-byte read-ahead cache (allocated with trfs_index_buf, 0 B static BSS)
 * eliminates tiny SPI Flash syscalls during theme mount and 60 FPS asset reads. */
static __attribute__((noinline)) int trfs_pread(uint32_t abs_off, void *buf, uint32_t len) {
    if (!g_trfs_open) return -1;
    if (!len) return 0;
    if (trfs_rbuf && len <= TRFS_RBUF_BYTES) {
        uint32_t off = abs_off - trfs_rbuf_off;
        if (!trfs_rbuf_len || abs_off < trfs_rbuf_off || off > trfs_rbuf_len || len > trfs_rbuf_len - off) {
            uint32_t lim = g_trfs.romfs_size ? (g_trfs.base_off + g_trfs.romfs_size) : 0u;
            uint32_t want = (lim > abs_off && lim - abs_off < TRFS_RBUF_BYTES) ? (lim - abs_off) : TRFS_RBUF_BYTES;
            if (want < len) want = len;
            int got = trfs_pread_raw(abs_off, trfs_rbuf, want);
            if (got <= 0) { trfs_rbuf_len = 0u; return got; }
            trfs_rbuf_off = abs_off;
            trfs_rbuf_len = (uint32_t)got;
            off = 0u;
        }
        uint32_t take = trfs_rbuf_len - off;
        if (take > len) take = len;
        uint8_t *d = (uint8_t *)buf;
        for (uint32_t i = 0u; i < take; i++) d[i] = trfs_rbuf[off + i];
        return (int)take;
    }
    return trfs_pread_raw(abs_off, buf, len);
}

static int trfs_name_eq(const char *a, uint32_t a_len, const char *b) {
    for (uint32_t i = 0; i < a_len; i++) {
        if (b[i] == '\0' || a[i] != b[i]) return 0;
    }
    return b[a_len] == '\0';
}

/* Walk Linux -rom1fs- tree to locate a file path like "bg/000.jpg" or "a/001.png". */
/* One directory walk per icon set or animation, not one per rendered digit. */
/* The active descriptor is read-only. Reuse validated offsets until close. */
#include "theme_index.h"
_Static_assert(N3_THEME_MAX_PKG_BYTES<=2097152u && N3_THEME_MAX_ICON_B==16384u,"ROMFS index limits");
#if defined(THEME_HOST_TEST) || defined(ASUKA_OS3_HOST_TEST)
static uint32_t icon_node[N3_THEME_MAX_ASSETS+1], frame_node[N3_THEME_MAX_BG_FRAMES+N3_THEME_MAX_BOOT_FRAMES];
static uint8_t trfs_host_rbuf[TRFS_RBUF_BYTES];
static void trfs_index_alloc(void) { trfs_rbuf = trfs_host_rbuf; trfs_rbuf_len = 0u; }
static void trfs_index_free(void) { trfs_rbuf = NULL; trfs_rbuf_len = 0u; }
#else
#define TRFS_ICON_CNT  (N3_THEME_MAX_ASSETS+1u)
#define TRFS_FRAME_CNT (N3_THEME_MAX_BG_FRAMES+N3_THEME_MAX_BOOT_FRAMES)
static uint32_t *trfs_index_buf;
#define icon_node  (trfs_index_buf)
#define frame_node (trfs_index_buf + TRFS_ICON_CNT)
static void trfs_index_alloc(void) {
    if (!trfs_index_buf) {
        trfs_index_buf = (uint32_t *)(uintptr_t)PP_MALLOC((TRFS_ICON_CNT + TRFS_FRAME_CNT) * 4u + TRFS_RBUF_BYTES);
    }
    if (trfs_index_buf) {
        fx_zero(trfs_index_buf, (TRFS_ICON_CNT + TRFS_FRAME_CNT) * 4u);
        trfs_rbuf = (uint8_t *)(trfs_index_buf + TRFS_ICON_CNT + TRFS_FRAME_CNT);
        trfs_rbuf_len = 0u;
    }
}
static void trfs_index_free(void) {
    trfs_rbuf = NULL;
    trfs_rbuf_len = 0u;
    if (trfs_index_buf) {
        PP_FREE((uint32_t)(uintptr_t)trfs_index_buf);
        trfs_index_buf = NULL;
    }
}
#endif
static uint32_t *trfs_node(const char *name,int icons,int boot) {
#if !defined(THEME_HOST_TEST) && !defined(ASUKA_OS3_HOST_TEST)
    if (!trfs_index_buf) return NULL;
#endif
    unsigned id=0;
    for(int i=0;i<3;i++){
        if(name[i]<'0'||name[i]>'9') return NULL;
        id=id*10u+(unsigned)(name[i]-'0');
    }
    if (icons && id<=N3_THEME_MAX_ASSETS && trfs_name_eq(".png",4,name+3)) return &icon_node[id];
    if (boot) return id<N3_THEME_MAX_BOOT_FRAMES && trfs_name_eq(".jpg",4,name+3) ? &frame_node[N3_THEME_MAX_BG_FRAMES+id] : NULL;
    if (!icons && id<N3_THEME_MAX_BG_FRAMES && trfs_name_eq(".jpg",4,name+3)) return &frame_node[id];
    return NULL;
}
static int trfs_lookup(const char *path, uint32_t *out_abs_off, uint32_t *out_size) {
    ThemeRfsState *tr = &g_trfs;
    if (!g_trfs_open || !tr->romfs_size || !path) return 0;
    while (*path == '/') path++;
    if (*path == '\0') return 0;

    int icons=path[0]=='a' && path[1]=='/';
    int frames=path[0]=='b' && path[1]=='g' && path[2]=='/';
    int boot=path[0]=='b' && path[1]=='o' && path[2]=='o' && path[3]=='t' && path[4]=='/';
    frames |= boot;
    int prefix=icons?2:boot?5:3;
    uint32_t *slot=(icons||frames)?trfs_node(path+prefix,icons,boot):NULL;
    if(slot && theme_index_bytes(*slot)){
        *out_abs_off=tr->base_off+theme_index_off(*slot)+32u;
        *out_size=theme_index_bytes(*slot);
        return 1;
    }
    uint32_t dir_off = tr->root_off;
    if (slot && *slot) {
        dir_off=theme_index_off(*slot);
        path+=prefix;
    }
    uint8_t hdr[48]; /* 16-byte romfs entry header + up to 32-byte name */

    while (*path != '\0') {
        const char *seg = path;
        uint32_t seg_len = 0u;
        while (seg[seg_len] != '\0' && seg[seg_len] != '/') seg_len++;
        const char *next_path = seg + seg_len;
        while (*next_path == '/') next_path++;
        int is_last = (*next_path == '\0');

        uint32_t cur = dir_off;
        int found = 0;
        int scan = slot && is_last && !*slot;
        uint32_t guard = 0u;

        while (cur != 0u && cur < tr->romfs_size && guard++ < 1024u) {
            int nr = trfs_pread(tr->base_off + cur, hdr, sizeof(hdr));
            if (nr < 32 || (cur & 15u)) return 0;
            hdr[nr-1] = 0;
            uint32_t next_word = trfs_be32(hdr + 0);
            uint32_t spec      = trfs_be32(hdr + 4);
            uint32_t size      = trfs_be32(hdr + 8);
            uint32_t ftype     = next_word & 0x7u;
            uint32_t next_off  = next_word & ~0xFu;

            /* Name starts at +16, NUL-terminated and 16-byte aligned */
            hdr[sizeof(hdr) - 1u] = '\0';
            const char *ename = (const char *)(hdr + 16);
            uint32_t nlen = 0u;
            while (nlen < 31u && ename[nlen] != '\0') nlen++;
            uint32_t name_padded = (nlen + 1u + 15u) & ~15u;

            if (slot && is_last && ftype==2u) {
                uint32_t *cached=trfs_node(ename,icons,boot);
                if (cached) {
                    *cached=theme_index_pack(cur,size,tr->romfs_size,icons);
                }
            }
            if (scan) {
                cur=next_off;
                continue;
            }
            if (trfs_name_eq(seg, seg_len, ename)) {
                if (is_last) {
                    if (ftype != 2u) return 0; /* must be regular file (type=2) */
                    if (cur + 16u + name_padded > tr->romfs_size ||
                        size > tr->romfs_size - cur - 16u - name_padded) return 0;
                    *out_abs_off = tr->base_off + cur + 16u + name_padded;
                    *out_size = size;
                    return 1;
                } else {
                    if (ftype != 1u) return 0; /* must be directory (type=1) */
                    dir_off = spec;
                    if (slot && *slot) dir_off=theme_index_off(*slot);
                    found = 1;
                    break;
                }
            }
            cur = next_off;
        }
        if (scan && *slot) {
            dir_off=theme_index_off(*slot);
            continue;
        }
        if (!found) return 0;
        path = next_path;
    }
    return 0;
}

static uint8_t trfs_ready_cb(n3_lv_fs_drv_t *drv) {
    (void)drv;
    return ((g_trfs_open && g_trfs.romfs_size > 0u) || (g_hd_mem_ptr && g_hd_mem_len)) ? 1u : 0u;
}

static void *trfs_open_cb(n3_lv_fs_drv_t *drv, const char *path, uint32_t mode) {
    (void)drv; (void)mode;
    uint32_t abs_off = 0u, sz = 0u;
    const char *p = path;
    if (p) { while (*p == '/') p++; }
    if (p && g_hd_mem_ptr && g_hd_mem_len && p[0] == '_' && p[1] == '_') {
        abs_off = 0xFFFFFFFFu;
        sz = g_hd_mem_len;
    } else if (!trfs_lookup(path, &abs_off, &sz)) {
        return (void *)0;
    }
    for (int i = 0; i < 4; i++) {
        if (!g_trfs.handles[i].in_use) {
            g_trfs.handles[i].in_use   = 1u;
            g_trfs.handles[i].data_off = abs_off;
            g_trfs.handles[i].size     = sz;
            g_trfs.handles[i].pos      = 0u;
            return &g_trfs.handles[i];
        }
    }
    return (void *)0;
}

static uint8_t trfs_close_cb(n3_lv_fs_drv_t *drv, void *file_p) {
    (void)drv;
    ThemeRfsHandle *h = (ThemeRfsHandle *)file_p;
    if (h) h->in_use = 0u;
    return N3_LV_FS_RES_OK;
}

static uint8_t trfs_read_cb(n3_lv_fs_drv_t *drv, void *file_p, void *buf, uint32_t btr, uint32_t *br) {
    (void)drv;
    ThemeRfsHandle *h = (ThemeRfsHandle *)file_p;
    if (!h || !h->in_use) goto err;
    if (h->pos >= h->size) { if (br) *br = 0u; return N3_LV_FS_RES_OK; }
    uint32_t rem = h->size - h->pos;
    uint32_t want = (btr < rem) ? btr : rem;
    if (h->data_off == 0xFFFFFFFFu) {
        if (!g_hd_mem_ptr) goto err;
        uint8_t *dst = (uint8_t *)buf;
        for (uint32_t i = 0u; i < want; i++) dst[i] = g_hd_mem_ptr[h->pos + i];
    } else {
        int got = trfs_pread(h->data_off + h->pos, buf, want);
        if (got >= 0 && (uint32_t)got < want) {
            trfs_cursor = ~0u;
            trfs_rbuf_len = 0u;
            got = trfs_pread(h->data_off + h->pos, buf, want);
        }
        if (got != (int)want) goto err;
    }
    h->pos += want;
    if (br) *br = want;
    return N3_LV_FS_RES_OK;
err:
    if (br) *br = 0u;
    return N3_LV_FS_RES_FS_ERR;
}

static uint8_t trfs_seek_cb(n3_lv_fs_drv_t *drv, void *file_p, uint32_t pos, uint32_t whence) {
    (void)drv;
    ThemeRfsHandle *h = (ThemeRfsHandle *)file_p;
    if (!h || !h->in_use) return N3_LV_FS_RES_FS_ERR;
    int32_t target = 0;
    if (whence == 0u)      target = (int32_t)pos;
    else if (whence == 1u) target = (int32_t)h->pos + (int32_t)pos;
    else if (whence == 2u) target = (int32_t)h->size + (int32_t)pos;
    else return N3_LV_FS_RES_INV_PARAM;
    if (target < 0) target = 0;
    if ((uint32_t)target > h->size) target = (int32_t)h->size;
    h->pos = (uint32_t)target;
    return N3_LV_FS_RES_OK;
}

static uint8_t trfs_tell_cb(n3_lv_fs_drv_t *drv, void *file_p, uint32_t *pos_p) {
    (void)drv;
    ThemeRfsHandle *h = (ThemeRfsHandle *)file_p;
    if (!h || !h->in_use) return N3_LV_FS_RES_FS_ERR;
    if (pos_p) *pos_p = h->pos;
    return N3_LV_FS_RES_OK;
}

static void theme_romfs_register_once(void) {
    ThemeRfsState *tr = &g_trfs;
    if (tr->registered) return;
    n3_lv_fs_drv_init(&tr->drv);
    tr->drv.letter   = 'U';
    tr->drv.ready_cb = trfs_ready_cb;
    tr->drv.open_cb  = trfs_open_cb;
    tr->drv.close_cb = trfs_close_cb;
    tr->drv.read_cb  = trfs_read_cb;
    tr->drv.seek_cb  = trfs_seek_cb;
    tr->drv.tell_cb  = trfs_tell_cb;
    n3_lv_fs_drv_register(&tr->drv);
    tr->registered = 1u;
}

static void theme_romfs_close(void) {
#ifdef ASUKA_RT_HEAP
    if(g_trfs_open)lv_image_cache_drop(NULL);
#endif
    ThemeRfsState *tr = &g_trfs;
#if defined(THEME_HOST_TEST) || defined(ASUKA_OS3_HOST_TEST)
    for(unsigned i=0;i<=N3_THEME_MAX_ASSETS;i++) icon_node[i]=0;
    for(unsigned i=0;i<N3_THEME_MAX_BG_FRAMES+N3_THEME_MAX_BOOT_FRAMES;i++) frame_node[i]=0;
#endif
    trfs_index_free();
    trfs_cursor=~0u;
    for (int i = 0; i < 4; i++) tr->handles[i].in_use = 0u;
    if (g_trfs_open) {
        (void)n3_posix_close(tr->fd);
        tr->fd = -1;
        g_trfs_open = 0u;
    }
    tr->romfs_size = 0u;
    tr->root_off   = 0u;
}

/* Validate -rom1fs- superblock on already-open g_trfs.fd at `base_off`. */
static int theme_romfs_mount_at(uint32_t base_off, uint32_t expected_end, uint32_t max_sz) {
    ThemeRfsState *tr = &g_trfs;
    tr->base_off = base_off;
    uint8_t sb[48];
    if (trfs_pread(base_off, sb, sizeof(sb)) < 32) return 0;
    if (trfs_be32(sb) != 0x2D726F6Du || trfs_be32(sb + 4) != 0x3166732Du) return 0;
    uint32_t sz = trfs_be32(sb + 8);
    if (sz < 32u || sz > max_sz) return 0;
    uint32_t want_end = expected_end ? expected_end : (uint32_t)n3_posix_lseek(tr->fd, 0, 2);
    if (want_end != base_off + sz) return 0;
    uint32_t vlen = 0u;
    while (vlen < 31u && sb[16u + vlen] != 0u) vlen++;
    uint32_t root_off = 16u + ((vlen + 1u + 15u) & ~15u);
    if (root_off > sz) return 0;
    trfs_cursor = ~0u;
    tr->romfs_size = sz;
    tr->root_off   = root_off;
    return 1;
}

/* Open & validate -rom1fs- superblock at `pkg_off + 4096` of `path`. Returns 1 on success. */
static __attribute__((noinline)) int theme_romfs_open_at(const char *path, uint32_t pkg_off, uint32_t pkg_size) {
    theme_romfs_register_once();
    theme_romfs_close();
    int32_t fd = n3_posix_open(path, N3_O_RDONLY, 0);
    if (fd < 0) return 0;
    g_trfs.fd = fd;
    g_trfs_open = 1u;
    uint32_t exp_end = pkg_size ? (pkg_off + pkg_size) : 0u;
    if (!theme_romfs_mount_at(pkg_off + N3_THEME_ROMFS_OFFSET, exp_end,
                              N3_THEME_MAX_PKG_BYTES - N3_THEME_ROMFS_OFFSET)) {
        theme_romfs_close();
        return 0;
    }
    trfs_index_alloc();
    return 1;
}

static int theme_romfs_open(const char *path) {
    return theme_romfs_open_at(path, 0u, 0u);
}

/* Locate an embedded theme package (e.g. skin/asuka_os/mios.rfs) inside an outer ROMFS. */
static __attribute__((noinline)) int theme_romfs_find_embedded(
    const char *outer_path, uint32_t outer_base, const char *inner_rel,
    uint32_t *out_off, uint32_t *out_size
) {
    theme_romfs_register_once();
    theme_romfs_close();
    int32_t fd = n3_posix_open(outer_path, N3_O_RDONLY, 0);
    if (fd < 0) return 0;
    g_trfs.fd = fd;
    g_trfs_open = 1u;
    int ok = theme_romfs_mount_at(outer_base, 0u, 4u * 1024u * 1024u) &&
             trfs_lookup(inner_rel, out_off, out_size);
    theme_romfs_close();
    return ok && *out_size > N3_THEME_ROMFS_OFFSET && *out_size <= N3_THEME_MAX_PKG_BYTES;
}

#endif /* N3_THEME_HOST_TEST */
#endif /* N3_THEME_ROMFS_DRV_H */
