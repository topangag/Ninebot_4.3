/*
 * ASUKA-OS3.9 (M4): Structured Navigation & Music Dual-Card Metadata Channel
 *
 * - Independent per-channel 3000ms TTL expiry (stale upstream never refreshes).
 * - Approach hysteresis: next_dist_m <= 50m hides music; same step requires
 *   2 consecutive samples > 60m to restore; new step re-evaluates immediately.
 * - Unknown / cancelled / arrived direction never guesses left turn.
 * - Strict packet validation: magic "N3MD", version, sequence reorder/dup guard,
 *   bounded payload length, UTF-8 safe truncation, privacy-safe counters only.
 * - Backwards-compatible degradation: no packets -> no-card Ring; old phone -> no-card Ring.
 */
#ifndef N3_OS39_META_H
#define N3_OS39_META_H

#include <stdint.h>
#ifndef PP_MALLOC
#include <stdlib.h>
#endif
#include "theme_crc.h"

#define OS39_META_VER            1u
#define OS39_META_TTL_MS         3000u
#define OS39_MUSIC_TTL_MS        15000u
#define OS39_META_NEAR_M         50u
#define OS39_META_FAR_M          60u
#define OS39_META_DIST_NONE      0xFFFFFFFFu
#define OS39_COVER_W             51u
#define OS39_COVER_H             51u
#define OS39_COVER_BYTES         (OS39_COVER_W * OS39_COVER_H * 2u) /* 5202 B RGB565 */
#define OS39_COVER_MAX_CHUNKS    16u
#define OS39_COVER_HD_MAX_BYTES  24576u
#define OS39_COVER_HD_CHUNK      896u
#define OS39_COVER_HD_MAX_CHUNKS 28u
#define OS39_CAP_NAV             (1u << 0)
#define OS39_CAP_MUSIC           (1u << 1)
#define OS39_CAP_COVER           (1u << 2)
#define OS39_CAP_HD_COVER        (1u << 3)
#define OS39_CAPS_ALL            0x000Fu

enum {
    OS39_NAV_NONE         = 0,
    OS39_NAV_STRAIGHT     = 1,
    OS39_NAV_LEFT         = 2,
    OS39_NAV_RIGHT        = 3,
    OS39_NAV_UTURN        = 4,
    OS39_NAV_ARRIVE       = 5,
    OS39_NAV_SLIGHT_LEFT  = 6,
    OS39_NAV_SLIGHT_RIGHT = 7,
    OS39_NAV_ROUNDABOUT   = 8,
    OS39_NAV_RAMP         = 9,
    OS39_NAV_DIR_MAX      = 9
};

enum {
    OS39_PKT_NAV         = 1,
    OS39_PKT_MUSIC       = 2,
    OS39_PKT_CLEAR_NAV   = 3,
    OS39_PKT_CLEAR_MUSIC = 4,
    OS39_PKT_CLEAR_ALL   = 5,
    OS39_PKT_CAPS        = 6,
    OS39_PKT_COVER       = 7,
    OS39_PKT_COVER_HD    = 8
};

enum {
    OS39_PLAY_STOPPED = 0,
    OS39_PLAY_PLAYING = 1,
    OS39_PLAY_PAUSED  = 2
};

typedef struct {
    uint8_t  valid;
    uint8_t  dir;
    uint8_t  route_gen;
    uint8_t  has_seq;
    uint16_t step_idx;
    uint16_t seq;
    uint32_t next_dist_m;
    uint32_t rem_time_s;
    uint32_t rem_dist_m;
    uint32_t last_rx_ms;
    char     road[32];
} Os39NavMeta;

typedef struct {
    uint8_t  valid;
    uint8_t  play_state;
    uint8_t  has_duration;
    uint8_t  has_cover;
    uint8_t  has_seq;
    uint8_t  pad;
    uint16_t seq;
    uint32_t track_id;
    uint32_t cover_track_id;
    uint16_t pos_s;
    uint16_t dur_s;
    uint32_t last_rx_ms;
    uint32_t pos_anchor_ms;
    char     title[32];
    char     artist[24];
} Os39MusicMeta;

