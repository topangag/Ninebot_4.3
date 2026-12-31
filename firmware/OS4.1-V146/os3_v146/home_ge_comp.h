/*
 * Asuka OS3.9.42 (V74): Main Wallpaper GE2D Offload + Hardware SCALER0/BLEND Compositor
 *
 * Implements docs/Asuka-OS3-GE2D主页动效设计文档.md Sections 3, 4, 5, 6:
 *   - "静态归 LVGL，动效归 GE2D":
 *     1. Main Wallpaper Offload (ASUKA_GE_CLIENT_WALLPAPER):
 *        When GE2D cap_mask == 0x1F (COPY|ROI|BLEND|SCALE|PSRAM, verified on real N3 V72/V73),
 *        drops any CMA ring.jpg cache entry, decodes ring.jpg ONCE via stock ve_open(),
 *        blits 480x272 RGB565 into guarded 32-byte-aligned System Heap PSRAM via GE2D BITBLT,
 *        and closes ve_open() immediately (reclaiming 382.5 KiB CMA with ZERO fragmentation!).
 *     2. Hardware SCALER0 + BLEND_CTRL Composition (ASUKA_GE_CLIENT_HOME_COMP):
 *        During Home entry zoom (1.08x->1.00x) and sidebar depth shrink/dim (1.00x<->0.92x,
 *        Alpha 1.00<->0.78), lazily allocates a temporary 480x272 RGB565 animation surface
 *        in guarded System Heap PSRAM, paces updates at the selected wallpaper rate,
 *        renders via hardware SCALER0 + BLEND_CTRL through asuka_ge2d_sched_submit(), and
 *        FREES the temporary animation buffer the instant the animation settles (0 B idle).
 *     3. Zero-Millisecond CarPlay / Alert / OTA Preemption:
 *        Registers asuka_home_ge_release() with ge2d_sched.h so CarPlay, emergency alerts,
 *        OTA, or faults detach and release ALL Home GE2D buffers synchronously in 0 ms.
 *     4. Section 6.2 LOG2 Page 224 Telemetry (via home_ge_stats.h included before diagnostics.h).
 */
#ifndef ASUKA_OS3_HOME_GE_COMP_H
#define ASUKA_OS3_HOME_GE_COMP_H

#include <stdint.h>
#include "home_ge_stats.h"

#define ASUKA_HOME_GE_FB_NONE     0u
#define ASUKA_HOME_GE_FB_OFF      1u
#define ASUKA_HOME_GE_FB_NO_HEAP  2u
#define ASUKA_HOME_GE_FB_DECODE   3u
#define ASUKA_HOME_GE_FB_GE_ERR   4u
#define ASUKA_HOME_GE_FB_PREEMPT  5u

#define ASUKA_HOME_GE_FULL_CAPS   (ASUKA_GE_CAP_COPY | ASUKA_GE_CAP_ROI | ASUKA_GE_CAP_BLEND | ASUKA_GE_CAP_SCALE | ASUKA_GE_CAP_PSRAM)
#ifndef ASUKA_GE_FL_SRC_CLEAN
#define ASUKA_GE_FL_SRC_CLEAN       (1u << 1)
#define ASUKA_GE_FL_DST_PRE_CLEAN   (1u << 2)
#define ASUKA_GE_FL_DST_NO_POST_INV (1u << 3)
#endif
#include "home_clock.h"
#ifdef ASUKA_HOME_GE_HOST_TEST
static unsigned home_rate=60u;
#endif

/* V75: no hardware completion proof after timeout. Retain DMA storage until reset. */
static int hge_pinned(const void *p){
#ifdef ASUKA_HOME_GE_HOST_TEST
    return asuka_ge2d_is_quarantined((uintptr_t)p);
#else
    return asuka_ge2d_is_quarantined((uint32_t)(uintptr_t)p);
#endif
}
/* The stock Home and a custom base are different LVGL objects.
 * Only the object that accepted the descriptor may release its storage. */
static lv_obj_t *hge_owner;
static uintptr_t g_hge_wp_raw;
static uint16_t *g_hge_wp_buf;
static uintptr_t g_hge_anim_raw;
static uint16_t *g_hge_anim_buf;
static int32_t   g_hge_last_scale = 1024;
static uint8_t   g_hge_last_opa = 255u, g_hge_last_igen;
static HomeClock hge_clock;

