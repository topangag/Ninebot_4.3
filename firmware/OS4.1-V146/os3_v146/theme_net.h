/*
 * Non-Blocking TCP 16870 Custom Theme Wireless Hot-Loader (Milestone 3)
 *
 * Uses ONLY verified stock TFT 1945 LwIP + DFS symbols (1945_symbols_dump.txt):
 *   - lwip_socket(0x4015BD74), lwip_setsockopt(0x4015C0B4), lwip_bind(0x4015B6D2),
 *     lwip_listen(0x4015B8A8), lwip_select(0x4015BE14), lwip_accept(0x4015B54C),
 *     lwip_recv(0x4015B9D6), lwip_send(0x4015BCFC), lwip_close(0x4015B754).
 *   - POSIX DFS open/read/write/lseek/close/fsync/rename/unlink/mkdir.
 *
 * Hard Safety Guarantees:
 *   1. Strictly non-blocking: lwip_select() with {0,0} timeout + MSG_DONTWAIT(0x08).
 *   2. Automatically suspended while OTA overlay is active (ota_busy != 0) or Wi-Fi down.
 *   3. Enforces N3_THEME_MAX_PKG_BYTES (2.0 MiB) hard cap.
 *   4. Streams to /data/themes/staging.tmp -> verifies per-chunk + full CRC32 + theme.bin
 *      header & -rom1fs- magic BEFORE unlinking/renaming /data/themes/active.rfs.
 *   5. Never touches BL, BLE, recovery slot, /data/romfs/default.rfs, or asuka_os26.rfs.
 */
#ifndef N3_THEME_NET_H
#define N3_THEME_NET_H

#include <stdint.h>
#include "theme_engine.h"

#ifndef N3_THEME_HOST_TEST

/* Verified stock TFT 1945 LwIP socket symbols */
typedef int32_t (*n3_lwip_socket_fn)(int32_t domain, int32_t type, int32_t proto);
typedef int32_t (*n3_lwip_setsockopt_fn)(int32_t s, int32_t level, int32_t optname, const void *optval, uint32_t optlen);
typedef int32_t (*n3_lwip_bind_fn)(int32_t s, const void *name, uint32_t namelen);
typedef int32_t (*n3_lwip_listen_fn)(int32_t s, int32_t backlog);
typedef int32_t (*n3_lwip_select_fn)(int32_t maxfdp1, void *readset, void *writeset, void *exceptset, void *timeout);
typedef int32_t (*n3_lwip_accept_fn)(int32_t s, void *addr, uint32_t *addrlen);
typedef int32_t (*n3_lwip_recv_fn)(int32_t s, void *mem, uint32_t len, int32_t flags);
typedef int32_t (*n3_lwip_send_fn)(int32_t s, const void *data, uint32_t size, int32_t flags);
typedef int32_t (*n3_lwip_close_fn)(int32_t s);

#define n3_lwip_accept     ((n3_lwip_accept_fn)0x4015B54Cu)
#define n3_lwip_bind       ((n3_lwip_bind_fn)0x4015B6D2u)
#define n3_lwip_close      ((n3_lwip_close_fn)0x4015B754u)
#define n3_lwip_listen     ((n3_lwip_listen_fn)0x4015B8A8u)
#define n3_lwip_recv       ((n3_lwip_recv_fn)0x4015B9D6u)
#define n3_lwip_send       ((n3_lwip_send_fn)0x4015BCFCu)
#define n3_lwip_socket     ((n3_lwip_socket_fn)0x4015BD74u)
#define n3_lwip_select     ((n3_lwip_select_fn)0x4015BE14u)
#define n3_lwip_setsockopt ((n3_lwip_setsockopt_fn)0x4015C0B4u)

#define N3_AF_INET          2
#define N3_SOCK_STREAM      1
#define N3_SOL_SOCKET       0x0FFF
#define N3_SO_REUSEADDR     0x0004
#define N3_MSG_DONTWAIT     0x08

#define N3_THEME_DIR        "/data/themes"
#define N3_THEME_NET_IDLE_MS 12000u

typedef struct {
    uint8_t  sin_len;
    uint8_t  sin_family;
    uint16_t sin_port;
    uint32_t sin_addr;
    uint8_t  sin_zero[8];
} n3_sockaddr_in_t;