typedef struct {
    uint8_t  caps_negotiated;
    uint8_t  nav_suppress_music;
    uint8_t  nav_far_streak;
    uint8_t  dirty;
    uint16_t peer_caps;
    Os39NavMeta   nav;
    Os39MusicMeta music;
    /* Live 51x51 RGB565 album cover chunk reassembly (lazy System Heap, zero CMA, zero idle BSS) */
    uint32_t cover_rx_track_id;
    uint32_t cover_rx_mask;
    uint32_t cover_gen;
    uint8_t *cover_rgb565;
    /* V143: Bounded HD JPEG album cover reassembly (<= 24 KiB, lazy System Heap, zero CMA) */
    uint32_t hd_rx_track_id;
    uint32_t hd_rx_content_id;
    uint32_t hd_rx_mask;
    uint32_t hd_track_id;
    uint32_t hd_content_id;
    uint16_t hd_total_len;
    uint8_t  hd_ready;
    uint32_t hd_crc32;
    uint32_t hd_gen;
    uint32_t hd_failed_gen;
    uint32_t hd_crc_err;
    uint16_t hd_w;
    uint16_t hd_h;
    uint8_t *hd_buf;
    /* Privacy-safe diagnostic counters (no road names, titles, or credentials) */
    uint32_t rx_ok;
    uint32_t rx_reject_trunc;
    uint32_t rx_reject_ver;
    uint32_t rx_reject_seq;
    uint32_t nav_ttl_clears;
    uint32_t music_ttl_clears;
} Os39MetaState;

/* Both channels always receive data. The UI independently gates card visibility. */
static Os39MetaState g_meta;

static uint16_t os39_rd16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}
static uint32_t os39_rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void os39_cpy(uint8_t *dst, const uint8_t *src, uint32_t n) {
    for (uint32_t i = 0u; i < n; i++) dst[i] = src[i];
}

static void os39_copy_utf8(char *dst, uint32_t cap, const uint8_t *src, uint32_t slen) {
    if (cap == 0u) return;
    uint32_t n = slen < (cap - 1u) ? slen : (cap - 1u);
    /* Avoid splitting a multi-byte UTF-8 sequence at truncation boundary */
    while (n > 0u && n < slen && (src[n] & 0xC0u) == 0x80u) n--;
    os39_cpy((uint8_t *)dst, src, n);
    dst[n] = '\0';
}

static void os39_meta_clear_nav(void) {
    g_meta.nav.valid = 0u;
    g_meta.nav.has_seq = 0u;
    g_meta.nav.dir = OS39_NAV_NONE;
    g_meta.nav.next_dist_m = OS39_META_DIST_NONE;
    g_meta.nav.rem_time_s = OS39_META_DIST_NONE;
    g_meta.nav.rem_dist_m = OS39_META_DIST_NONE;
    g_meta.nav.road[0] = '\0';
    g_meta.nav_suppress_music = 0u;
    g_meta.nav_far_streak = 0u;
    g_meta.dirty = 1u;
}

static __attribute__((noinline)) uint8_t *os39_meta_alloc_buf(uint8_t **slot, uint32_t sz, uint32_t min_free, uint32_t min_contig) {
    if (*slot) return *slot;
#ifdef PP_MALLOC
#ifdef PP_OK
    if (!PP_OK(0, min_free, min_contig)) return (uint8_t *)0;
#else
    uint32_t q[4] = {0u, 0u, 0u, 0u};
    if (!pp_info(0, q) || q[2] < min_free || q[3] < min_contig) return (uint8_t *)0;
#endif
    uint32_t p = PP_MALLOC(sz);
    if (!p) return (uint8_t *)0;
    *slot = (uint8_t *)(uintptr_t)p;
#else
    (void)min_free; (void)min_contig;
    *slot = (uint8_t *)malloc(sz);
#endif
    return *slot;
}

static void os39_meta_free_ptr(uint8_t **slot) {
    if (!*slot) return;
#ifdef PP_FREE
    PP_FREE((uint32_t)(uintptr_t)(*slot));
#else
    free(*slot);
#endif
    *slot = (uint8_t *)0;
}

static void os39_meta_free_cover_buf(void) {
    if (!g_meta.cover_rgb565) return;
#ifdef OS39_META_HAS_DETACH_HOOK
    os39_meta_detach_cover();
#endif
    os39_meta_free_ptr(&g_meta.cover_rgb565);
}

static void os39_zero(void *p, uint32_t n) {
#ifdef ASUKA_RT_HEAP
    fx_zero(p, n);
#else
    uint8_t *z = (uint8_t *)p;
    for (uint32_t i = 0u; i < n; i++) z[i] = 0u;
#endif
}

static void os39_meta_free_hd_buf(void) {
    os39_zero(&g_meta.hd_rx_track_id, (uint32_t)((uintptr_t)&g_meta.hd_crc32 - (uintptr_t)&g_meta.hd_rx_track_id));
    os39_meta_free_ptr(&g_meta.hd_buf);
}