#ifndef ASUKA_RT_HEAP
static LvImgDsc g_hge_wp_dsc = {
    0x00001219u, 480u, 272u, 960u, 0u, 261120u, NULL, NULL
};
static LvImgDsc g_hge_anim_dsc = {
    0x00001219u, 480u, 272u, 960u, 0u, 261120u, NULL, NULL
};
#endif

#ifdef ASUKA_HOME_GE_HOST_TEST
#define ASUKA_HGE_FREE(p)  mock_hge_free(p)
#else
#define ASUKA_HGE_FREE(p)  PP_FREE((uint32_t)(p))
#endif

static uint16_t *asuka_hge_alloc_frame(uintptr_t *raw_out, uint32_t reserve_bytes) {
    const uint32_t bytes = 261120u;
    uint32_t pad = 64u, post_contig = 131072u;
#ifdef MR_SLOTS
    if (g_mem_reclaim_on) { pad = 32u; post_contig = 98304u; }
#endif
    uintptr_t raw = 0u;
#ifdef PP_OK
    if (!PP_OK(0, reserve_bytes + bytes + 128u, bytes + pad)) goto fail;
#else
    uint32_t q[4] = {0u, 0u, 0u, 0u};
    if (!pp_info(0, q) || q[2] < reserve_bytes + bytes + 128u || q[3] < bytes + pad) goto fail;
#endif
    raw = (uintptr_t)PP_MALLOC(bytes + pad);
    if (!raw) goto fail;
    uintptr_t aligned = (raw + 31u) & ~(uintptr_t)31u;
#ifndef ASUKA_HOME_GE_HOST_TEST
    if (raw < 0x404ac52cu || raw > 0x40660000u - bytes - pad) goto fail;
#endif
    /* Check fragmentation after the allocator has selected its block. */
#ifdef PP_OK
    if (!PP_OK(0, reserve_bytes, post_contig)) goto fail;
#else
    if (!pp_info(0,q) || q[2]<reserve_bytes || q[3]<post_contig) goto fail;
#endif
    *raw_out = raw;
    return (uint16_t *)aligned;
fail:
    if (raw) ASUKA_HGE_FREE(raw);
    g_hge_stats.fallbacks++;
    g_hge_stats.fb_reason = ASUKA_HOME_GE_FB_NO_HEAP;
    return NULL;
}

static void asuka_hge_sample_cma(void) {
    static uint8_t sampled;
    uint32_t cma[4] = {0u, 0u, 0u, 0u};
    if (pp_info(1, cma)) {
        uint16_t kb = (uint16_t)(cma[3] >> 10);
        if (!sampled || kb < g_hge_stats.cma_low_kb) g_hge_stats.cma_low_kb = kb;
        sampled=1;
    }
}

static void asuka_hge_free_anim_only(lv_obj_t *bg_img) {
    if (!g_hge_anim_raw) return;
    if (bg_img && lv_image_get_src(bg_img) == (const void *)&g_hge_anim_dsc) {
        lv_image_set_src(bg_img, g_hge_wp_buf ? (const void *)&g_hge_wp_dsc : NULL);
    }
    if(bg_img && lv_image_get_src(bg_img)==&g_hge_anim_dsc)return;
    lv_image_cache_drop(&g_hge_anim_dsc);
    if (!hge_pinned(g_hge_anim_buf)) ASUKA_HGE_FREE(g_hge_anim_raw);
    g_hge_anim_raw = 0u;
    g_hge_anim_buf = NULL;
    g_hge_anim_dsc.data = NULL;
    g_hge_stats.anim_live = 0u;
    g_hge_last_scale = 1024;
    g_hge_last_opa = 255u;
    hge_clock=(HomeClock){0};
}

