/* V83 (OS3.9.51): Unified Home 60 FPS frame-interval accounting, GE2D vs CPU cost tracking,
 * and dirty-rect ROI coalescer for partial refresh. Never claims visible 60 FPS from submit counts alone. */
#ifndef ASUKA_OS3_HOME_PERF_ROI_H
#define ASUKA_OS3_HOME_PERF_ROI_H

#include <stdint.h>

#define HOME_FB_W 480u
#define HOME_FB_H 272u
#define HOME_FB_PIXELS (HOME_FB_W * HOME_FB_H)
#define HOME_ROI_FULL_THRESH_PX ((HOME_FB_PIXELS * 55u) / 100u) /* >55% area -> full redraw */

typedef struct {
    int16_t x0, y0, x1, y1;
    uint8_t dirty;
} HomeDirtyRect;

typedef struct {
    uint32_t src_frames;
    uint32_t composed_frames;
    uint32_t submitted_frames;
    uint32_t visible_swaps;
    uint32_t static_skips;
    uint32_t roi_partial_ops;
    uint32_t full_redraw_ops;
    uint32_t ge2d_ops;
    uint32_t cpu_fallback_ops;
    uint32_t dt_gt33_cnt;
    uint32_t dt_gt50_cnt;
    uint32_t last_submit_ms;
    uint16_t max_interval_ms;
    uint8_t  visible_fps_measured; /* 0 on host/QEMU; only 1 with hardware VSYNC scanout proof */
    uint8_t  pad;
} HomePerfMeter;

#ifdef ASUKA_RT_HEAP
#define g_home_perf_p ((HomePerfMeter *)g_rt[RT_home_perf])
#define g_home_perf (*g_home_perf_p)
#else
static HomePerfMeter g_home_perf;
#endif

static inline void home_dirty_reset(HomeDirtyRect *r) {
    r->x0 = (int16_t)HOME_FB_W; r->y0 = (int16_t)HOME_FB_H;
    r->x1 = 0; r->y1 = 0; r->dirty = 0u;
}

static inline void home_dirty_add(HomeDirtyRect *r, int16_t x, int16_t y, int16_t w, int16_t h) {
    if (w <= 0 || h <= 0) return;
    int16_t x0 = x < 0 ? 0 : x;
    int16_t y0 = y < 0 ? 0 : y;
    int16_t x1 = (x + w > (int16_t)HOME_FB_W) ? (int16_t)HOME_FB_W : (int16_t)(x + w);
    int16_t y1 = (y + h > (int16_t)HOME_FB_H) ? (int16_t)HOME_FB_H : (int16_t)(y + h);
    if (x1 <= x0 || y1 <= y0) return;
    if (!r->dirty) { r->x0 = x0; r->y0 = y0; r->x1 = x1; r->y1 = y1; r->dirty = 1u; }
    else {
        if (x0 < r->x0) r->x0 = x0;
        if (y0 < r->y0) r->y0 = y0;
        if (x1 > r->x1) r->x1 = x1;
        if (y1 > r->y1) r->y1 = y1;
    }
}

static inline uint32_t home_dirty_area(const HomeDirtyRect *r) {
    if (!r->dirty || r->x1 <= r->x0 || r->y1 <= r->y0) return 0u;
    return (uint32_t)(r->x1 - r->x0) * (uint32_t)(r->y1 - r->y0);
}

static inline int home_dirty_use_partial(const HomeDirtyRect *r) {
    uint32_t area = home_dirty_area(r);
    return area > 0u && area <= HOME_ROI_FULL_THRESH_PX;
}

static __attribute__((unused, noinline)) void home_perf_record_tick(
    HomePerfMeter *m, uint32_t now_ms, int src_changed, int composed,
    int submitted, int used_ge2d, int used_partial, int swap_observed) {
    if (src_changed) m->src_frames++;
    if (!composed && !submitted) {
        m->static_skips++;
        return;
    }
    if (composed) m->composed_frames++;
    if (submitted) {
        m->submitted_frames++;
        if (m->last_submit_ms && now_ms >= m->last_submit_ms) {
            uint32_t dt = now_ms - m->last_submit_ms;
            if (dt > m->max_interval_ms) m->max_interval_ms = (uint16_t)(dt > 65535u ? 65535u : dt);
            if (dt > 33u) m->dt_gt33_cnt++;
            if (dt > 50u) m->dt_gt50_cnt++;
        }
        m->last_submit_ms = now_ms;
    }
    if (used_ge2d) m->ge2d_ops++;
    else m->cpu_fallback_ops++;
    if (used_partial) m->roi_partial_ops++;
    else m->full_redraw_ops++;
    if (swap_observed) m->visible_swaps++;
}

#endif /* ASUKA_OS3_HOME_PERF_ROI_H */