/* Verified 1945 LwIP timeval layout (1945_symbols_dump.txt lines 1966-1971: lw 0, 4, 8) */
typedef struct {
    int64_t tv_sec;
    int32_t tv_usec;
    int32_t _pad;
} n3_timeval_t;

typedef enum {
    TNERR_BAD_MAGIC   = 1,
    TNERR_BAD_CMD     = 2,
    TNERR_BAD_SIZE    = 3,
    TNERR_BAD_OFFSET  = 4,
    TNERR_BAD_CRC     = 5,
    TNERR_FS_IO       = 6,
    TNERR_BAD_THEME   = 7,
    TNERR_BUSY        = 8,
} ThemeNetErr;

typedef struct {
    int32_t  listen_fd;
    int32_t  client_fd;
    uint32_t last_rx_ms;
    uint32_t last_retry_ms;

    /* Packet reassembly / non-blocking TX buffer (16-byte header + up to 4096-byte payload) */
    uint8_t *pkt_buf;
    uint32_t pkt_have;
    uint32_t pkt_need;
    uint16_t tx_off;
    uint16_t tx_len;

    /* Active staging upload state */
    int32_t  stage_fd;
    uint32_t stage_total;
    uint32_t stage_written;
    uint32_t stage_expect_crc;
    uint32_t stage_run_crc;
} ThemeNetState;

#ifdef ASUKA_RT_HEAP
static ThemeNetState *g_tnet_p;
#define g_tnet (*g_tnet_p)
#else
static ThemeNetState g_tnet;
#endif
static uint8_t g_tnet_inited;
static void tnet_init_once(void) {
    if (g_tnet_inited) return;
    g_tnet_inited = 1u;
    g_tnet.listen_fd = -1;
    g_tnet.client_fd = -1;
    g_tnet.pkt_need = 16u;
    g_tnet.stage_fd = -1;
    g_tnet.stage_run_crc = 0xFFFFFFFFu;
}

static inline uint16_t tnet_htons(uint16_t v) {
    return (uint16_t)((v >> 8) | (v << 8));
}

static int tnet_fd_readable(int32_t fd) {
    if (fd < 0 || fd >= 64) return 0;
    uint64_t rset = (1ull << (uint32_t)fd);
    n3_timeval_t tv = { 0, 0, 0 };
    int32_t r = n3_lwip_select(fd + 1, &rset, (void *)0, (void *)0, &tv);
    return (r > 0 && (rset & (1ull << (uint32_t)fd)) != 0ull) ? 1 : 0;
}

static int tnet_fd_writable(int32_t fd) {
    if (fd < 0 || fd >= 64) return 0;
    uint64_t wset = (1ull << (uint32_t)fd);
    n3_timeval_t tv = { 0, 0, 0 };
    int32_t r = n3_lwip_select(fd + 1, (void *)0, &wset, (void *)0, &tv);
    return (r > 0 && (wset & (1ull << (uint32_t)fd)) != 0ull) ? 1 : 0;
}

#include "theme_verify.h"
static unsigned verifying;
static void tnet_abort_staging(void) {
    verifying=0;
    if (g_tnet.stage_fd >= 0) {
        (void)n3_posix_close(g_tnet.stage_fd);
        g_tnet.stage_fd = -1;
        (void)n3_posix_unlink(N3_THEME_STAGING_FILE);
    }
    g_tnet.stage_total = 0u;
    g_tnet.stage_written = 0u;
    g_tnet.stage_expect_crc = 0u;
    g_tnet.stage_run_crc = 0xFFFFFFFFu;
}

#include "diagnostics.h"
static unsigned target_slot;
static void tnet_close_client(void) {
    target_slot=0;
    if (g_tnet.client_fd >= 0) {
        (void)n3_lwip_close(g_tnet.client_fd);
        g_tnet.client_fd = -1;
    }
    if (g_tnet.pkt_buf) { PP_FREE((uint32_t)(uintptr_t)g_tnet.pkt_buf); g_tnet.pkt_buf = (uint8_t *)0; }
    g_tnet.pkt_have = 0u;
    g_tnet.pkt_need = 16u;
    g_tnet.tx_off = 0u;
    g_tnet.tx_len = 0u;
    tnet_abort_staging();
}