static void os39_meta_clear_music(void) {
    os39_zero(&g_meta.music, sizeof(g_meta.music));
    g_meta.cover_rx_track_id = 0u;
    g_meta.cover_rx_mask = 0u;
    os39_meta_free_cover_buf();
    os39_meta_free_hd_buf();
    g_meta.dirty = 1u;
}

static __attribute__((noinline)) void os39_meta_clear_all(void) {
    os39_meta_clear_nav();
    os39_meta_clear_music();
    g_meta.caps_negotiated = 0u;
}

static void os39_meta_update_hysteresis(uint8_t new_step) {
    /* OS3.9.2: Music card is no longer hidden when nav distance <= 50m. */
    (void)new_step;
    g_meta.nav_suppress_music = 0u;
    g_meta.nav_far_streak = 0u;
}

/*
 * Packet format ("N3MD", 12-byte header + payload):
 *   [0..3]  'N','3','M','D'
 *   [4]     version (1)
 *   [5]     kind (1=NAV, 2=MUSIC, 3=CLEAR_NAV, 4=CLEAR_MUSIC, 5=CLEAR_ALL, 6=CAPS)
 *   [6..7]  seq (u16 LE)
 *   [8..9]  flags (u16 LE)
 *   [10..11] payload_len (u16 LE)
 *
 * NAV payload (>= 17 bytes):
 *   [0] dir, [1] route_gen, [2..3] step_idx, [4..7] next_dist_m,
 *   [8..11] rem_time_s, [12..15] rem_dist_m, [16] road_len, [17..] road UTF-8
 *
 * MUSIC payload (>= 11 bytes):
 *   [0] play_state, [1..4] track_id, [5..6] pos_s, [7..8] dur_s,
 *   [9] title_len, [10] artist_len, [11..] title UTF-8 + artist UTF-8
 */
