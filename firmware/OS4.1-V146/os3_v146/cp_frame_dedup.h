/* V85: only exact matches may be skipped. */
#ifndef ASUKA_OS3_CP_FRAME_DEDUP_H
#define ASUKA_OS3_CP_FRAME_DEDUP_H

#include <stdint.h>

#define CP_DEDUP_STRIDE_WORDS 11u /* 22 px RGB565; gcd(240, 11) == 1 -> zero periodic column blind spots */

static inline int cp_frame_is_dup_fast(const uint32_t *s32, const uint32_t *old, uint32_t words) {
    if (!old || !s32 || words < 240u) return 0;
    /* O(1) pre-checks: corners, center, edges */
    if (s32[0] != old[0] || s32[239] != old[239] ||
        s32[words >> 1] != old[words >> 1] ||
        s32[words - 240u] != old[words - 240u] ||
        s32[words - 1u] != old[words - 1u]) {
        return 0;
    }
    /* Contiguous loads, early exit for scrolling, no sparse false positives. */
    uint32_t i=0;
    for (; i+4u<=words; i+=4u) {
        if (((s32[i]^old[i]) | (s32[i+1]^old[i+1]) |
             (s32[i+2]^old[i+2]) | (s32[i+3]^old[i+3])) != 0u) return 0;
    }
    for (;i<words;i++) if (s32[i]!=old[i]) return 0;
    return 1;
}

typedef enum {
    CP_DROP_DUP   = 0,
    CP_DROP_STALE = 1,
    CP_DROP_BUSY  = 2,
    CP_DROP_BAND  = 3,
    CP_DROP_OOM   = 4
} CpDropReason;

typedef struct {
    uint32_t frames_in;
    uint32_t frames_shown;
    uint32_t drop_dup;
    uint32_t drop_stale;
    uint32_t drop_busy;
    uint32_t drop_band;
    uint32_t drop_oom;
    uint32_t last_shown_ms;
    uint16_t max_copy_ms;
    uint16_t max_wait_ms;
    uint16_t max_sync_ms;
    uint16_t max_stall_ms;
    uint16_t first_frame_ms;
    uint16_t interval_gt33;
    uint16_t interval_gt50;
    uint16_t pad;
} CpLatencyStats;

#ifdef ASUKA_RT_HEAP
#define g_cp_lat_p ((CpLatencyStats *)g_rt[RT_cp_lat])
#define g_cp_lat (*g_cp_lat_p)
#else
static CpLatencyStats g_cp_lat;
#endif

static inline void cp_lat_reset(CpLatencyStats *st) {
    volatile uint32_t *p = (volatile uint32_t *)st;
    for (uint32_t i = 0u; i < sizeof(*st) / 4u; i++) p[i] = 0u;
}

static inline void cp_lat_record_drop(CpLatencyStats *st, CpDropReason r) {
    st->frames_in++;
    switch (r) {
        case CP_DROP_DUP:   st->drop_dup++;   break;
        case CP_DROP_STALE: st->drop_stale++; break;
        case CP_DROP_BUSY:  st->drop_busy++;  break;
        case CP_DROP_BAND:  st->drop_band++;  break;
        case CP_DROP_OOM:   st->drop_oom++;   break;
    }
}

static inline void cp_lat_record_shown(
    CpLatencyStats *st, uint32_t now_ms, uint32_t enter_ms,
    uint32_t copy_ms, uint32_t wait_ms, uint32_t sync_ms) {
    st->frames_in++;
    st->frames_shown++;
    if (st->frames_shown == 1u && now_ms >= enter_ms) {
        uint32_t ff = now_ms - enter_ms;
        st->first_frame_ms = (uint16_t)(ff > 65535u ? 65535u : ff);
    }
    if (st->last_shown_ms && now_ms >= st->last_shown_ms) {
        uint32_t dt = now_ms - st->last_shown_ms;
        if (dt > st->max_stall_ms) st->max_stall_ms = (uint16_t)(dt > 65535u ? 65535u : dt);
        if (dt > 33u) st->interval_gt33++;
        if (dt > 50u) st->interval_gt50++;
    }
    st->last_shown_ms = now_ms;
    if (copy_ms > st->max_copy_ms) st->max_copy_ms = (uint16_t)(copy_ms > 65535u ? 65535u : copy_ms);
    if (wait_ms > st->max_wait_ms) st->max_wait_ms = (uint16_t)(wait_ms > 65535u ? 65535u : wait_ms);
    if (sync_ms > st->max_sync_ms) st->max_sync_ms = (uint16_t)(sync_ms > 65535u ? 65535u : sync_ms);
}

#endif /* ASUKA_OS3_CP_FRAME_DEDUP_H */
