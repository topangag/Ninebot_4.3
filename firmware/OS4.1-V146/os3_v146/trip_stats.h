/*
 * ASUKA-OS3.9 (M3): High-Precision Single-Ride Trip Statistics Engine
 *
 * - Exact 64-bit trapezoidal integration (no per-step truncation; rounding at display only).
 * - Elapsed average speed includes short stops (<= 300s); legacy trip_minutes() remains
 *   active riding time for custom themes.
 * - Signed net Wh/km distinguishes valid net regen (negative) from missing/suppressed data.
 * - Continuous stop >= 300s rolls back trailing pause and seals trip (timeout checked BEFORE
 *   movement). Power-off seals immediately so next ride never concatenates.
 * - Speed invalid breaks integration without bridging gap; coverage < 95% or dist < 500m
 *   suppresses unreliable averages.
 * - 16 rolling 2-minute (120s) trend buckets (32 min window) for Ring "This Ride" view.
 */
#ifndef N3_TRIP_STATS_H
#define N3_TRIP_STATS_H

#include <stdint.h>

enum {
    TRIP_IDLE   = 0,
    TRIP_ACTIVE = 1,
    TRIP_PAUSED = 2,
    TRIP_SEALED = 3
};

#define TRIP_MAX_GAP_MS       3000u
#define TRIP_PAUSE_END_MS     300000u /* 5 min stationary -> roll back & seal trip */
#define TRIP_MIN_WHKM_M       500u    /* Suppress Wh/km below 0.5 km */
#define TRIP_BUCKET_MS        120000u /* 2 minutes per trend bucket */
#define TRIP_BUCKET_COUNT     16u     /* 16 * 2 min = 32 min rolling window */
#define TRIP_WHKM_NO_DATA     (-32768)

typedef struct {
    int16_t wh_km10;    /* Signed 0.1 Wh/km, or TRIP_WHKM_NO_DATA */
    int16_t avg_spd01;  /* 0.1 km/h, or -1 if invalid */
    uint8_t valid;      /* bit0=spd_ok, bit1=wh_ok */
    uint8_t pad[3];
} TripBucket;

typedef struct {
    uint8_t  state;
    uint8_t  dist_estimated;
    uint8_t  energy_estimated;
    uint8_t  has_prev_spd;
    uint8_t  has_prev_pwr;
    uint8_t  bucket_head;     /* next write slot in buckets[16] */
    uint8_t  bucket_count;    /* finalized buckets (0..16) */
    uint8_t  pad0;

    uint32_t dist_mm;         /* Rounded integrated distance in mm (kept for compat) */
    uint32_t ride_ms;         /* Active moving time in ms (legacy trip_minutes) */
    uint32_t last_ms;         /* Last sample timestamp */
    uint32_t pause_since_ms;  /* Timestamp when current stationary pause began */
    uint32_t valid_samples;
    uint32_t total_samples;

    uint64_t dist_num2;       /* Exact sum of (prev_spd01 + spd01) * dt_ms; 72 units = 1 mm */
    int64_t  net_energy_num2; /* Exact signed sum of (prev_pwr + pwr) * dt_ms; 7200 = 1 mWh */
    uint64_t drive_num2;      /* Exact drive-only numerator */
    uint64_t regen_num2;      /* Exact regen-only numerator */
    uint32_t elapsed_ms;      /* Total trip elapsed ms including short stops */
    uint32_t spd_valid_ms;    /* Elapsed ms with valid speed integration */
    uint32_t pwr_valid_ms;    /* Elapsed ms with valid power integration */

    int32_t  prev_spd01;
    int32_t  prev_pwr_w;
    int32_t  max_speed01;
    int32_t  peak_power_w;
    uint32_t drive_uwh;       /* Rounded mWh (legacy compat) */
    uint32_t regen_uwh;       /* Rounded mWh (legacy compat) */
    int16_t  min_volt_dv;     /* -1 if none */
    int16_t  max_volt_dv;     /* -1 if none */

    /* Active 2-minute bucket accumulators */
    uint32_t b_dist_num2;
    int64_t  b_energy_num2;
    uint32_t b_elapsed_ms;
    uint32_t b_spd_ok_ms;
    uint32_t b_pwr_ok_ms;
    TripBucket buckets[TRIP_BUCKET_COUNT];
} TripStatsState;