/* Synchronous 0ms teardown called on CarPlay preemption, alerts, OTA, off-Home, or GE fault */
static void asuka_home_ge_release_obj(lv_obj_t *bg_img) {
    if(hge_owner)bg_img=hge_owner;
    asuka_hge_free_anim_only(bg_img);
    if(g_hge_anim_raw)return;
    if (g_hge_wp_raw) {
        if (bg_img && lv_image_get_src(bg_img) == (const void *)&g_hge_wp_dsc) {
            lv_image_set_src(bg_img, NULL);
        }
        if(bg_img && lv_image_get_src(bg_img)==&g_hge_wp_dsc)return;
        lv_image_cache_drop(&g_hge_wp_dsc);
        if (!hge_pinned(g_hge_wp_buf)) ASUKA_HGE_FREE(g_hge_wp_raw);
        g_hge_wp_raw = 0u;
        g_hge_wp_buf = NULL;
        g_hge_wp_dsc.data = NULL;
    }
    hge_owner=NULL;
    g_hge_stats.wp_ready = 0u;
    g_hge_stats.wp_tried = 0u;
}

static __attribute__((noinline)) void hge_init_op(
    AsukaGe2dOpDesc *op, uint8_t kind, void *dst, const void *src, uint16_t src_stride, uint8_t alpha, uint8_t fl
) {
    op->op = kind; op->dst_ptr = dst; op->dst_stride = 960u;
    op->src_ptr = src; op->src_stride = src_stride;
    op->src_x = op->src_y = op->dst_x = op->dst_y = 0u;
    op->src_w = op->dst_w = 480u; op->src_h = op->dst_h = 272u;
    op->color = 0u; op->src_fmt = ASUKA_GE_FMT_RGB565;
    op->alpha_mode = 1u; op->global_alpha = alpha; op->ck_en = fl;
}

/* Main Wallpaper GE2D Pass: decode ring.jpg once via ve_open, GE2D BITBLT to PSRAM, close CMA! */
static int asuka_home_ge_prepare_wallpaper(lv_obj_t *bg_img, const char *path) {
    if(!bg_img || !path)return 0;
    if(hge_owner && hge_owner!=bg_img)asuka_home_ge_release_obj(hge_owner);
    if(hge_owner && hge_owner!=bg_img)return 0;
    if (g_hge_wp_buf && g_hge_stats.wp_ready) {
        if (bg_img && lv_image_get_src(bg_img) != (const void *)&g_hge_wp_dsc &&
            lv_image_get_src(bg_img) != (const void *)&g_hge_anim_dsc) {
            lv_image_set_src(bg_img, &g_hge_wp_dsc);
        }
        return lv_image_get_src(bg_img)==&g_hge_wp_dsc || lv_image_get_src(bg_img)==&g_hge_anim_dsc;
    }
    if (g_hge_stats.wp_tried) return 0;
    if (!asuka_ge2d_sched_can_run(ASUKA_GE_CLIENT_WALLPAPER, ASUKA_HOME_GE_FULL_CAPS)) {
        return 0;
    }
    g_hge_stats.wp_tried = 1u;

    /* V74: Reclaim any LVGL CMA-cached ring.jpg BEFORE ve_open() to prevent double-decode & CMA fragmentation */
    if (path) lv_image_cache_drop(path);

    VeDecoder dec;
#ifdef ASUKA_RT_HEAP
    fx_zero(&dec, sizeof(dec));
#else
    uint8_t *dp = (uint8_t *)&dec;
    for (uint32_t i = 0u; i < sizeof(dec); i++) dp[i] = 0u;
#endif
    static const uint32_t args = 0x00010001u; /* no_cache=1 */
    int opened=ve_open(&dec,path,&args);
    const LvImgDsc *d = dec.decoded;
    if (!opened || !d || !ve_valid(d, 480u, 272u) || ((uintptr_t)d->data & 31u) || (d->stride & 3u)) {
        if (opened || d) ve_close(&dec);
        g_hge_stats.fallbacks++;
        g_hge_stats.fb_reason = ASUKA_HOME_GE_FB_DECODE;
        return 0;
    }
    uint32_t hge_reserve = 400u * 1024u;
#ifdef MR_SLOTS
    if (g_mem_reclaim_on) hge_reserve = 224u * 1024u;
#endif
    uint16_t *dst = asuka_hge_alloc_frame(&g_hge_wp_raw, hge_reserve);
    if (!dst) {
        ve_close(&dec);
        return 0;
    }

    AsukaGe2dOpDesc op;
    hge_init_op(&op, ASUKA_GE_OP_BITBLT, dst, d->data, d->stride, 255u, 0u);

    uint32_t t0 = VE_TIME();
    uint8_t rc = asuka_ge2d_sched_submit(ASUKA_GE_CLIENT_WALLPAPER, &op);
    uint32_t el = VE_TIME() - t0;
    if (rc != ASUKA_GE_ERR_TIMEOUT) ve_close(&dec);

    if (rc != ASUKA_GE_ERR_NONE) {
        if (rc != ASUKA_GE_ERR_TIMEOUT && !hge_pinned(dst)) ASUKA_HGE_FREE(g_hge_wp_raw);
        g_hge_wp_raw = 0u;
        g_hge_stats.fallbacks++;
        g_hge_stats.fb_reason = ASUKA_HOME_GE_FB_GE_ERR;
        return 0;
    }
    if (el > g_hge_stats.peak_ms) g_hge_stats.peak_ms = (uint16_t)(el > 65535u ? 65535u : el);
    hge_owner=bg_img;
    g_hge_wp_buf = dst;
    g_hge_wp_dsc.data = dst;
    g_hge_stats.wp_ready = 1u;
    g_hge_stats.wp_offloads++;
    g_hge_stats.ops++;
    asuka_hge_sample_cma();

    if (bg_img) {
        lv_image_set_src(bg_img, &g_hge_wp_dsc);
        if(lv_image_get_src(bg_img)!=&g_hge_wp_dsc){
            asuka_home_ge_release_obj(bg_img);return 0;
        }
        if (path) lv_image_cache_drop(path);
        lv_obj_invalidate(bg_img);
    }
    return 1;
}