static __attribute__((noinline)) int os39_meta_rx_packet(const uint8_t *buf, uint32_t len, uint32_t now_ms) {
    Os39MetaState *m = &g_meta;
    if (!buf || len < 12u) goto trunc;
    if (os39_rd32(buf) != 0x444D334Eu) return 0;
    if (buf[4] != OS39_META_VER) { m->rx_reject_ver++; return 0; }
    uint8_t  kind = buf[5];
    uint16_t seq  = os39_rd16(buf + 6);
    uint16_t flg  = os39_rd16(buf + 8);
    uint16_t plen = os39_rd16(buf + 10);
    if (12u + (uint32_t)plen > len) goto trunc;
    const uint8_t *p = buf + 12;

    if (kind == OS39_PKT_CAPS) {
        m->caps_negotiated = 1u;
        m->peer_caps = flg;
        m->nav.has_seq = 0u;
        m->music.has_seq = 0u;
        goto ok;
    }
    if (kind == OS39_PKT_CLEAR_ALL) { os39_meta_clear_all(); goto ok; }
    if (kind == OS39_PKT_CLEAR_NAV) { os39_meta_clear_nav(); goto ok; }
    if (kind == OS39_PKT_CLEAR_MUSIC) { os39_meta_clear_music(); goto ok; }

    if (kind == OS39_PKT_NAV) {
        if (plen < 17u) goto trunc;
        if (m->nav.has_seq && (int16_t)(seq - m->nav.seq) <= 0) { m->rx_reject_seq++; return 0; }
        uint8_t dir = p[0], rgen = p[1], rlen = p[16];
        uint16_t sidx = os39_rd16(p + 2);
        if (17u + (uint32_t)rlen > plen) goto trunc;

        m->nav.seq = seq;
        m->nav.has_seq = 1u;
        /* Unknown or none direction clears arrow (never guess left) */
        if (dir == OS39_NAV_NONE || dir > OS39_NAV_DIR_MAX) {
            os39_meta_clear_nav();
            goto ok;
        }
        uint8_t new_step = (!m->nav.valid || m->nav.route_gen != rgen || m->nav.step_idx != sidx) ? 1u : 0u;
        m->nav.valid = 1u;
        m->nav.dir = dir;
        m->nav.route_gen = rgen;
        m->nav.step_idx = sidx;
        m->nav.next_dist_m = (flg & 1u) ? os39_rd32(p + 4) : OS39_META_DIST_NONE;
        m->nav.rem_time_s  = (flg & 2u) ? os39_rd32(p + 8) : OS39_META_DIST_NONE;
        m->nav.rem_dist_m  = (flg & 4u) ? os39_rd32(p + 12) : OS39_META_DIST_NONE;
        m->nav.last_rx_ms  = now_ms;
        os39_copy_utf8(m->nav.road, sizeof(m->nav.road), p + 17, rlen);
        os39_meta_update_hysteresis(new_step);
        m->dirty = 1u;
        goto ok;
    }

    if (kind == OS39_PKT_MUSIC) {
        if (plen < 11u) goto trunc;
        if (m->music.has_seq && (int16_t)(seq - m->music.seq) <= 0) { m->rx_reject_seq++; return 0; }
        uint8_t pst = p[0], tlen = p[9], alen = p[10];
        uint32_t tid = os39_rd32(p + 1);
        uint16_t pos = os39_rd16(p + 5), dur = os39_rd16(p + 7);
        if (11u + (uint32_t)tlen + (uint32_t)alen > plen) goto trunc;

        m->music.seq = seq;
        m->music.has_seq = 1u;
        if (pst == OS39_PLAY_STOPPED) {
            os39_meta_clear_music();
            goto ok;
        }
        if (tid != m->music.track_id) {
            m->music.track_id = tid;
            if (m->music.cover_track_id != tid) {
                m->music.has_cover = 0u;
                m->music.cover_track_id = 0u;
            }
            if (m->cover_rx_track_id != tid) {
                m->cover_rx_track_id = 0u;
                m->cover_rx_mask = 0u;
            }
            if (m->hd_track_id != tid) {
                m->hd_ready = 0u;
                m->hd_track_id = 0u;
                m->hd_content_id = 0u;
            }
            if (m->hd_rx_track_id != tid) {
                m->hd_rx_track_id = 0u;
                m->hd_rx_content_id = 0u;
                m->hd_rx_mask = 0u;
            }
        }
        m->music.valid = 1u;
        m->music.play_state = (pst == OS39_PLAY_PAUSED) ? OS39_PLAY_PAUSED : OS39_PLAY_PLAYING;
        m->music.dur_s = dur;
        m->music.has_duration = (dur > 0u) ? 1u : 0u;
        m->music.pos_s = (dur > 0u && pos > dur) ? dur : pos;
        m->music.pos_anchor_ms = now_ms;
        m->music.last_rx_ms = now_ms;
        os39_copy_utf8(m->music.title, sizeof(m->music.title), p + 11, tlen);
        os39_copy_utf8(m->music.artist, sizeof(m->music.artist), p + 11 + tlen, alen);
        m->dirty = 1u;
        goto ok;
    }

    if (kind == OS39_PKT_COVER) {
        if (plen < 9u) goto trunc;
        uint32_t tid = os39_rd32(p);
        uint8_t cidx = p[4], ccnt = p[5];
        uint16_t off = os39_rd16(p + 6);
        uint32_t dlen = plen - 8u;
        if (ccnt != 6u || cidx >= 6u || off != cidx * 867u || dlen != 867u) goto trunc;
        if (tid == 0u || (m->music.valid && tid != m->music.track_id)) return 1;
        if (tid != m->cover_rx_track_id) {
            m->cover_rx_track_id = tid;
            m->cover_rx_mask = 0u;
        }
        uint8_t *cbuf = os39_meta_alloc_buf(&m->cover_rgb565, 2u * OS39_COVER_BYTES, 256u * 1024u + 2u * OS39_COVER_BYTES, 0u);
        if (!cbuf) return 1;
        /* Reassemble off-screen. Existing descriptors keep the first half. */
        uint8_t *visible = cbuf;
        cbuf += OS39_COVER_BYTES;
        if (m->cover_rx_mask == 63u) m->cover_rx_mask = 0u;
        os39_cpy(cbuf + off, p + 8u, dlen);
        m->cover_rx_mask |= (1u << cidx);
        if ((m->cover_rx_mask & 63u) == 63u) {
            if (m->music.has_cover && m->music.cover_track_id == tid) {
                unsigned i = 0u;
                while (i < OS39_COVER_BYTES && visible[i] == cbuf[i]) ++i;
                if (i == OS39_COVER_BYTES) goto ok;
            }
            os39_cpy(visible, cbuf, OS39_COVER_BYTES);
            m->music.has_cover = 1u;
            m->music.cover_track_id = tid;
            m->cover_gen++;
            if (m->music.valid) m->music.last_rx_ms = now_ms;
            m->dirty = 1u;
        }
        goto ok;
    }

    if (kind == OS39_PKT_COVER_HD) {
        if (plen < 21u) goto trunc;
        uint32_t tid  = os39_rd32(p);
        uint32_t cid  = os39_rd32(p + 4);
        uint16_t tlen = os39_rd16(p + 8);
        uint16_t w    = os39_rd16(p + 10);
        uint16_t h    = os39_rd16(p + 12);
        uint8_t  cidx = p[14];
        uint8_t  ccnt = p[15];
        uint32_t crc  = os39_rd32(p + 16);
        uint32_t dlen = plen - 20u;
        uint32_t off  = (uint32_t)cidx * OS39_COVER_HD_CHUNK;
        uint32_t end_max = (uint32_t)ccnt * OS39_COVER_HD_CHUNK;
        if ((uint32_t)tlen - 1u >= OS39_COVER_HD_MAX_BYTES ||
            (uint32_t)w - 64u > 192u || (uint32_t)h - 64u > 192u ||
            (uint32_t)ccnt - 1u >= OS39_COVER_HD_MAX_CHUNKS || cidx >= ccnt ||
            tlen > end_max || (uint32_t)tlen + OS39_COVER_HD_CHUNK <= end_max)
            goto trunc;
        uint32_t rem = (uint32_t)tlen - off;
        if (dlen != (rem > OS39_COVER_HD_CHUNK ? OS39_COVER_HD_CHUNK : rem)) goto trunc;
        if (!tid || !cid || (m->music.valid && tid != m->music.track_id)) return 1;
        if (m->hd_ready && m->hd_track_id == tid && m->hd_content_id == cid) goto ok;
        if (tid != m->hd_rx_track_id || cid != m->hd_rx_content_id ||
            tlen != m->hd_total_len || crc != m->hd_crc32) {
            m->hd_ready = 0u;
            m->hd_rx_track_id = tid;
            m->hd_rx_content_id = cid;
            m->hd_total_len = tlen;
            m->hd_w = w;
            m->hd_h = h;
            m->hd_crc32 = crc;
            m->hd_rx_mask = 0u;
        }
        uint8_t *hbuf = os39_meta_alloc_buf(&m->hd_buf, OS39_COVER_HD_MAX_BYTES, 352u * 1024u + OS39_COVER_HD_MAX_BYTES, 131072u);
        if (!hbuf) return 1;
        os39_cpy(hbuf + off, p + 20u, dlen);
        m->hd_rx_mask |= (1u << cidx);
        uint32_t full_mask = (1u << ccnt) - 1u;
        if ((m->hd_rx_mask & full_mask) == full_mask) {
            if (hbuf[0] == 0xFFu && hbuf[1] == 0xD8u && theme_crc32(hbuf, tlen) == crc) {
                m->hd_ready = 1u;
                m->hd_track_id = tid;
                m->hd_content_id = cid;
                m->hd_gen++;
                if (m->music.valid) m->music.last_rx_ms = now_ms;
                m->dirty = 1u;
            } else {
                m->hd_rx_mask = 0u;
                m->hd_crc_err++;
            }
        }
        goto ok;
    }

    return 0;
trunc:
    m->rx_reject_trunc++;
    return 0;
ok:
    m->rx_ok++;
    return 1;
}

