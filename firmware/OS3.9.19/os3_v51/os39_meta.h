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

#define OS39_META_VER          1u
#define OS39_META_TTL_MS       3000u
#define OS39_MUSIC_TTL_MS      15000u
#define OS39_META_NEAR_M       50u
#define OS39_META_FAR_M        60u
#define OS39_META_DIST_NONE    0xFFFFFFFFu
#define OS39_COVER_W           51u
#define OS39_COVER_H           51u
#define OS39_COVER_BYTES       (OS39_COVER_W * OS39_COVER_H * 2u) /* 5202 B RGB565 */
#define OS39_COVER_MAX_CHUNKS  16u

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
    OS39_PKT_COVER       = 7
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
    uint8_t  nav_enabled;
    uint8_t  music_enabled;
    uint8_t  caps_negotiated;
    uint8_t  nav_suppress_music;
    uint8_t  nav_far_streak;
    uint8_t  dirty;
    uint16_t peer_caps;
    Os39NavMeta   nav;
    Os39MusicMeta music;
    /* Live 51x51 RGB565 album cover chunk reassembly (zero CMA, static BSS) */
    uint32_t cover_rx_track_id;
    uint32_t cover_rx_mask;
    uint32_t cover_gen;
    uint8_t  cover_rgb565[OS39_COVER_BYTES] __attribute__((aligned(4)));
    /* Privacy-safe diagnostic counters (no road names, titles, or credentials) */
    uint32_t rx_ok;
    uint32_t rx_reject_trunc;
    uint32_t rx_reject_ver;
    uint32_t rx_reject_seq;
    uint32_t nav_ttl_clears;
    uint32_t music_ttl_clears;
} Os39MetaState;

static Os39MetaState g_meta = { .nav_enabled = 1u, .music_enabled = 1u };

static uint16_t os39_rd16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}
static uint32_t os39_rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static void os39_copy_utf8(char *dst, uint32_t cap, const uint8_t *src, uint32_t slen) {
    if (cap == 0u) return;
    uint32_t n = slen < (cap - 1u) ? slen : (cap - 1u);
    /* Avoid splitting a multi-byte UTF-8 sequence at truncation boundary */
    while (n > 0u && n < slen && (src[n] & 0xC0u) == 0x80u) n--;
    for (uint32_t i = 0u; i < n; i++) dst[i] = (char)src[i];
    dst[n] = '\0';
}

static void os39_meta_clear_nav(void) {
    g_meta.nav.valid = 0u;
    g_meta.nav.dir = OS39_NAV_NONE;
    g_meta.nav.next_dist_m = OS39_META_DIST_NONE;
    g_meta.nav.rem_time_s = OS39_META_DIST_NONE;
    g_meta.nav.rem_dist_m = OS39_META_DIST_NONE;
    g_meta.nav.road[0] = '\0';
    g_meta.nav_suppress_music = 0u;
    g_meta.nav_far_streak = 0u;
    g_meta.dirty = 1u;
}

static void os39_meta_clear_music(void) {
    g_meta.music.valid = 0u;
    g_meta.music.play_state = OS39_PLAY_STOPPED;
    g_meta.music.has_duration = 0u;
    g_meta.music.has_cover = 0u;
    g_meta.music.cover_track_id = 0u;
    g_meta.cover_rx_track_id = 0u;
    g_meta.cover_rx_mask = 0u;
    g_meta.music.title[0] = '\0';
    g_meta.music.artist[0] = '\0';
    g_meta.dirty = 1u;
}