#ifdef ASUKA_RT_HEAP
#define g_trip_p ((TripStatsState *)g_rt[RT_trip])
#define g_trip (*g_trip_p)
#else
static TripStatsState g_trip;
#endif

static __attribute__((noinline)) void trip_reset(void) {
    TripStatsState *t = &g_trip;
#ifdef ASUKA_RT_HEAP
    fx_zero(t, sizeof(*t));
#else
    uint8_t *p = (uint8_t *)t;
    for (unsigned i = 0; i < sizeof(*t); i++) p[i] = 0u;
#endif
    t->state = TRIP_IDLE;
    t->dist_estimated = 1u;
    t->energy_estimated = 1u;
    t->min_volt_dv = -1;
    t->max_volt_dv = -1;
}

static __attribute__((noinline)) uint32_t trip_u64_div(uint64_t num, uint64_t den) {
    if (den == 0u) return 0u;
    uint64_t q = 0u, bit = 1u;
    while (den < num && (den >> 63) == 0u) { den <<= 1; bit <<= 1; }
    while (bit) {
        if (num >= den) { num -= den; q |= bit; }
        den >>= 1;
        bit >>= 1;
    }
    return (q > 0xFFFFFFFFu) ? 0xFFFFFFFFu : (uint32_t)q;
}

static __attribute__((noinline)) int32_t trip_s64_div_round(int64_t num, uint64_t den) {
    if (den == 0u) return 0;
    int neg = 0;
    uint64_t anum;
    if (num < 0) { neg = 1; anum = (uint64_t)(-(num + 1)) + 1u; }
    else anum = (uint64_t)num;
    uint32_t q = trip_u64_div(anum + (den >> 1), den);
    return neg ? -(int32_t)q : (int32_t)q;
}

static __attribute__((noinline)) TripBucket trip_eval_bucket(
    uint64_t d2, int64_t e2, uint32_t el_ms, uint32_t spd_ms, uint32_t pwr_ms)
{
    TripBucket b;
    b.wh_km10 = TRIP_WHKM_NO_DATA;
    b.avg_spd01 = -1;
    b.valid = 0u;
    b.pad[0] = b.pad[1] = b.pad[2] = 0u;
    if (el_ms > 0u && spd_ms * 100u >= el_ms * 50u) {
        uint32_t spd01 = trip_u64_div(d2 + (uint64_t)el_ms, 2u * (uint64_t)el_ms);
        if (spd01 > 3000u) spd01 = 3000u;
        b.avg_spd01 = (int16_t)spd01;
        b.valid |= 1u;
    }
    if (d2 >= 720000u && el_ms > 0u && pwr_ms * 100u >= el_ms * 50u) {
        int32_t val = trip_s64_div_round(e2 * 100, d2);
        if (val > 9999) val = 9999;
        if (val < -9999) val = -9999;
        b.wh_km10 = (int16_t)val;
        b.valid |= 2u;
    }
    return b;
}

static __attribute__((noinline)) void trip_flush_bucket(void) {
    TripStatsState *t = &g_trip;
    if (t->b_elapsed_ms == 0u) return;
    t->buckets[t->bucket_head] = trip_eval_bucket(
        (uint64_t)t->b_dist_num2, t->b_energy_num2,
        t->b_elapsed_ms, t->b_spd_ok_ms, t->b_pwr_ok_ms);
    t->bucket_head = (uint8_t)((t->bucket_head + 1u) % TRIP_BUCKET_COUNT);
    if (t->bucket_count < TRIP_BUCKET_COUNT) t->bucket_count++;
    t->b_dist_num2 = 0u;
    t->b_energy_num2 = 0;
    t->b_elapsed_ms = t->b_spd_ok_ms = t->b_pwr_ok_ms = 0u;
}

/* Snapshot at the first stationary sample, including the final deceleration.
 * Restore energy, coverage and trend buckets together, even after invalid samples. */
