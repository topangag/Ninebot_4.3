/*
 * ASUKA-OS3-V6 — True 60 FPS 24-Frame Xiaomi-Style LED Dot-Matrix Tunnel FX
 *
 * - NO speed floor: triggers on ANY hard acceleration (from 0 km/h launch upward).
 * - True 60 FPS frame step (1 of 24 seamless frames every 16ms).
 * - Snappy deceleration cutoff: dv < 0 immediately clears accel_ema and fades out in ~125ms;
 *   coasting (dv == 0) fades out cleanly in ~250ms (zero sluggish tail!).
 */
#ifndef ASUKA_OS3_WARP_FX_H
#define ASUKA_OS3_WARP_FX_H

#include <stdint.h>

#define ASUKA_TUNNEL_FRAMES       24u
#define ASUKA_WARP_ACCEL_THR_X10  60    /* 6.0 km/h/s (~1.67 m/s^2) */
#define ASUKA_WARP_SUSTAIN_MS     100u

typedef struct {
    uint8_t  active;
    uint8_t  intensity;     /* 0..248 alpha */
    uint8_t  frame_idx;     /* 0..23 seamless 60fps tunnel frame */
    uint8_t  phase_acc;     /* 16ms tick accumulator */
    uint8_t  decel;         /* 1 when decelerating (fast 125ms fade-out) */
    uint32_t sustain_start_ms;
    uint32_t last_sample_ms;
    uint32_t last_step_ms;
    int32_t  last_speed01;
    int32_t  accel_ema;     /* smoothed 0.1 km/h per second */
} AsukaWarpState;

static AsukaWarpState g_warp_fx;

static void warp_fx_reset(AsukaWarpState *w) {
    w->active = 0u;
    w->intensity = 0u;
    w->decel = 0u;
    w->sustain_start_ms = 0u;
    w->last_sample_ms = 0u;
    w->accel_ema = 0;
}

static int warp_fx_update(AsukaWarpState *w, uint32_t now_ms, int32_t speed01, int spd_valid, int32_t pwr_w, int allowed) {
    if (!allowed || !spd_valid) { warp_fx_reset(w); return 0; }

    int sharp_launch = 0;
    if (!w->last_sample_ms) {
        w->last_sample_ms = w->last_step_ms = now_ms;
        w->last_speed01 = speed01;
    } else if ((now_ms - w->last_sample_ms) >= 80u) {
        uint32_t sdt = now_ms - w->last_sample_ms;
        int32_t dv = speed01 - w->last_speed01;
        if (sdt <= 400u) {
            if (dv < 0) {
                /* Decelerating -> immediately drop accel_ema to 0 & trigger fast fade-out */
                w->accel_ema = 0;
                w->decel = 1u;
            } else {
                w->decel = 0u;
                if (dv >= 30) sharp_launch = 1;
                w->accel_ema = (dv == 0) ? (w->accel_ema >> 2) : ((w->accel_ema + dv * 10) >> 1);
            }
        } else {
            w->accel_ema = 0;
            w->decel = 0u;
        }
        w->last_sample_ms = now_ms;
        w->last_speed01 = speed01;
    }

    int cond = !w->decel && (sharp_launch || (w->accel_ema >= ASUKA_WARP_ACCEL_THR_X10) ||
                             (pwr_w >= 1800 && w->accel_ema >= 15));

    uint32_t dt = now_ms - w->last_step_ms;
    if (dt > 100u) dt = 100u;
    w->last_step_ms = now_ms;

    if (cond) {
        if (!w->sustain_start_ms) w->sustain_start_ms = now_ms;
        if (sharp_launch || (now_ms - w->sustain_start_ms) >= ASUKA_WARP_SUSTAIN_MS) {
            w->active = 1u;
            int32_t cur = (int32_t)w->intensity + (int32_t)(dt ? dt : 1u);
            w->intensity = (uint8_t)(cur > 248 ? 248 : cur);
        }
    } else {
        w->sustain_start_ms = 0u;
        /* Snappy cutoff: ~125ms on deceleration (dt*2), ~250ms on coasting (dt) */
        uint32_t dec = w->decel ? (dt << 1) : dt;
        if (!dec) dec = 1u;
        w->intensity = (w->intensity > dec) ? (uint8_t)(w->intensity - dec) : 0u;
        if (!w->intensity) w->active = 0u;
    }
    if (!w->intensity) return 0;

    uint32_t acc = (uint32_t)w->phase_acc + dt;
    while (acc >= 16u) {
        if (++w->frame_idx >= ASUKA_TUNNEL_FRAMES) w->frame_idx = 0u;
        acc -= 16u;
    }
    w->phase_acc = (uint8_t)acc;
    return 1;
}

#endif /* ASUKA_OS3_WARP_FX_H */