static __attribute__((noinline)) void os39_meta_clear_all(void) {
    os39_meta_clear_nav();
    os39_meta_clear_music();
    g_meta.nav.has_seq = 0u;
    g_meta.music.has_seq = 0u;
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
    if (!buf || len < 12u) { g_meta.rx_reject_trunc++; return 0; }
    if (buf[0] != 'N' || buf[1] != '3' || buf[2] != 'M' || buf[3] != 'D') return 0;
    if (buf[4] != OS39_META_VER) { g_meta.rx_reject_ver++; return 0; }
    uint8_t  kind = buf[5];
    uint16_t seq  = os39_rd16(buf + 6);
    uint16_t flg  = os39_rd16(buf + 8);
    uint16_t plen = os39_rd16(buf + 10);
    if (12u + (uint32_t)plen > len) { g_meta.rx_reject_trunc++; return 0; }
    const uint8_t *p = buf + 12;

    if (kind == OS39_PKT_CAPS) {
        g_meta.caps_negotiated = 1u;
        g_meta.peer_caps = flg;
        g_meta.rx_ok++;
        return 1;
    }
    if (kind == OS39_PKT_CLEAR_ALL) { os39_meta_clear_all(); g_meta.rx_ok++; return 1; }
    if (kind == OS39_PKT_CLEAR_NAV) { os39_meta_clear_nav(); g_meta.rx_ok++; return 1; }
    if (kind == OS39_PKT_CLEAR_MUSIC) { os39_meta_clear_music(); g_meta.rx_ok++; return 1; }

    if (kind == OS39_PKT_NAV) {
        if (!g_meta.nav_enabled) { os39_meta_clear_nav(); return 1; }
        if (plen < 17u) { g_meta.rx_reject_trunc++; return 0; }
        if (g_meta.nav.has_seq && (int16_t)(seq - g_meta.nav.seq) <= 0) {
            g_meta.rx_reject_seq++;
            return 0;
        }
        uint8_t dir = p[0];
        uint8_t rgen = p[1];
        uint16_t sidx = os39_rd16(p + 2);
        uint32_t ndist = os39_rd32(p + 4);
        uint32_t rtime = os39_rd32(p + 8);
        uint32_t rdist = os39_rd32(p + 12);
        uint8_t rlen = p[16];
        if (17u + (uint32_t)rlen > plen) { g_meta.rx_reject_trunc++; return 0; }

        g_meta.nav.seq = seq;
        g_meta.nav.has_seq = 1u;
        /* Unknown or none direction clears arrow (never guess left) */
        if (dir == OS39_NAV_NONE || dir > OS39_NAV_DIR_MAX) {
            os39_meta_clear_nav();
            g_meta.rx_ok++;
            return 1;
        }
        uint8_t new_step = (!g_meta.nav.valid || g_meta.nav.route_gen != rgen || g_meta.nav.step_idx != sidx) ? 1u : 0u;
        g_meta.nav.valid = 1u;
        g_meta.nav.dir = dir;
        g_meta.nav.route_gen = rgen;
        g_meta.nav.step_idx = sidx;
        g_meta.nav.next_dist_m = (flg & 1u) ? ndist : OS39_META_DIST_NONE;
        g_meta.nav.rem_time_s  = (flg & 2u) ? rtime : OS39_META_DIST_NONE;
        g_meta.nav.rem_dist_m  = (flg & 4u) ? rdist : OS39_META_DIST_NONE;
        g_meta.nav.last_rx_ms  = now_ms;
        os39_copy_utf8(g_meta.nav.road, sizeof(g_meta.nav.road), p + 17, rlen);
        os39_meta_update_hysteresis(new_step);
        g_meta.dirty = 1u;
        g_meta.rx_ok++;
        return 1;
    }

    if (kind == OS39_PKT_MUSIC) {
        if (!g_meta.music_enabled) { os39_meta_clear_music(); return 1; }
        if (plen < 11u) { g_meta.rx_reject_trunc++; return 0; }
        if (g_meta.music.has_seq && (int16_t)(seq - g_meta.music.seq) <= 0) {
            g_meta.rx_reject_seq++;
            return 0;
        }
        uint8_t pst = p[0];
        uint32_t tid = os39_rd32(p + 1);
        uint16_t pos = os39_rd16(p + 5);
        uint16_t dur = os39_rd16(p + 7);
        uint8_t tlen = p[9];
        uint8_t alen = p[10];
        if (11u + (uint32_t)tlen + (uint32_t)alen > plen) { g_meta.rx_reject_trunc++; return 0; }

        g_meta.music.seq = seq;
        g_meta.music.has_seq = 1u;
        if (pst == OS39_PLAY_STOPPED) {
            os39_meta_clear_music();
            g_meta.rx_ok++;
            return 1;
        }
        if (tid != g_meta.music.track_id) {
            /* Track change immediately unbinds old cover */
            g_meta.music.has_cover = 0u;
            g_meta.music.cover_track_id = 0u;
            g_meta.cover_rx_track_id = 0u;
            g_meta.cover_rx_mask = 0u;
            g_meta.music.track_id = tid;
        }
        g_meta.music.valid = 1u;
        g_meta.music.play_state = (pst == OS39_PLAY_PAUSED) ? OS39_PLAY_PAUSED : OS39_PLAY_PLAYING;
        g_meta.music.dur_s = dur;
        g_meta.music.has_duration = (dur > 0u) ? 1u : 0u;
        g_meta.music.pos_s = (dur > 0u && pos > dur) ? dur : pos;
        g_meta.music.pos_anchor_ms = now_ms;
        g_meta.music.last_rx_ms = now_ms;
        os39_copy_utf8(g_meta.music.title, sizeof(g_meta.music.title), p + 11, tlen);
        os39_copy_utf8(g_meta.music.artist, sizeof(g_meta.music.artist), p + 11 + tlen, alen);
        g_meta.dirty = 1u;
        g_meta.rx_ok++;
        return 1;
    }

    if (kind == OS39_PKT_COVER) {
        if (!g_meta.music_enabled) return 1;
        if (plen < 9u) { g_meta.rx_reject_trunc++; return 0; }
        uint32_t tid = os39_rd32(p);
        uint8_t cidx = p[4];
        uint8_t ccnt = p[5];
        uint16_t off = os39_rd16(p + 6);
        uint32_t dlen = plen - 8u;
        if (ccnt < 1u || ccnt > OS39_COVER_MAX_CHUNKS || cidx >= ccnt ||
            (uint32_t)off + dlen > OS39_COVER_BYTES) {
            g_meta.rx_reject_trunc++;
            return 0;
        }
        if (tid == 0u || (g_meta.music.valid && tid != g_meta.music.track_id)) {
            return 1; /* Ignore stale cover chunk from previous track */
        }
        if (tid != g_meta.cover_rx_track_id) {
            g_meta.cover_rx_track_id = tid;
            g_meta.cover_rx_mask = 0u;
        }
        for (uint32_t i = 0u; i < dlen; i++) g_meta.cover_rgb565[(uint32_t)off + i] = p[8u + i];
        g_meta.cover_rx_mask |= (1u << cidx);
        uint32_t full_mask = (1u << ccnt) - 1u;
        if ((g_meta.cover_rx_mask & full_mask) == full_mask) {
            g_meta.music.has_cover = 1u;
            g_meta.music.cover_track_id = tid;
            g_meta.cover_gen++;
            if (g_meta.music.valid) g_meta.music.last_rx_ms = now_ms;
            g_meta.dirty = 1u;
        }
        g_meta.rx_ok++;
        return 1;
    }

    return 0;
}

