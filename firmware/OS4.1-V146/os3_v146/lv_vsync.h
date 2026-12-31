#pragma once
#include <stdint.h>
#include "v141_fence.h"

/* V133: Hardware VSYNC synchronization for stock 1945 non-rotated LVGL flush.
 *
 * Stock 1945 lv_aic_fb_flush (0x401AC978..0x401AC9AA) calls:
 *   1. aicos_dcache_clean_range(buf_act->data, aligned_fb_size)
 *   2. mpp_fb_ioctl(mpp_fb, AICFB_POWERON=0x4680, NULL)
 *   3. mpp_fb_ioctl(mpp_fb, AICFB_PAN_DISPLAY=0x4643, &buf_id)
 *   4. (MISSING!) AICFB_WAIT_FOR_VSYNC=0x4620 -> returns lv_display_flush_ready() immediately.
 *
 * Without waiting for VSYNC after PAN_DISPLAY, LVGL immediately flips buf_act back to the
 * framebuffer that DE is still scanning out and overwrites dirty rects through the 32 KiB
 * write-back D-Cache, potentially causing scan conflicts (not proven on hardware).
 *
 * Hook site: 0x401AC9A2..0x401AC9A9 (8 bytes) replaces:
 *   addi a1, s2, 0x643 ; jal 0x401cfc6a
 * with a direct RV32I call to asuka_lv_pan_vsync(a0=mpp_fb, a1=unused, a2=&buf_id).
 */

__attribute__((used)) uint32_t g_lv_vsync_wait_ms;
__attribute__((used)) uint32_t g_lv_vsync_flushes;
__attribute__((used)) uint32_t g_lv_vsync_timeouts;
__attribute__((used)) uint8_t  g_lv_last_submit_id;
__attribute__((used)) uint8_t  g_lv_last_scanout_id;

/* PAN return is ABI-visible. A wait result is separate and cannot prove
 * physical retirement. Skipped waits never advance the confirmed ID. */
enum { VS_UNKNOWN, VS_WAIT_OK, VS_TIMEOUT, VS_PAN_ERROR, VS_BYPASS };
#if V140_DIAG || V140_STATUS
static uint8_t vs_result;
#endif
#ifndef LV_VSYNC_TEST
#define LV_VSYNC_IOCTL(fb, cmd, arg) ((int32_t (*)(void *, uint32_t, void *))0x401CFC6Au)((fb), (cmd), (arg))
#define LV_VSYNC_DE_READY() ( \
    ASUKA_G_AIC_DE && \
    *(volatile uint32_t *)ASUKA_G_AIC_DE == ASUKA_DE_BASE_ADDR && \
    ((*(volatile uint32_t *)(uintptr_t)(ASUKA_DE_BASE_ADDR + 0x1D0u)) & 1u) && \
    ((*(volatile uint32_t *)(uintptr_t)(ASUKA_DE_BASE_ADDR + 0x1D4u)) & 1u))
#define LV_VSYNC_CARPLAY_ACTIVE() (g_de_dual.vi_active || g_de_dual.direct_hooked)
#define LV_VSYNC_NOW_MS() N3_RT_TICK_MS
#endif

__attribute__((used, noinline))
int32_t asuka_lv_pan_vsync(void *mpp_fb, uint32_t unused_a1, void *buf_id) {
    (void)unused_a1;
    uint8_t bid = buf_id ? (uint8_t)(*(const uint32_t *)buf_id & 0xFFu) : 0xFFu;
    g_lv_last_submit_id = bid;
    int32_t rc = LV_VSYNC_IOCTL(mpp_fb, 0x4643u, buf_id);
#if V140_DIAG || V140_STATUS
    vs_result = rc ? VS_PAN_ERROR : VS_BYPASS;
#endif
    if (rc == 0 && !LV_VSYNC_CARPLAY_ACTIVE() && LV_VSYNC_DE_READY()) {
        uint32_t t0 = LV_VSYNC_NOW_MS();
        int32_t vrc = LV_VSYNC_IOCTL(mpp_fb, 0x4620u, (void *)0);
        /* No confirmed completion while the driver is still armed. */
        if(!vrc && v141_pending()){
            /* A late IRQ can leave one wake queued (4014841a/40148462).
             * Consume it with at most one stock wait. Never retry a timeout. */
            ++vs_early;
            vrc=LV_VSYNC_IOCTL(mpp_fb,0x4620u,(void *)0);
            if(v141_pending()) vrc=-1;
        }
        uint32_t waited = LV_VSYNC_NOW_MS() - t0;
        g_lv_vsync_wait_ms += waited;
        g_lv_vsync_flushes++;
#if V140_DIAG || V140_STATUS
        vs_result = vrc ? VS_TIMEOUT : VS_WAIT_OK;
#endif
        if (vrc != 0) g_lv_vsync_timeouts++;
        else g_lv_last_scanout_id = bid;
    }
#if !V140_STATUS
    else if (rc == 0) {
        g_lv_last_scanout_id = bid;
    }
#endif
    return rc;
}

static inline uint32_t lv_vsync_adjust_gui_spent(uint32_t raw_ms, uint32_t waited_ms) {
    return (raw_ms > waited_ms) ? (raw_ms - waited_ms) : 0u;
}