static void tnet_suspend(void) {
    tnet_init_once();
    tnet_close_client();
    if (g_tnet.listen_fd >= 0) {
        (void)n3_lwip_close(g_tnet.listen_fd);
        g_tnet.listen_fd = -1;
        g_tnet.last_retry_ms = 0;
    }
}

static void tnet_flush_tx(uint32_t now_ms) {
    if (!g_tnet.pkt_buf) { tnet_close_client(); return; }
    for (int iter = 0; iter < 4 && g_tnet.client_fd >= 0 && g_tnet.tx_off < g_tnet.tx_len; iter++) {
        if (!tnet_fd_writable(g_tnet.client_fd)) break;
        int32_t n = n3_lwip_send(g_tnet.client_fd, g_tnet.pkt_buf + g_tnet.tx_off,
                                 (uint32_t)(g_tnet.tx_len - g_tnet.tx_off), N3_MSG_DONTWAIT);
        if (n <= 0) {
            tnet_close_client();
            return;
        }
        g_tnet.tx_off = (uint16_t)(g_tnet.tx_off + (uint16_t)n);
        g_tnet.last_rx_ms = now_ms;
    }
    if (g_tnet.tx_off >= g_tnet.tx_len) {
        g_tnet.tx_off = 0u;
        g_tnet.tx_len = 0u;
    }
}

static void tnet_queue_reply(uint8_t cmd, uint32_t p0, uint32_t p1, uint16_t extra_bytes) {
    if (g_tnet.client_fd < 0 || !g_tnet.pkt_buf) return;
    ThemeTransferHdr rsp;
    rsp.magic       = N3_THEME_PKT_MAGIC;
    rsp.cmd         = cmd;
    rsp.flags       = 0u;
    rsp.payload_len = 0u;
    rsp.param0      = p0;
    rsp.param1      = p1;
    const uint8_t *src = (const uint8_t *)&rsp;
    for (uint32_t i = 0; i < sizeof(rsp); i++) g_tnet.pkt_buf[i] = src[i];
    g_tnet.tx_off = 0u;
    g_tnet.tx_len = (uint16_t)(sizeof(rsp) + extra_bytes);
    tnet_flush_tx(g_tnet.last_rx_ms);
}

static __attribute__((noinline)) void tnet_send_reply(uint8_t cmd, uint32_t p0, uint32_t p1) {
    if(cmd==TCMD_ERR && (p0!=TNERR_BUSY || target_slot))diag_emit(p0,p1,g_tnet.stage_written,dp8(186,146,target_slot,verifying),g_tnet.stage_total);
    tnet_queue_reply(cmd, p0, p1, 0u);
}
static __attribute__((noinline)) void tnet_fail_stage(uint32_t err, uint32_t p1) {
    tnet_send_reply(TCMD_ERR, err, p1);
    tnet_abort_staging();
    target_slot = 0;
}

/* Pre-validate staged file (theme.bin + -rom1fs- magic) before atomic swap. */
static __attribute__((noinline)) int tnet_verify_staged_file(void) {
    if (!g_tnet.pkt_buf) return TLOAD_ERR_NO_FILE;
    int32_t fd = n3_posix_open(N3_THEME_STAGING_FILE, N3_O_RDONLY, 0);
    if (fd < 0) return TLOAD_ERR_NO_FILE;

    /* Keep the 16-byte command stable until the staged CRC finishes. */
    uint8_t *tmp = g_tnet.pkt_buf + 16; /* preserve COMMIT header across polls */
    uint32_t got = 0u;
    while (got < N3_THEME_MAX_BIN_BYTES) {
        int32_t n = n3_posix_read(fd, tmp + got, N3_THEME_MAX_BIN_BYTES - got);
        if (n <= 0) break;
        got += (uint32_t)n;
    }
    int err = theme_validate_bin(tmp, got);
    if (err == TLOAD_OK) {
        uint8_t magic[8];
        if (n3_posix_lseek(fd, (int32_t)N3_THEME_ROMFS_OFFSET, 0) < 0 ||
            n3_posix_read(fd, magic, 8u) != 8 ||
            magic[0] != '-' || magic[1] != 'r' || magic[2] != 'o' || magic[3] != 'm' ||
            magic[4] != '1' || magic[5] != 'f' || magic[6] != 's' || magic[7] != '-') {
            err = TLOAD_ERR_MOUNT;
        }
    }
    if (err == TLOAD_OK) {
        if (n3_posix_lseek(fd, 0, 0) == 0) {
            g_tnet.stage_fd=fd;
            g_tnet.stage_written=0;
            g_tnet.stage_run_crc=0xffffffffu;
            verifying=1;
            return TLOAD_OK;
        }
        err=TLOAD_ERR_SHORT;
    }
    if (n3_posix_close(fd) < 0) err = TLOAD_ERR_SHORT;
    return err;
}