/* Hardware SCALER0 + ROI_CLIP + BLEND_CTRL animation pass for Home background/ring zoom & depth dim.
 * Phase paced, with no catch-up queue.
 * Returns 1 if GE2D owns the frame, 0 if static or fell back to LVGL. */
#include "hge_geometry.h"
static __attribute__((noinline)) int asuka_home_ge_compose_bg(
    lv_obj_t *bg_img, uint32_t now_ms, int32_t scale_q10, uint8_t depth_opa, int alert_busy
) {
    if (!bg_img || bg_img!=hge_owner || !g_hge_wp_buf || !g_hge_stats.wp_ready) return 0;
    if (alert_busy || !asuka_ge2d_sched_can_run(ASUKA_GE_CLIENT_HOME_COMP, ASUKA_HOME_GE_FULL_CAPS)) {
        if (g_hge_anim_raw) asuka_hge_free_anim_only(bg_img);
        return 0;
    }

    /* Static state: release temporary animation surface immediately (0 B idle) */
    if (scale_q10 == 1024 && depth_opa == 255u) {
        if (g_hge_anim_raw) asuka_hge_free_anim_only(bg_img);
        if (lv_image_get_src(bg_img) != (const void *)&g_hge_wp_dsc) {
            lv_image_set_src(bg_img, &g_hge_wp_dsc);
            lv_obj_invalidate(bg_img);
        }
        return 0;
    }

    /* Do not resubmit an identical transform or queue early work (V95: bypass pacing on fresh user input) */
    int input_burst = 0;
#ifndef ASUKA_HOME_GE_HOST_TEST
    if ((uint8_t)input_gen != g_hge_last_igen) { g_hge_last_igen = (uint8_t)input_gen; input_burst = 1; }
#endif
    if (g_hge_anim_buf) {
        int same = (hge_same_geometry(scale_q10,g_hge_last_scale) &&
                    depth_opa == g_hge_last_opa);
        if (same) return 1;
        if (!input_burst && home_wait(&hge_clock,now_ms,home_rate)) return 1;
    }

    int first_frame=!g_hge_anim_buf;
    if (!g_hge_anim_buf) {
        g_hge_anim_buf = asuka_hge_alloc_frame(&g_hge_anim_raw, 256u * 1024u);
        if (!g_hge_anim_buf) return 0;
        g_hge_anim_dsc.data = g_hge_anim_buf;
        g_hge_stats.anim_live = 1u;
    }

    uint32_t t0 = VE_TIME();
    uint8_t rc = ASUKA_GE_ERR_NONE;
    AsukaGe2dOpDesc op;

    /* Clear animation surface to pure black when shrinking (< 1.00x) or alpha-blending (< 255) */
    if (scale_q10 < 1024 || depth_opa < 255u) {
        hge_init_op(&op, ASUKA_GE_OP_FILLRECT, g_hge_anim_buf, NULL, 0u, 255u,
            (uint8_t)((first_frame ? 0u : ASUKA_GE_FL_DST_PRE_CLEAN) | ASUKA_GE_FL_DST_NO_POST_INV));
        rc = asuka_ge2d_sched_submit(ASUKA_GE_CLIENT_HOME_COMP, &op);
        if (rc == ASUKA_GE_ERR_NONE) g_hge_stats.ops++;
    }

    if (rc == ASUKA_GE_ERR_NONE) {
        uint8_t use_blend = (depth_opa < 255u) ? 1u : 0u;
        hge_init_op(&op, use_blend ? ASUKA_GE_OP_SCALE_BLEND : ASUKA_GE_OP_SCALE,
            g_hge_anim_buf, g_hge_wp_buf, 960u, depth_opa,
            (uint8_t)(ASUKA_GE_FL_SRC_CLEAN | ((scale_q10 < 1024 || depth_opa < 255u || !first_frame) ? ASUKA_GE_FL_DST_PRE_CLEAN : 0u)));
        if (scale_q10 > 1024) {
            /* Entry zoom (> 1.00x, e.g. 1.08x): crop center ROI and hardware upscale to 480x272 */
            uint16_t sw = (uint16_t)(((480u * 1024u) / (uint32_t)scale_q10) & ~1u);
            uint16_t sh = (uint16_t)(((272u * 1024u) / (uint32_t)scale_q10) & ~1u);
            if (sw < 64u) sw = 64u;
            if (sh < 64u) sh = 64u;
            op.src_w = sw; op.src_h = sh;
            op.src_x = (uint16_t)(((480u - sw) >> 1) & ~1u);
            op.src_y = (uint16_t)(((272u - sh) >> 1) & ~1u);
        } else if (scale_q10 < 1024) {
            /* Depth shrink (< 1.00x, e.g. 0.92x): hardware downscale into centered rect */
            uint16_t dw = (uint16_t)(((480u * (uint32_t)scale_q10) >> 10) & ~1u);
            uint16_t dh = (uint16_t)(((272u * (uint32_t)scale_q10) >> 10) & ~1u);
            if (dw < 64u) dw = 64u;
            if (dh < 64u) dh = 64u;
            op.dst_w = dw; op.dst_h = dh;
            op.dst_x = (uint16_t)(((480u - dw) >> 1) & ~1u);
            op.dst_y = (uint16_t)(((272u - dh) >> 1) & ~1u);
        }
        rc = asuka_ge2d_sched_submit(ASUKA_GE_CLIENT_HOME_COMP, &op);
        if (rc == ASUKA_GE_ERR_NONE) {
            g_hge_stats.ops++;
            g_hge_stats.scale_ops++;
            if (use_blend) g_hge_stats.blend_ops++;
        }
    }

    uint32_t el = VE_TIME() - t0;
    if (el > g_hge_stats.peak_ms) g_hge_stats.peak_ms = (uint16_t)(el > 65535u ? 65535u : el);
    asuka_hge_sample_cma();

    if (rc != ASUKA_GE_ERR_NONE) {
        g_hge_stats.fallbacks++;
        g_hge_stats.fb_reason = ASUKA_HOME_GE_FB_GE_ERR;
        asuka_hge_free_anim_only(bg_img);
        return 0;
    }

    g_hge_last_scale = scale_q10;
    g_hge_last_opa = depth_opa;
    home_commit(&hge_clock,now_ms,home_rate,first_frame);
    g_hge_stats.frames++;
    if (lv_image_get_src(bg_img) != (const void *)&g_hge_anim_dsc) {
        lv_image_set_src(bg_img, &g_hge_anim_dsc);
    }
    lv_obj_invalidate(bg_img);
    return 1;
}

#endif /* ASUKA_OS3_HOME_GE_COMP_H */