#ifdef PP_MALLOC
static TripStatsState *trip_at_stop_ptr;
static uint8_t trip_at_stop_valid;
static __attribute__((noinline)) void trip_copy(TripStatsState *dst, const TripStatsState *src) {
    for (unsigned i=0; i<sizeof(*dst); ++i)
        ((uint8_t *)dst)[i] = ((const uint8_t *)src)[i];
}
static __attribute__((noinline)) void trip_save_stop(void) {
    if (!trip_at_stop_ptr) trip_at_stop_ptr = (TripStatsState *)(uintptr_t)PP_MALLOC(sizeof(TripStatsState));
    if (trip_at_stop_ptr) { trip_copy(trip_at_stop_ptr, &g_trip); trip_at_stop_valid = 1u; }
}
static __attribute__((noinline)) void trip_seal(int rollback_pause) {
    TripStatsState *t = &g_trip;
    if (t->state != TRIP_ACTIVE && t->state != TRIP_PAUSED) return;
    if (rollback_pause && t->state == TRIP_PAUSED && trip_at_stop_ptr && trip_at_stop_valid)
        trip_copy(t, trip_at_stop_ptr);
    trip_at_stop_valid = 0u;
    t->state = TRIP_SEALED;
    t->has_prev_spd = 0u;
    t->has_prev_pwr = 0u;
}
#else
static TripStatsState trip_at_stop;
static __attribute__((noinline)) void trip_copy(TripStatsState *dst, const TripStatsState *src) {
    for (unsigned i=0; i<sizeof(*dst); ++i)
        ((uint8_t *)dst)[i] = ((const uint8_t *)src)[i];
}
static __attribute__((noinline)) void trip_save_stop(void) {
    trip_copy(&trip_at_stop, &g_trip);
}
static __attribute__((noinline)) void trip_seal(int rollback_pause) {
    TripStatsState *t = &g_trip;
    if (t->state != TRIP_ACTIVE && t->state != TRIP_PAUSED) return;
    if (rollback_pause && t->state == TRIP_PAUSED) trip_copy(t, &trip_at_stop);
    t->state = TRIP_SEALED;
    t->has_prev_spd = 0u;
    t->has_prev_pwr = 0u;
}
#endif

static void trip_sync_compat(void) {
    TripStatsState *t = &g_trip;
    t->dist_mm = trip_u64_div(t->dist_num2 + 36u, 72u);
    t->drive_uwh = trip_u64_div(t->drive_num2 + 3600u, 7200u);
    t->regen_uwh = trip_u64_div(t->regen_num2 + 3600u, 7200u);
}