static __attribute__((noinline)) int tnet_handle_packet(void) {
    ThemeTransferHdr hdr;
    const uint8_t *src = g_tnet.pkt_buf;
    uint8_t *dst = (uint8_t *)&hdr;
    for (uint32_t i = 0; i < sizeof(hdr); i++) dst[i] = src[i];

    const uint8_t *payload = g_tnet.pkt_buf + sizeof(hdr);
    uint32_t plen = (uint32_t)hdr.payload_len;
    int changed = 0;
    if (hdr.flags || (plen && hdr.cmd!=TCMD_DATA_CHUNK && hdr.cmd!=TCMD_LIVE_LAYOUT)) {
        tnet_send_reply(TCMD_ERR,TNERR_BAD_SIZE,plen);
        tnet_abort_staging();
        return 0;
    }

    switch (hdr.cmd) {
        case 7: { /* Read a bounded page only during local consent. */
            unsigned total=0;
            uint8_t *buf=g_tnet.pkt_buf+16;
            int count=diag_allowed && g_tnet.stage_fd<0 ?
                diag_read(hdr.param0,hdr.param1,buf,&total):-1;
            if(count<0)tnet_send_reply(TCMD_ERR,TNERR_BUSY,0);
            else tnet_queue_reply(TCMD_ACK,(uint32_t)count,total,(uint16_t)count);
            break;
        }
        case 8:
            if(!slot_allowed||g_tnet.stage_fd>=0||hdr.param0>2)tnet_send_reply(TCMD_ERR,TNERR_BUSY,0);
            else {target_slot=hdr.param0+1;tnet_send_reply(TCMD_ACK,hdr.param0,0);}
            break;
        case TCMD_HELLO: {
            uint32_t status = (g_theme.enabled ? 1u : 0u) | ((g_theme.generation & 0xFFFFu) << 16);
            tnet_send_reply(TCMD_ACK, status, N3_THEME_MAX_PKG_BYTES);
            break;
        }
        case TCMD_BEGIN_PKG: {
            tnet_abort_staging();
            if (hdr.param0 < N3_THEME_ROMFS_OFFSET + 32u || hdr.param0 > N3_THEME_MAX_PKG_BYTES) {
                tnet_send_reply(TCMD_ERR, TNERR_BAD_SIZE, N3_THEME_MAX_PKG_BYTES);
                break;
            }
            (void)n3_posix_mkdir(N3_THEME_DIR, 0755u);
            int32_t fd = n3_posix_open(N3_THEME_STAGING_FILE, N3_O_WRONLY | N3_O_CREAT | N3_O_TRUNC, 0644);
            if (fd < 0) {
                tnet_send_reply(TCMD_ERR, TNERR_FS_IO, 1u);
                break;
            }
            g_tnet.stage_fd = fd;
            g_tnet.stage_total = hdr.param0;
            g_tnet.stage_written = 0u;
            g_tnet.stage_expect_crc = hdr.param1;
            g_tnet.stage_run_crc = 0xFFFFFFFFu;
            tnet_send_reply(TCMD_ACK, 0u, hdr.param0);
            break;
        }
        case TCMD_DATA_CHUNK: {
            if (g_tnet.stage_fd < 0) {
                tnet_send_reply(TCMD_ERR, TNERR_BAD_CMD, 0u);
                break;
            }
            if (hdr.param0 != g_tnet.stage_written ||
                plen == 0u || g_tnet.stage_written + plen > g_tnet.stage_total) {
                tnet_fail_stage(TNERR_BAD_OFFSET, g_tnet.stage_written);
                break;
            }
            uint32_t ccrc = theme_crc32(payload, plen);
            if (ccrc != hdr.param1) {
                tnet_fail_stage(TNERR_BAD_CRC, ccrc);
                break;
            }
            uint32_t wrote = 0u;
            while (wrote < plen) {
                int32_t n = n3_posix_write(g_tnet.stage_fd, payload + wrote, plen - wrote);
                if (n <= 0) {
                    tnet_fail_stage(TNERR_FS_IO, 2u);
                    return 0;
                }
                wrote += (uint32_t)n;
            }
            g_tnet.stage_run_crc = theme_crc32_update(g_tnet.stage_run_crc, payload, plen);
            g_tnet.stage_written += plen;
            tnet_send_reply(TCMD_ACK, g_tnet.stage_written, g_tnet.stage_total);
            break;
        }
        case TCMD_COMMIT_PKG: {
            if(verifying) goto resume_verify;
            if (g_tnet.stage_fd < 0 || g_tnet.stage_written != g_tnet.stage_total ||
                hdr.param0 != g_tnet.stage_total) {
                tnet_fail_stage(TNERR_BAD_SIZE, g_tnet.stage_written);
                break;
            }
            uint32_t final_crc = ~g_tnet.stage_run_crc;
            if (final_crc != g_tnet.stage_expect_crc) {
                tnet_fail_stage(TNERR_BAD_CRC, final_crc);
                break;
            }
            int sync_err = n3_posix_fsync(g_tnet.stage_fd);
            int close_err = n3_posix_close(g_tnet.stage_fd);
            g_tnet.stage_fd = -1;
            if (sync_err || close_err) {
                (void)n3_posix_unlink(N3_THEME_STAGING_FILE);
                tnet_fail_stage(TNERR_FS_IO, 4u);
                break;
            }

            int verr = tnet_verify_staged_file();
            if (verr != TLOAD_OK) {
                (void)n3_posix_unlink(N3_THEME_STAGING_FILE);
                tnet_fail_stage(TNERR_BAD_THEME, (uint32_t)verr);
                break;
            }

            return 0;
resume_verify: ;
            /* stage_fd is now read-only. Suspend/disconnect still aborts staging. */
            int slice=theme_verify_slice();
            if(slice<0){tnet_fail_stage(TNERR_BAD_THEME,TLOAD_ERR_SHORT);return 0;}
            if(!slice)return 0;
            verifying=0;
            int bad_close=n3_posix_close(g_tnet.stage_fd);
            g_tnet.stage_fd=-1;
            if(bad_close || ~g_tnet.stage_run_crc!=g_tnet.stage_expect_crc){
                (void)n3_posix_unlink(N3_THEME_STAGING_FILE);
                tnet_fail_stage(TNERR_BAD_THEME,bad_close?TLOAD_ERR_SHORT:TLOAD_ERR_CRC);
                return 0;
            }
            /* Keep the last working file until the replacement can be mounted.
             * A reset between renames is handled by theme_restore_on_boot. */
            unsigned prior=theme_slot;
            if(target_slot && !slot_allowed){
                (void)n3_posix_unlink(N3_THEME_STAGING_FILE);
                tnet_fail_stage(TNERR_BUSY, 0u);
                return 0;
            }
            theme_net_before_swap();
            theme_hide();
            int backup_live = using_backup && !g_theme.is_builtin;
            theme_romfs_close();
            int staged = theme_load_path(N3_THEME_STAGING_FILE);
            if (staged != TLOAD_OK || theme_hdr()->theme_id != hdr.param1) {
                theme_romfs_close();
                (void)n3_posix_unlink(N3_THEME_STAGING_FILE); target_slot = 0;
                theme_restore_on_boot();
                target_slot = 0;
                tnet_send_reply(TCMD_ERR, TNERR_BAD_THEME, (staged != TLOAD_OK) ? (uint32_t)staged : (uint32_t)TLOAD_ERR_CRC);
                return 0;
            }
            theme_romfs_close();
            if(target_slot)theme_slot=target_slot-1;
            target_slot=0;
            int failed = 0;
            /* The open ROMFS may belong to MiOS. Probe the actual destination. */
            int32_t pfd=n3_posix_open(SLOT_FILE,N3_O_RDONLY,0);
            if(pfd>=0)(void)n3_posix_close(pfd);
            if (pfd>=0 && !(backup_live && prior==theme_slot)) {
                (void)n3_posix_unlink(THEME_BACKUP);
                if (n3_posix_rename(SLOT_FILE, THEME_BACKUP) != 0) failed = 1;
            } else if(pfd>=0) {
                (void)n3_posix_unlink(SLOT_FILE);
            }
            if (!failed && n3_posix_rename(N3_THEME_STAGING_FILE, SLOT_FILE) != 0)
                failed = 1;
            int lerr = failed ? TLOAD_ERR_NO_FILE : (theme_romfs_open(SLOT_FILE) ? TLOAD_OK : TLOAD_ERR_MOUNT);
            if (lerr != TLOAD_OK) {
                if (!failed) (void)n3_posix_unlink(SLOT_FILE);
                (void)n3_posix_unlink(N3_THEME_STAGING_FILE); target_slot = 0;
                theme_slot=prior;
                theme_restore_on_boot();
                tnet_send_reply(TCMD_ERR, failed ? TNERR_FS_IO : TNERR_BAD_THEME, (uint32_t)lerr);
                lv_image_cache_drop((const void *)0);
                return 0;
            } else {
                g_theme.mounted = 1u;
                using_backup = 0;
                (void)n3_posix_unlink(THEME_BACKUP);
                tnet_send_reply(TCMD_ACK, g_theme.generation, theme_hdr()->theme_id);
            }
            lv_image_cache_drop((const void *)0);
            changed = 1;
            break;
        }
        case TCMD_RESET_DEF: {
            tnet_abort_staging();
            theme_net_before_swap();
            theme_hide();
            theme_romfs_close();
            (void)n3_posix_unlink(THEME_BACKUP);
            (void)n3_posix_unlink(SLOT_FILE);
            theme_restore_on_boot();
            if (g_theme.valid) {
                tnet_send_reply(TCMD_ERR, TNERR_FS_IO, 5u);
                return 0;
            }
            theme_disable_to_default();
            lv_image_cache_drop((const void *)0);
            tnet_send_reply(TCMD_ACK, g_theme.generation, 0u);
            changed = 1;
            break;
        }
        case TCMD_LIVE_LAYOUT: {
            if (plen == 0u || plen > N3_THEME_MAX_BIN_BYTES || plen != hdr.param0) {
                tnet_send_reply(TCMD_ERR, TNERR_BAD_SIZE, plen);
                break;
            }
            uint32_t lcrc = theme_crc32(payload, plen);
            if (lcrc != hdr.param1) {
                tnet_send_reply(TCMD_ERR, TNERR_BAD_CRC, lcrc);
                break;
            }
            int err = theme_apply_ram(payload, plen);
            if (err != TLOAD_OK) {
                tnet_send_reply(TCMD_ERR, TNERR_BAD_THEME, (uint32_t)err);
            } else {
                tnet_send_reply(TCMD_ACK, g_theme.generation, theme_hdr()->theme_id);
                changed = 1;
            }
            break;
        }
        default:
            tnet_send_reply(TCMD_ERR, TNERR_BAD_CMD, hdr.cmd);
            break;
    }
    return changed;
}