static __attribute__((noinline)) void os39_meta_tick(uint32_t now_ms, int link_ok) {
    Os39MetaState *m = &g_meta;
    if (!link_ok) {
        if (m->nav.valid || m->music.valid ||
            m->nav.has_seq || m->music.has_seq || m->caps_negotiated)
            os39_meta_clear_all();
        return;
    }
    if (m->nav.valid && ((now_ms - m->nav.last_rx_ms) > OS39_META_TTL_MS)) {
        os39_meta_clear_nav();
        m->nav_ttl_clears++;
    }
    if (m->music.valid && ((now_ms - m->music.last_rx_ms) > OS39_MUSIC_TTL_MS)) {
        os39_meta_clear_music();
        m->music_ttl_clears++;
    }
    /* 1 Hz local progress advance ONLY while playing (paused stops ticker) */
    if (m->music.valid && m->music.play_state == OS39_PLAY_PLAYING && m->music.has_duration) {
        uint32_t el = now_ms - m->music.pos_anchor_ms;
        if (el >= 1000u) {
            uint32_t add = el / 1000u;
            m->music.pos_anchor_ms += add * 1000u;
            uint32_t np = (uint32_t)m->music.pos_s + add;
            if (np > m->music.dur_s) np = m->music.dur_s;
            if (np != m->music.pos_s) {
                m->music.pos_s = (uint16_t)np;
                m->dirty = 1u;
            }
        }
    }
}

static inline int os39_meta_nav_visible(void) {
    return g_meta.nav.valid && g_meta.nav.dir > OS39_NAV_NONE;
}

static inline int os39_meta_music_visible(void) {
    return g_meta.music.valid && !g_meta.nav_suppress_music;
}

#endif /* N3_OS39_META_H */