static __attribute__((noinline)) void trip_tick(
    uint32_t now_ms, int powered, int spd_valid, int speed01,
    int pwr_valid, int32_t pwr_w, int volt_dv)
{
    TripStatsState *t = &g_trip;
    if (!powered) {
        trip_seal(1);
        return;
    }

    if (speed01 < 0) speed01 = 0;

    /* If paused, ALWAYS check 300s timeout BEFORE processing movement */
    if (t->state == TRIP_PAUSED && (now_ms - t->pause_since_ms) >= TRIP_PAUSE_END_MS) {
        trip_seal(1);
    }

    t->total_samples++;
    if (!spd_valid) {
        if (t->state == TRIP_ACTIVE || t->state == TRIP_PAUSED) {
            uint32_t dt = now_ms - t->last_ms;
            t->last_ms = now_ms;
            if (dt > 0u && dt <= TRIP_MAX_GAP_MS) {
                t->elapsed_ms += dt;
                t->b_elapsed_ms += dt;
                if (t->b_elapsed_ms >= TRIP_BUCKET_MS) trip_flush_bucket();
            }
        }
        t->has_prev_spd = 0u;
        t->has_prev_pwr = 0u;
        return;
    }
    t->valid_samples++;

    int moving = (speed01 > 0);
    if (t->state == TRIP_IDLE || t->state == TRIP_SEALED) {
        if (!moving) return;
        trip_reset();
        t->state = TRIP_ACTIVE;
        t->last_ms = now_ms;
        t->prev_spd01 = speed01;
        t->has_prev_spd = 1u;
        t->max_speed01 = speed01;
        if (pwr_valid) {
            t->prev_pwr_w = pwr_w;
            t->has_prev_pwr = 1u;
            if (pwr_w > t->peak_power_w) t->peak_power_w = pwr_w;
        }
        if (volt_dv >= 0) {
            t->min_volt_dv = (int16_t)volt_dv;
            t->max_volt_dv = (int16_t)volt_dv;
        }
        return;
    }

    uint32_t dt = now_ms - t->last_ms;
    t->last_ms = now_ms;

    int prev_state = t->state;
    if (prev_state == TRIP_PAUSED && moving) {
        t->state = TRIP_ACTIVE;
    } else if (prev_state == TRIP_ACTIVE && !moving) {
        t->state = TRIP_PAUSED;
        t->pause_since_ms = now_ms;
    }

    if (dt == 0u || dt > TRIP_MAX_GAP_MS) {
        t->prev_spd01 = speed01;
        t->has_prev_spd = 1u;
        if (pwr_valid) { t->prev_pwr_w = pwr_w; t->has_prev_pwr = 1u; }
        else t->has_prev_pwr = 0u;
        if (prev_state == TRIP_ACTIVE && !moving) trip_save_stop();
        return;
    }

    t->elapsed_ms += dt;
    t->b_elapsed_ms += dt;

    if (t->has_prev_spd) {
        t->spd_valid_ms += dt;
        t->b_spd_ok_ms += dt;
        if (moving || t->prev_spd01 > 0) {
            if (t->state == TRIP_ACTIVE) t->ride_ms += dt;
            uint32_t d2 = (uint32_t)(t->prev_spd01 + speed01) * dt;
            t->dist_num2 += (uint64_t)d2;
            t->b_dist_num2 += d2;
        }
    }
    t->prev_spd01 = speed01;
    t->has_prev_spd = 1u;
    if (speed01 > t->max_speed01) t->max_speed01 = speed01;

    if (pwr_valid) {
        if (pwr_w > t->peak_power_w) t->peak_power_w = pwr_w;
        if (t->has_prev_pwr) {
            t->pwr_valid_ms += dt;
            t->b_pwr_ok_ms += dt;
            int64_t e2 = (int64_t)(t->prev_pwr_w + pwr_w) * (int64_t)dt;
            t->net_energy_num2 += e2;
            t->b_energy_num2 += e2;
            if (e2 > 0) t->drive_num2 += (uint64_t)e2;
            else if (e2 < 0) t->regen_num2 += (uint64_t)(-e2);
        }
        t->prev_pwr_w = pwr_w;
        t->has_prev_pwr = 1u;
    } else {
        t->has_prev_pwr = 0u;
    }

    if (volt_dv >= 0) {
        if (t->min_volt_dv < 0 || volt_dv < t->min_volt_dv) t->min_volt_dv = (int16_t)volt_dv;
        if (t->max_volt_dv < 0 || volt_dv > t->max_volt_dv) t->max_volt_dv = (int16_t)volt_dv;
    }

    if (t->b_elapsed_ms >= TRIP_BUCKET_MS) trip_flush_bucket();
    trip_sync_compat();
    if (prev_state == TRIP_ACTIVE && !moving) trip_save_stop();
}

static inline int32_t trip_distance_km10(void) {
    return (g_trip.state == TRIP_IDLE && g_trip.dist_num2 == 0u) ? -1 : (int32_t)(g_trip.dist_mm / 100000u);
}

static inline int32_t trip_minutes(void) {
    return (int32_t)(g_trip.ride_ms / 60000u);
}

static __attribute__((noinline)) int trip_elapsed_avg_speed01(int32_t *out_spd01) {
    if (g_trip.elapsed_ms < 1000u) return 0;
    if ((uint64_t)g_trip.spd_valid_ms * 100u < (uint64_t)g_trip.elapsed_ms * 95u) return 0;
    uint32_t v = trip_u64_div(g_trip.dist_num2 + (uint64_t)g_trip.elapsed_ms, 2u * (uint64_t)g_trip.elapsed_ms);
    if (out_spd01) *out_spd01 = (int32_t)v;
    return 1;
}

static __attribute__((noinline)) int trip_net_wh_per_km10(int32_t *out_wh10) {
    if (g_trip.dist_num2 < (uint64_t)TRIP_MIN_WHKM_M * 72000u || g_trip.elapsed_ms == 0u) return 0;
    uint64_t min_cov = (uint64_t)g_trip.elapsed_ms * 95u;
    if ((uint64_t)g_trip.spd_valid_ms * 100u < min_cov || (uint64_t)g_trip.pwr_valid_ms * 100u < min_cov) return 0;
    int32_t v = trip_s64_div_round(g_trip.net_energy_num2 * 100, g_trip.dist_num2);
    if (out_wh10) *out_wh10 = v;
    return 1;
}

/* Legacy non-negative accessor for backwards compatibility (-1 if unavailable) */
static inline int32_t trip_wh_per_km10(void) {
    int32_t v = 0;
    if (!trip_net_wh_per_km10(&v)) return -1;
    return (v < 0) ? 0 : v;
}

#endif /* N3_TRIP_STATS_H */