static void tnet_ensure_listener(uint32_t now_ms) {
    if (g_tnet.listen_fd >= 0) return;
    if (g_tnet.last_retry_ms != 0u && (now_ms - g_tnet.last_retry_ms) < 3000u) return;
    g_tnet.last_retry_ms = now_ms;

    int32_t s = n3_lwip_socket(N3_AF_INET, N3_SOCK_STREAM, 0);
    if (s < 0) return;

    int32_t reuse = 1;
    (void)n3_lwip_setsockopt(s, N3_SOL_SOCKET, N3_SO_REUSEADDR, &reuse, sizeof(reuse));

    n3_sockaddr_in_t addr;
    for (uint32_t i = 0; i < sizeof(addr); i++) ((uint8_t *)&addr)[i] = 0u;
    addr.sin_len    = (uint8_t)sizeof(addr);
    addr.sin_family = N3_AF_INET;
    addr.sin_port   = tnet_htons(N3_THEME_TCP_PORT);
    addr.sin_addr   = 0u; /* INADDR_ANY */

    if (n3_lwip_bind(s, &addr, sizeof(addr)) < 0 || n3_lwip_listen(s, 1) < 0) {
        (void)n3_lwip_close(s);
        return;
    }
    g_tnet.listen_fd = s;
}

/*
 * Non-blocking per-tick poll called from main loop.
 * Returns 1 if active theme changed (caller should trigger immediate UI refresh).
 */