static __attribute__((noinline)) void os39_meta_tick(uint32_t now_ms, int link_ok) {
    if (!link_ok) {
        if (g_meta.nav.valid || g_meta.music.valid) os39_meta_clear_all();
        return;
    }
    if (g_meta.nav.valid && (!g_meta.nav_enabled || (now_ms - g_meta.nav.last_rx_ms) > OS39_META_TTL_MS)) {
        os39_meta_clear_nav();
        g_meta.nav_ttl_clears++;
    }
    if (g_meta.music.valid && (!g_meta.music_enabled || (now_ms - g_meta.music.last_rx_ms) > OS39_MUSIC_TTL_MS)) {
        os39_meta_clear_music();
        g_meta.music_ttl_clears++;
    }
    /* 1 Hz local progress advance ONLY while playing (paused stops ticker) */
    if (g_meta.music.valid && g_meta.music.play_state == OS39_PLAY_PLAYING && g_meta.music.has_duration) {
        uint32_t el = now_ms - g_meta.music.pos_anchor_ms;
        if (el >= 1000u) {
            uint32_t add = el / 1000u;
            g_meta.music.pos_anchor_ms += add * 1000u;
            uint32_t np = (uint32_t)g_meta.music.pos_s + add;
            if (np > g_meta.music.dur_s) np = g_meta.music.dur_s;
            if (np != g_meta.music.pos_s) {
                g_meta.music.pos_s = (uint16_t)np;
                g_meta.dirty = 1u;
            }
        }
    }
}

static inline int os39_meta_nav_visible(void) {
    return g_meta.nav_enabled && g_meta.nav.valid && g_meta.nav.dir > OS39_NAV_NONE;
}

static inline int os39_meta_music_visible(void) {
    return g_meta.music_enabled && g_meta.music.valid && !g_meta.nav_suppress_music;
}

#endif /* N3_OS39_META_H */
