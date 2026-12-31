#include <assert.h>
#include <stdio.h>
#include "home_perf_roi.h"
#include "home_clock.h"

int main(void) {
    /* 1. 60-second (60,000 ms) continuous-change 60 FPS simulation with GE2D ON vs OFF */
    HomePerfMeter ge_on = {0}, ge_off = {0};
    HomeClock clk_on = {0}, clk_off = {0};
    for (uint32_t ms = 0u; ms < 60000u; ms++) {
        if (!ms || home_wait(&clk_on, ms, 60u) == 0u) {
            home_commit(&clk_on, ms, 60u, ms == 0u);
            home_perf_record_tick(&ge_on, ms, 1, 1, 1, 1, 1, 0);
        }
        if (!ms || home_wait(&clk_off, ms, 60u) == 0u) {
            home_commit(&clk_off, ms, 60u, ms == 0u);
            home_perf_record_tick(&ge_off, ms, 1, 1, 1, 0, 0, 0);
        }
    }
    assert(ge_on.submitted_frames == 3600u && ge_on.dt_gt33_cnt == 0u && ge_on.dt_gt50_cnt == 0u);
    assert(ge_on.ge2d_ops == 3600u && ge_on.roi_partial_ops == 3600u && ge_on.visible_fps_measured == 0u);
    assert(ge_off.submitted_frames == 3600u && ge_off.cpu_fallback_ops == 3600u);

    /* 2. Static screen: 100% static skips, 0 redundant full redraws */
    HomePerfMeter stat = {0};
    for (uint32_t ms = 16u; ms <= 16000u; ms += 16u) {
        home_perf_record_tick(&stat, ms, 0, 0, 0, 0, 0, 0);
    }
    assert(stat.static_skips == 1000u && stat.submitted_frames == 0u && stat.full_redraw_ops == 0u);

    /* 3. Dirty-rect coalescing: small speed/SOC updates use partial ROI; large banner uses full */
    HomeDirtyRect r;
    home_dirty_reset(&r);
    home_dirty_add(&r, 180, 90, 120, 60);  /* speed digits */
    home_dirty_add(&r, 20, 220, 80, 30);   /* SOC badge */
    assert(home_dirty_use_partial(&r) == 1);
    assert(home_dirty_area(&r) == 280u * 160u); /* 44,800 px <= 71,808 px (55%) */

    home_dirty_add(&r, 0, 0, 480, 272);    /* full wallpaper change */
    assert(home_dirty_use_partial(&r) == 0);
    assert(home_dirty_area(&r) == HOME_FB_PIXELS);

    /* 4. Low source FPS (24 FPS wallpaper under 60 Hz UI) tracked separately */
    HomePerfMeter low = {0};
    HomeClock clk_src = {0};
    for (uint32_t ms = 0u; ms < 10000u; ms++) {
        if (!ms || home_wait(&clk_src, ms, 24u) == 0u) {
            home_commit(&clk_src, ms, 24u, ms == 0u);
            home_perf_record_tick(&low, ms, 1, 1, 1, 1, 0, 0);
        }
    }
    assert(low.src_frames == 240u && low.submitted_frames == 240u);

    printf("PASS V83 Home 60FPS & ROI: 60s_submits=%u gt33=%u static_skips=%u low24=%u visible_fps_measured=%u\n",
           ge_on.submitted_frames, ge_on.dt_gt33_cnt, stat.static_skips, low.src_frames, ge_on.visible_fps_measured);
    return 0;
}