static __attribute__((noinline)) int theme_net_poll(uint32_t now_ms, int wifi_up, int ota_busy) {
    tnet_init_once();
    if (ota_busy || !wifi_up) {
        tnet_suspend();
        return 0;
    }
    tnet_ensure_listener(now_ms);
    if (g_tnet.listen_fd < 0) return 0;

    /* Accept new client if idle */
    if (g_tnet.client_fd < 0) {
        if (tnet_fd_readable(g_tnet.listen_fd)) {
            uint32_t alen = 16u;
            n3_sockaddr_in_t peer;
            int32_t cfd = n3_lwip_accept(g_tnet.listen_fd, &peer, &alen);
            if (cfd >= 0) {
                uint32_t hq[4] = {0u, 0u, 0u, 0u};
                /* V145: pkt_buf is only 4,112 B; lower reserve gate from 256 KiB to 96 KiB so
                 * TCP 16870 theme import stays reachable when memory expansion is active. */
                uint32_t pbuf = (pp_info(0, hq) && hq[2] >= 96u * 1024u) ? PP_MALLOC(16u + 4096u) : 0u;
                if (!pbuf) { diag_emit(0,hq[2],hq[3],dp8(186,146,0,0),4112); (void)n3_lwip_close(cfd); return 0; }
                g_tnet.pkt_buf = (uint8_t *)(uintptr_t)pbuf;
                g_tnet.client_fd = cfd;
                g_tnet.last_rx_ms = now_ms;
                g_tnet.pkt_have = 0u;
                g_tnet.pkt_need = 16u;
            }
        }
        return 0;
    }

    /* Idle watchdog: clean up stalled client */
    if ((now_ms - g_tnet.last_rx_ms) > N3_THEME_NET_IDLE_MS) {
        tnet_close_client();
        return 0;
    }

    /* Drain any pending non-blocking TX (e.g. 2 KiB log page) before reading next request */
    if (g_tnet.tx_off < g_tnet.tx_len) {
        tnet_flush_tx(now_ms);
        if (g_tnet.tx_off < g_tnet.tx_len) return 0;
    }

    if(verifying){g_tnet.last_rx_ms=now_ms;return tnet_handle_packet();}
    /* Process up to 2 packets per tick to preserve smooth dashboard FPS */
    int changed = 0;
    for (int iter = 0; iter < 2 && !verifying && g_tnet.client_fd >= 0 && g_tnet.tx_off >= g_tnet.tx_len; iter++) {
        if (!tnet_fd_readable(g_tnet.client_fd)) break;
        uint32_t want = g_tnet.pkt_need - g_tnet.pkt_have;
        int32_t n = n3_lwip_recv(g_tnet.client_fd, g_tnet.pkt_buf + g_tnet.pkt_have, want, N3_MSG_DONTWAIT);
        if (n <= 0) {
            tnet_close_client();
            break;
        }
        g_tnet.last_rx_ms = now_ms;
        g_tnet.pkt_have += (uint32_t)n;

        if (g_tnet.pkt_have == 16u && g_tnet.pkt_need == 16u) {
            uint32_t magic = (uint32_t)g_tnet.pkt_buf[0] |
                             ((uint32_t)g_tnet.pkt_buf[1] << 8) |
                             ((uint32_t)g_tnet.pkt_buf[2] << 16) |
                             ((uint32_t)g_tnet.pkt_buf[3] << 24);
            uint16_t plen = (uint16_t)g_tnet.pkt_buf[6] | ((uint16_t)g_tnet.pkt_buf[7] << 8);
            if (magic != N3_THEME_PKT_MAGIC || plen > 4096u) {
                tnet_send_reply(TCMD_ERR, TNERR_BAD_MAGIC, magic);
                tnet_close_client();
                break;
            }
            g_tnet.pkt_need = 16u + (uint32_t)plen;
        }

        if (g_tnet.pkt_have == g_tnet.pkt_need) {
            if (tnet_handle_packet()) changed = 1;
            g_tnet.pkt_have = 0u;
            g_tnet.pkt_need = 16u;
        }
    }
    return changed;
}

#endif /* N3_THEME_HOST_TEST */
#endif /* N3_THEME_NET_H */
