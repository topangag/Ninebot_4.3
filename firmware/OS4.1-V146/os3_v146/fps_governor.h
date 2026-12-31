/*
 * ASUKA-OS3-V19 (V19-02): Adaptive Frame Rate Governor
 *
 * - Discrete verified tiers: 15, 24, 30, 45, 60 FPS.
 * - Supports one-key fallback to fixed tier (manual_fixed_fps > 0 never overridden).
 * - Steps down 1 tier on sustained render congestion (>=3 consecutive 500ms windows
 *   with consecutive slow samples or frame drops/conflicts); recovers 1 tier after 8 calm
 *   windows (4s) with gui_ms <= 12ms and 0 conflicts.
 * - Falls back to conservative tier (15 FPS static / 30 FPS active) when telemetry
 *   is interrupted. Never overrides CarWithin wallpaper_limit cap.
 */
#ifndef N3_FPS_GOVERNOR_H
#define N3_FPS_GOVERNOR_H

#include <stdint.h>

#define FPS_TIER_COUNT 5u
static const uint8_t FPS_TIERS[FPS_TIER_COUNT] = { 15u, 24u, 30u, 45u, 60u };

typedef struct {
    uint8_t  tier_idx;           /* Current adaptive tier index (0..4) */
    uint8_t  baseline_idx;       /* Target baseline tier index (0..4) */
    uint8_t  manual_fixed_fps;   /* 0 = adaptive; >0 = locked fixed FPS (one-key fallback) */
    uint8_t  cong_streak;
    uint8_t  calm_streak;
    uint32_t last_window_ms;
    uint32_t steps_down;
    uint32_t steps_up;
    uint32_t telemetry_fallbacks;
    uint32_t peak_gui_ms, window_peak, window_conflicts;
} FpsGovernorState;

#ifdef ASUKA_RT_HEAP
#define g_fps_gov_p ((FpsGovernorState *)g_rt[RT_fps_gov])
#define g_fps_gov (*g_fps_gov_p)
#else
static FpsGovernorState g_fps_gov = { .tier_idx = 4u, .baseline_idx = 4u };
#endif

static __attribute__((unused)) void fps_gov_set_fixed(uint8_t fps) {
    g_fps_gov.manual_fixed_fps = fps;
    g_fps_gov.cong_streak = 0u;
    g_fps_gov.calm_streak = 0u;
}

static __attribute__((noinline)) unsigned fps_gov_effective(unsigned cap_fps, int is_static) {
    unsigned base = g_fps_gov.manual_fixed_fps ? (unsigned)g_fps_gov.manual_fixed_fps
                                               : (unsigned)FPS_TIERS[g_fps_gov.tier_idx];
    if (is_static && !g_fps_gov.manual_fixed_fps && base > 15u) base = 15u;
    if (cap_fps && cap_fps < base) base = cap_fps;
    return base ? base : 15u;
}

static __attribute__((noinline)) void fps_gov_tick(
    uint32_t now_ms, uint32_t gui_ms, uint32_t conflicts, int telemetry_ok, int is_static)
{
    if (gui_ms > g_fps_gov.peak_gui_ms) g_fps_gov.peak_gui_ms = gui_ms;
    if (g_fps_gov.manual_fixed_fps) return;

    /* Single cold redraws should not lower the active tier. Sparse
       telemetry still counts, as do consecutive slow frames and conflicts. */
    static unsigned prior_ms;
    unsigned cost = now_ms-g_fps_gov.last_window_ms>=500u || prior_ms>gui_ms ? gui_ms:prior_ms;
    prior_ms=gui_ms;
    if(cost>g_fps_gov.window_peak)g_fps_gov.window_peak=cost;
    g_fps_gov.window_conflicts |= conflicts;
    if (!telemetry_ok) {
        g_fps_gov.window_peak=g_fps_gov.window_conflicts=0;
        uint8_t safe_idx = is_static ? 0u : 2u; /* 15 FPS static / 30 FPS active */
        if (g_fps_gov.tier_idx > safe_idx) {
            g_fps_gov.tier_idx = safe_idx;
            g_fps_gov.telemetry_fallbacks++;
        }
        g_fps_gov.cong_streak = 0u;
        g_fps_gov.calm_streak = 0u;
        g_fps_gov.last_window_ms = now_ms;
        return;
    }

    if ((now_ms - g_fps_gov.last_window_ms) < 500u) return;
    g_fps_gov.last_window_ms = now_ms;

    gui_ms=g_fps_gov.window_peak;
    conflicts=g_fps_gov.window_conflicts;
    g_fps_gov.window_peak=g_fps_gov.window_conflicts=0;
    if (gui_ms >= 22u || conflicts > 0u) {
        g_fps_gov.calm_streak = 0u;
        if (++g_fps_gov.cong_streak >= 3u) {
            g_fps_gov.cong_streak = 0u;
            if (g_fps_gov.tier_idx > 0u) {
                g_fps_gov.tier_idx--;
                g_fps_gov.steps_down++;
            }
        }
    } else if (gui_ms <= 12u) {
        g_fps_gov.cong_streak = 0u;
        if (++g_fps_gov.calm_streak >= 8u) {
            g_fps_gov.calm_streak = 0u;
            if (g_fps_gov.tier_idx < g_fps_gov.baseline_idx) {
                g_fps_gov.tier_idx++;
                g_fps_gov.steps_up++;
            }
        }
    } else {
        g_fps_gov.cong_streak = 0u;
        g_fps_gov.calm_streak = 0u;
    }
}

#endif /* N3_FPS_GOVERNOR_H */
