/* V68: Isolated off-screen CMA self-test with canary guard bands.
 * - Phase A: 8.2 KiB scout (Tier 0 FILLRECT + sub-rect + BITBLT)
 * - Phase B: 4-tier progressive CMA benchmark (up to 480x272)
 * - Phase C: 8.2 KiB system-heap PSRAM DMA scout
 * - Phase D: 8.2 KiB off-screen ROI_CLIP + BLEND_CTRL + SCALER0 capability gate
 * Never touches live LVGL/DE display buffers; never frees quarantined blocks. */
#ifndef ASUKA_OS3_GE2D_SELFTEST_H
#define ASUKA_OS3_GE2D_SELFTEST_H

#include <stdint.h>

#define ASUKA_GE2D_S2_CANARY_WORD       0xA55A5AA5u
#define ASUKA_GE2D_S2_CANARY_WORDS      16u
#define ASUKA_GE2D_S2_CANARY_BYTES      64u
#define ASUKA_GE2D_S2_SMALL_PLANE_BYTES (64u * 32u * 2u)   /* 4,096 B */
#define ASUKA_GE2D_S2_SMALL_TOTAL_BYTES (ASUKA_GE2D_S2_CANARY_BYTES * 3u + ASUKA_GE2D_S2_SMALL_PLANE_BYTES * 2u + 32u)
#define ASUKA_GE2D_S2_PLANE_BYTES       (480u * 272u * 2u) /* 261,120 B */
#define ASUKA_GE2D_S2_ONE_PLANE_BYTES   (ASUKA_GE2D_S2_CANARY_BYTES * 2u + ASUKA_GE2D_S2_PLANE_BYTES + 32u)
#define ASUKA_GE2D_S2_TOTAL_BYTES       (ASUKA_GE2D_S2_CANARY_BYTES * 3u + ASUKA_GE2D_S2_PLANE_BYTES * 2u + 32u)

typedef struct {
    uint32_t *g0, *g1, *g2;
    uint16_t *src, *dst;
} AsukaGe2dS2Planes;

static inline uint16_t asuka_ge2d_s2_pattern(uint16_t x, uint16_t y, uint16_t salt) {
    return (uint16_t)(((uint32_t)y * 37u + (uint32_t)x * 13u + salt) ^ 0x5A3Cu);
}

static inline uint8_t asuka_ge2d_s2_clamp_ms(uint32_t dt) {
    return dt > 255u ? 255u : (uint8_t)dt;
}

static __attribute__((unused, noinline)) void asuka_ge2d_s2_init_planes(void *raw_buf, uint32_t plane_bytes, AsukaGe2dS2Planes *pl) {
    uintptr_t base = ((uintptr_t)raw_buf + 31u) & ~(uintptr_t)31u;
    pl->g0  = (uint32_t *)base;
    pl->src = (uint16_t *)(base + ASUKA_GE2D_S2_CANARY_BYTES);
    pl->g1  = (uint32_t *)(base + ASUKA_GE2D_S2_CANARY_BYTES + plane_bytes);
    pl->dst = (uint16_t *)(base + ASUKA_GE2D_S2_CANARY_BYTES * 2u + plane_bytes);
    pl->g2  = (uint32_t *)(base + ASUKA_GE2D_S2_CANARY_BYTES * 2u + plane_bytes * 2u);
    for (uint32_t i = 0u; i < ASUKA_GE2D_S2_CANARY_WORDS; i++) {
        pl->g0[i] = pl->g1[i] = pl->g2[i] = ASUKA_GE2D_S2_CANARY_WORD;
    }
}

static __attribute__((unused, noinline)) uint16_t asuka_ge2d_s2_check_all_guards(const AsukaGe2dS2Planes *pl) {
    uint16_t errs = 0u;
    for (uint32_t i = 0u; i < ASUKA_GE2D_S2_CANARY_WORDS; i++) {
        if (pl->g0[i] != ASUKA_GE2D_S2_CANARY_WORD) errs++;
        if (pl->g1[i] != ASUKA_GE2D_S2_CANARY_WORD) errs++;
        if (pl->g2[i] != ASUKA_GE2D_S2_CANARY_WORD) errs++;
    }
    return errs;
}

static __attribute__((unused, noinline)) int asuka_ge2d_s2_record_fail(uint8_t stage, uint8_t err, uint32_t diffs, uint16_t gerr, uint32_t now_ms) {
    AsukaGe2dStage2State *s2 = &g_ge2d.stage2;
    s2->fail_stage = stage;
    if (diffs) s2->pixel_diffs = (uint16_t)(diffs > 0xFFFFu ? 0xFFFFu : diffs);
    if (gerr) s2->guard_errs = gerr;
    asuka_ge2d_record_first_err(err, stage, now_ms);
    return 0;
}

static __attribute__((unused, noinline)) void asuka_ge2d_s2_fill_u16(uint16_t *p, uint32_t n, uint16_t v) {
    while (n--) *p++ = v;
}

static __attribute__((unused, noinline)) void asuka_ge2d_s2_fill_pat(uint16_t *p, uint16_t w, uint16_t h, uint16_t salt) {
    for (uint16_t y = 0u; y < h; y++)
        for (uint16_t x = 0u; x < w; x++)
            p[(uint32_t)y * w + x] = asuka_ge2d_s2_pattern(x, y, salt);
}

static __attribute__((unused, noinline)) uint32_t asuka_ge2d_s2_diff_u16(const uint16_t *p, uint32_t n, uint16_t col) {
    uint32_t d = 0u;
    while (n--) if (*p++ != col) d++;
    return d;
}
static __attribute__((unused, noinline)) uint32_t asuka_ge2d_s2_diff_buf(const uint16_t *a, const uint16_t *b, uint32_t n) {
    uint32_t d = 0u;
    while (n--) if (*a++ != *b++) d++;
    return d;
}
static __attribute__((unused, noinline)) uint32_t asuka_ge2d_s2_diff_pat(const uint16_t *dst, const uint16_t *src, uint16_t w, uint16_t h, uint16_t salt) {
    uint32_t d = 0u;
    for (uint16_t y = 0u; y < h; y++)
        for (uint16_t x = 0u; x < w; x++) {
            uint16_t pat = asuka_ge2d_s2_pattern(x, y, salt);
            uint32_t idx = (uint32_t)y * w + x;
            if (dst[idx] != pat || src[idx] != pat) d++;
        }
    return d;
}
static __attribute__((unused, noinline)) int asuka_ge2d_s2_check_fail(const AsukaGe2dS2Planes *pl, uint8_t stage, uint32_t diffs, uint32_t now_ms) {
    uint16_t gerr = asuka_ge2d_s2_check_all_guards(pl);
    if (diffs || gerr) { (void)asuka_ge2d_s2_record_fail(stage, ASUKA_GE_ERR_HW_ERR, diffs, gerr, now_ms); return 1; }
    return 0;
}
static __attribute__((unused, noinline)) int asuka_ge2d_stage2_run_planes(const AsukaGe2dS2Planes *pl_in, uint32_t now_ms) {
    AsukaGe2dStage2State *s2 = &g_ge2d.stage2;
    s2->ran = 1u; s2->passed = 0u; s2->fail_stage = 0u; s2->tests_passed = 0u;
    s2->pixel_diffs = 0u; s2->guard_errs = 0u; s2->ran_ms = now_ms; s2->min_size_idx = 1u;
    if (!pl_in || !pl_in->src || !pl_in->dst || !g_ge2d.stage1.stage1_ready || g_ge2d.disabled_by_fault ||
        g_ge2d.ownership_paused || g_ge2d.ota_paused) {
        s2->fail_stage = 1u;
        return 0;
    }
    AsukaGe2dS2Planes pl;
    pl.g0 = pl_in->g0; pl.g1 = pl_in->g1; pl.g2 = pl_in->g2;
    pl.src = pl_in->src; pl.dst = pl_in->dst;
    for (uint32_t i = 0u; i < ASUKA_GE2D_S2_CANARY_WORDS; i++) {
        pl.g0[i] = pl.g1[i] = pl.g2[i] = ASUKA_GE2D_S2_CANARY_WORD;
    }

    static const uint16_t tw[4] = { 64u, 128u, 256u, 480u };
    static const uint16_t th[4] = { 32u,  64u, 128u, 272u };
    static const uint16_t fill_colors[4] = { 0xF800u, 0x07E0u, 0x001Fu, 0xF81Fu };

    for (uint8_t i = 0u; i < 4u; i++) {
        uint16_t w = tw[i], h = th[i];
        uint32_t pixels = (uint32_t)w * (uint32_t)h, stride = (uint32_t)w * 2u;

        uint32_t tc0 = asuka_ge2d_now_ms();
        asuka_ge2d_s2_fill_u16(pl.dst, pixels, 0x1234u);
        s2->cpu_fill_ms[i] = asuka_ge2d_s2_clamp_ms(asuka_ge2d_now_ms() - tc0);

        asuka_ge2d_s2_fill_pat(pl.src, w, h, (uint16_t)(i * 17u));
        uint32_t tc1 = asuka_ge2d_now_ms();
        for (uint32_t p = 0u; p < pixels; p++) pl.dst[p] = pl.src[p];
        s2->cpu_blit_ms[i] = asuka_ge2d_s2_clamp_ms(asuka_ge2d_now_ms() - tc1);

        uint16_t col = fill_colors[i];
        asuka_ge2d_s2_fill_u16(pl.dst, pixels, (uint16_t)(col ^ 0xFFFFu));
        uint32_t tf0 = asuka_ge2d_now_ms();
        uint8_t rc = asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_FILLRECT, pl.dst, stride, 0, 0u, w, h, col);
        s2->fill_ms[i] = asuka_ge2d_s2_clamp_ms(asuka_ge2d_now_ms() - tf0);
        if (rc != ASUKA_GE_ERR_NONE) return asuka_ge2d_s2_record_fail((uint8_t)(2u + i * 2u), rc, 0u, 0u, now_ms);
        uint32_t diffs = asuka_ge2d_s2_diff_u16(pl.dst, pixels, col);
        if (asuka_ge2d_s2_check_fail(&pl, (uint8_t)(2u + i * 2u), diffs, now_ms)) return 0;
        s2->tests_passed++;

        if (i == 0u) {
            asuka_ge2d_s2_fill_u16(pl.dst, pixels, 0x3333u);
            rc = asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_FILLRECT, pl.dst, stride, 0, 0u, 48u, 24u, 0x07FFu);
            if (rc != ASUKA_GE_ERR_NONE) return asuka_ge2d_s2_record_fail(10u, rc, 0u, 0u, now_ms);
            diffs = 0u;
            for (uint16_t y = 0u; y < 32u; y++)
                for (uint16_t x = 0u; x < 64u; x++)
                    if (pl.dst[(uint32_t)y * 64u + x] != ((x < 48u && y < 24u) ? 0x07FFu : 0x3333u)) diffs++;
            if (asuka_ge2d_s2_check_fail(&pl, 10u, diffs, now_ms)) return 0;
        }

        asuka_ge2d_s2_fill_u16(pl.dst, pixels, 0x2468u);
        uint32_t tb0 = asuka_ge2d_now_ms();
        rc = asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_BITBLT, pl.dst, stride, pl.src, stride, w, h, 0u);
        s2->blit_ms[i] = asuka_ge2d_s2_clamp_ms(asuka_ge2d_now_ms() - tb0);
        if (rc != ASUKA_GE_ERR_NONE) return asuka_ge2d_s2_record_fail((uint8_t)(3u + i * 2u), rc, 0u, 0u, now_ms);
        diffs = asuka_ge2d_s2_diff_buf(pl.dst, pl.src, pixels);
        if (asuka_ge2d_s2_check_fail(&pl, (uint8_t)(3u + i * 2u), diffs, now_ms)) return 0;
        s2->tests_passed++;

        if (i == 1u) {
            asuka_ge2d_s2_fill_pat(pl.src, 256u, 64u, 99u);
            asuka_ge2d_s2_fill_u16(pl.dst, 160u * 64u, 0x55AAu);
            rc = asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_BITBLT, pl.dst, 320u, pl.src, 512u, 128u, 64u, 0u);
            if (rc != ASUKA_GE_ERR_NONE) return asuka_ge2d_s2_record_fail(11u, rc, 0u, 0u, now_ms);
            diffs = 0u;
            for (uint16_t y = 0u; y < 64u; y++)
                for (uint16_t x = 0u; x < 160u; x++)
                    if (pl.dst[(uint32_t)y * 160u + x] != ((x < 128u) ? pl.src[(uint32_t)y * 256u + x] : 0x55AAu)) diffs++;
            if (asuka_ge2d_s2_check_fail(&pl, 11u, diffs, now_ms)) return 0;
        }
    }

    s2->passed = 1u;
    static const uint32_t tier_px[4] = { 2048u, 8192u, 32768u, 130560u };
    g_ge2d.s3_min_pixels = 8192u;
    s2->min_size_idx = 1u;
    for (uint8_t i = 1u; i < 4u; i++) {
        if (s2->blit_ms[i] <= s2->cpu_blit_ms[i]) {
            g_ge2d.s3_min_pixels = tier_px[i];
            s2->min_size_idx = i;
            break;
        }
    }
#if ASUKA_GE2D_STAGE3_COMPILE_ENABLE
    g_ge2d.hw_ready = 1u;
#ifdef V59_CP_ONLY
    g_ge2d.s3_en_clear = 0;
    g_ge2d.s3_en_cp_copy = (s2->tests_passed == 8 && !s2->pixel_diffs && !s2->guard_errs &&
        !s2->quarantined_count && s2->blit_ms[3] < s2->cpu_blit_ms[3]);
#else
    g_ge2d.s3_en_clear = 1u;
    g_ge2d.s3_en_cp_copy = 1u;
#endif
#endif
    return 1;
}

static __attribute__((unused, noinline)) int asuka_ge2d_stage2_run_with_buf(void *raw_buf, uint32_t now_ms) {
    if (!raw_buf) { g_ge2d.stage2.ran = 1u; g_ge2d.stage2.passed = 0u; g_ge2d.stage2.fail_stage = 1u; g_ge2d.stage2.ran_ms = now_ms; return 0; }
    AsukaGe2dS2Planes pl;
    asuka_ge2d_s2_init_planes(raw_buf, ASUKA_GE2D_S2_PLANE_BYTES, &pl);
    return asuka_ge2d_stage2_run_planes(&pl, now_ms);
}

static __attribute__((unused, noinline)) int asuka_ge2d_stage2_run_split_bufs(void *src_raw, void *dst_raw, uint32_t now_ms) {
    if (!src_raw || !dst_raw) { g_ge2d.stage2.ran = 1u; g_ge2d.stage2.passed = 0u; g_ge2d.stage2.fail_stage = 1u; g_ge2d.stage2.ran_ms = now_ms; return 0; }
    uintptr_t sb = ((uintptr_t)src_raw + 31u) & ~(uintptr_t)31u;
    uintptr_t db = ((uintptr_t)dst_raw + 31u) & ~(uintptr_t)31u;
    AsukaGe2dS2Planes pl;
    pl.g0  = (uint32_t *)sb;
    pl.src = (uint16_t *)(sb + ASUKA_GE2D_S2_CANARY_BYTES);
    pl.g1  = (uint32_t *)db;
    pl.dst = (uint16_t *)(db + ASUKA_GE2D_S2_CANARY_BYTES);
    pl.g2  = (uint32_t *)(db + ASUKA_GE2D_S2_CANARY_BYTES + ASUKA_GE2D_S2_PLANE_BYTES);
    return asuka_ge2d_stage2_run_planes(&pl, now_ms);
}

static __attribute__((unused, noinline)) int asuka_ge2d_stage2_run_tier0_with_buf(void *raw_buf, uint32_t now_ms) {
    AsukaGe2dStage2State *s2 = &g_ge2d.stage2;
    s2->ran = 1u; s2->passed = 0u; s2->fail_stage = 0u; s2->tests_passed = 0u;
    s2->pixel_diffs = 0u; s2->guard_errs = 0u; s2->ran_ms = now_ms; s2->min_size_idx = 1u;
    if (!raw_buf || !g_ge2d.stage1.stage1_ready || g_ge2d.disabled_by_fault ||
        g_ge2d.ownership_paused || g_ge2d.ota_paused) {
        s2->fail_stage = 1u;
        return 0;
    }
    AsukaGe2dS2Planes pl;
    asuka_ge2d_s2_init_planes(raw_buf, ASUKA_GE2D_S2_SMALL_PLANE_BYTES, &pl);
    const uint16_t w = 64u, h = 32u;
    const uint32_t pixels = 2048u, stride = 128u;

    asuka_ge2d_s2_fill_u16(pl.dst, pixels, (uint16_t)(0xF800u ^ 0xFFFFu));
    uint32_t tf0 = asuka_ge2d_now_ms();
    uint8_t rc = asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_FILLRECT, pl.dst, stride, 0, 0u, w, h, 0xF800u);
    s2->fill_ms[0] = asuka_ge2d_s2_clamp_ms(asuka_ge2d_now_ms() - tf0);
    if (rc != ASUKA_GE_ERR_NONE) return asuka_ge2d_s2_record_fail(2u, rc, 0u, 0u, now_ms);
    uint32_t diffs = asuka_ge2d_s2_diff_u16(pl.dst, pixels, 0xF800u);
    if (asuka_ge2d_s2_check_fail(&pl, 2u, diffs, now_ms)) return 0;

    asuka_ge2d_s2_fill_u16(pl.dst, pixels, 0x3333u);
    rc = asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_FILLRECT, pl.dst, stride, 0, 0u, 48u, 24u, 0x07FFu);
    if (rc != ASUKA_GE_ERR_NONE) return asuka_ge2d_s2_record_fail(10u, rc, 0u, 0u, now_ms);
    diffs = 0u;
    for (uint16_t y = 0u; y < 32u; y++)
        for (uint16_t x = 0u; x < 64u; x++)
            if (pl.dst[(uint32_t)y * 64u + x] != ((x < 48u && y < 24u) ? 0x07FFu : 0x3333u)) diffs++;
    if (asuka_ge2d_s2_check_fail(&pl, 10u, diffs, now_ms)) return 0;

    asuka_ge2d_s2_fill_pat(pl.src, w, h, 0u);
    asuka_ge2d_s2_fill_u16(pl.dst, pixels, 0x2468u);
    uint32_t tb0 = asuka_ge2d_now_ms();
    rc = asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_BITBLT, pl.dst, stride, pl.src, stride, w, h, 0u);
    s2->blit_ms[0] = asuka_ge2d_s2_clamp_ms(asuka_ge2d_now_ms() - tb0);
    if (rc != ASUKA_GE_ERR_NONE) return asuka_ge2d_s2_record_fail(3u, rc, 0u, 0u, now_ms);
    diffs = asuka_ge2d_s2_diff_pat(pl.dst, pl.src, w, h, 0u);
    if (asuka_ge2d_s2_check_fail(&pl, 3u, diffs, now_ms)) return 0;
    s2->tests_passed = 2u;
    return 1;
}

static __attribute__((unused, noinline)) int asuka_ge2d_stage2_psram_probe_with_buf(void *raw_buf, uint32_t now_ms) {
    (void)now_ms;
    AsukaGe2dStage2State *s2 = &g_ge2d.stage2;
    s2->psram_probe_status = 2u; s2->psram_probe_ms = 0u; s2->psram_probe_diffs = 0u;
    if (!asuka_ge2d_buf_ok(raw_buf, ASUKA_GE2D_S2_SMALL_TOTAL_BYTES)) return 0;

    AsukaGe2dS2Planes pl;
    asuka_ge2d_s2_init_planes(raw_buf, ASUKA_GE2D_S2_SMALL_PLANE_BYTES, &pl);
    const uint16_t w = 64u, h = 32u;
    const uint32_t pixels = 2048u, stride = 128u;
    asuka_ge2d_s2_fill_u16(pl.dst, pixels, 0x1234u);
    uint32_t t0 = asuka_ge2d_now_ms();
    if (asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_FILLRECT, pl.dst, stride, 0, 0u, w, h, 0x07E0u) != ASUKA_GE_ERR_NONE) {
        s2->psram_probe_ms = asuka_ge2d_s2_clamp_ms(asuka_ge2d_now_ms() - t0);
        return 0;
    }
    uint32_t diffs = asuka_ge2d_s2_diff_u16(pl.dst, pixels, 0x07E0u);
    uint32_t gerr = asuka_ge2d_s2_check_all_guards(&pl);
    if (diffs || gerr) {
        s2->psram_probe_diffs = (uint16_t)((diffs + gerr) > 0xFFFFu ? 0xFFFFu : (diffs + gerr));
        s2->psram_probe_ms = asuka_ge2d_s2_clamp_ms(asuka_ge2d_now_ms() - t0);
        return 0;
    }
    asuka_ge2d_s2_fill_pat(pl.src, w, h, 1u);
    asuka_ge2d_s2_fill_u16(pl.dst, pixels, 0x5678u);
    uint8_t rc = asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_BITBLT, pl.dst, stride, pl.src, stride, w, h, 0u);
    s2->psram_probe_ms = asuka_ge2d_s2_clamp_ms(asuka_ge2d_now_ms() - t0);
    if (rc != ASUKA_GE_ERR_NONE) return 0;
    diffs = asuka_ge2d_s2_diff_pat(pl.dst, pl.src, w, h, 1u);
    gerr = asuka_ge2d_s2_check_all_guards(&pl);
    if (diffs || gerr) {
        s2->psram_probe_diffs = (uint16_t)((diffs + gerr) > 0xFFFFu ? 0xFFFFu : (diffs + gerr));
        return 0;
    }
    s2->psram_probe_status = 1u;
    return 1;
}

/* V68 Phase D: Off-screen 8.2 KiB CMA capability self-test for ROI_CLIP, BLEND_CTRL, and SCALER0.
 * Failures leave the corresponding capability bit at 0 without breaking basic Stage 2 CarPlay BITBLT. */
static __attribute__((unused, noinline)) int asuka_ge2d_stage2_ext_with_buf(void *raw_buf, uint32_t now_ms) {
    (void)now_ms;
    AsukaGe2dStage2State *s2 = &g_ge2d.stage2;
    s2->roi_passed = 0u; s2->blend_passed = 0u; s2->scale_passed = 0u;
    s2->ext_fail_stage = 0u; s2->blend_ms = 0u; s2->scale_ms = 0u; s2->roi_ms = 0u;
    s2->ext_sub_pass = 0u; s2->ext_last_err = 0u;
    s2->blend_diffs = 0u; s2->scale_diffs = 0u;
    s2->ext_sample_px = 0u; s2->ext_expect_px = 0u;
    if (!asuka_ge2d_buf_ok(raw_buf, ASUKA_GE2D_S2_SMALL_TOTAL_BYTES) ||
        !g_ge2d.stage1.stage1_ready || g_ge2d.disabled_by_fault ||
        g_ge2d.ownership_paused || g_ge2d.ota_paused) {
        s2->ext_fail_stage = 1u;
        return 0;
    }

    AsukaGe2dS2Planes pl;
    asuka_ge2d_s2_init_planes(raw_buf, ASUKA_GE2D_S2_SMALL_PLANE_BYTES, &pl);
    const uint32_t stride = 128u; /* 64 px RGB565 */

    /* 1. ROI_CLIP offset BITBLT: 32x16 from src(8,4) -> dst(12,6) */
    asuka_ge2d_s2_fill_pat(pl.src, 64u, 32u, 33u);
    asuka_ge2d_s2_fill_u16(pl.dst, 2048u, 0x1357u);
    AsukaGe2dOpDesc d;
    d.op = ASUKA_GE_OP_BITBLT;
    d.dst_ptr = pl.dst; d.dst_stride = stride; d.dst_x = 12u; d.dst_y = 6u; d.dst_w = 32u; d.dst_h = 16u;
    d.src_ptr = pl.src; d.src_stride = stride; d.src_x = 8u;  d.src_y = 4u; d.src_w = 32u; d.src_h = 16u;
    d.color = 0u; d.src_fmt = ASUKA_GE_FMT_RGB565; d.alpha_mode = 0u; d.global_alpha = 255u; d.ck_en = 0u;
    uint32_t tr = asuka_ge2d_now_ms();
    uint8_t rc_roi = asuka_ge2d_exec_desc(&d);
    s2->roi_ms = asuka_ge2d_s2_clamp_ms(asuka_ge2d_now_ms() - tr);
    if (rc_roi == ASUKA_GE_ERR_NONE) {
        uint32_t diffs = 0u;
        for (uint16_t y = 0u; y < 32u; y++)
            for (uint16_t x = 0u; x < 64u; x++) {
                uint16_t exp = (x >= 12u && x < 44u && y >= 6u && y < 22u)
                                   ? pl.src[(uint32_t)(y - 2u) * 64u + (x - 4u)] : 0x1357u;
                if (pl.dst[(uint32_t)y * 64u + x] != exp) {
                    if (!diffs && !s2->ext_sample_px) { s2->ext_sample_px = pl.dst[(uint32_t)y * 64u + x]; s2->ext_expect_px = exp; }
                    diffs++;
                }
            }
        if (!diffs && !asuka_ge2d_s2_check_all_guards(&pl)) { s2->roi_passed = 1u; s2->ext_sub_pass |= 1u; }
        else s2->ext_fail_stage = 2u;
    } else {
        s2->ext_fail_stage = 2u; s2->ext_last_err = rc_roi;
    }
    if (g_ge2d.disabled_by_fault || g_ge2d.ownership_paused) return 0;

    /* 2. BLEND_CTRL: Global Alpha 128 (RGB565 red 0xF800 over blue 0x001F) in 32x16 ROI */
    asuka_ge2d_s2_fill_u16(pl.src, 2048u, 0xF800u);
    asuka_ge2d_s2_fill_u16(pl.dst, 2048u, 0x001Fu);
    d.op = ASUKA_GE_OP_BLEND;
    d.src_x = 0u; d.src_y = 0u; d.dst_x = 8u; d.dst_y = 4u; d.src_w = 32u; d.src_h = 16u; d.dst_w = 32u; d.dst_h = 16u;
    d.src_fmt = ASUKA_GE_FMT_RGB565; d.alpha_mode = 1u; d.global_alpha = 128u; d.ck_en = 0u;
    uint32_t tb = asuka_ge2d_now_ms();
    uint8_t rc = asuka_ge2d_exec_desc(&d);
    s2->blend_ms = asuka_ge2d_s2_clamp_ms(asuka_ge2d_now_ms() - tb);
    if (rc == ASUKA_GE_ERR_NONE) {
        uint32_t bdiff = 0u;
        uint16_t ga_sample = pl.dst[10u * 64u + 16u];
        for (uint16_t y = 0u; y < 32u; y++)
            for (uint16_t x = 0u; x < 64u; x++) {
                uint16_t px = pl.dst[(uint32_t)y * 64u + x];
                if (x >= 8u && x < 40u && y >= 4u && y < 20u) {
                    uint32_t r = (px >> 11) & 31u, g = (px >> 5) & 63u, b = px & 31u;
                    if (r < 14u || r > 17u || g > 1u || b < 14u || b > 17u) bdiff++;
                } else if (px != 0x001Fu) {
                    bdiff++;
                }
            }
        if (!bdiff) s2->ext_sub_pass |= 2u;
        else if (!s2->ext_sample_px) { s2->ext_sample_px = ga_sample; s2->ext_expect_px = 0x8010u; }
        /* 2b. Pixel Alpha ARGB8888 (0x8000FF00 50% green over 0xF800 red, 32x16, src_stride=128B) */
        uint32_t *src32 = (uint32_t *)pl.src;
        for (uint32_t i = 0u; i < 32u * 16u; i++) src32[i] = 0x8000FF00u;
        asuka_ge2d_s2_fill_u16(pl.dst, 2048u, 0xF800u);
        d.src_stride = 32u * 4u; d.src_fmt = ASUKA_GE_FMT_ARGB8888;
        d.alpha_mode = 0u; d.global_alpha = 255u;
        uint8_t rc_pa = asuka_ge2d_exec_desc(&d);
        uint32_t pdiff = 0u;
        if (rc_pa == ASUKA_GE_ERR_NONE) {
            uint16_t pa_sample = pl.dst[10u * 64u + 16u];
            for (uint16_t y = 4u; y < 20u; y++)
                for (uint16_t x = 8u; x < 40u; x++) {
                    uint16_t px = pl.dst[(uint32_t)y * 64u + x];
                    uint32_t r = (px >> 11) & 31u, g = (px >> 5) & 63u, b = px & 31u;
                    if (r < 14u || r > 17u || g < 30u || g > 34u || b > 1u) pdiff++;
                }
            if (!pdiff) s2->ext_sub_pass |= 4u;
            else if (!s2->ext_sample_px) { s2->ext_sample_px = pa_sample; s2->ext_expect_px = 0x8400u; }
            if (!bdiff && !pdiff && !s2->ext_sample_px) { s2->ext_sample_px = ga_sample; s2->ext_expect_px = pa_sample; }
        } else {
            pdiff = 0xFFFFu;
            if (!s2->ext_last_err) s2->ext_last_err = rc_pa;
        }
        bdiff += pdiff;
        uint16_t gerr = asuka_ge2d_s2_check_all_guards(&pl);
        if (!bdiff && !gerr) s2->blend_passed = 1u;
        else { s2->blend_diffs = (uint16_t)(bdiff + gerr > 0xFFFFu ? 0xFFFFu : bdiff + gerr); if (!s2->ext_fail_stage) s2->ext_fail_stage = (s2->ext_sub_pass & 2u) ? 5u : 3u; }
    } else if (!s2->ext_fail_stage) {
        s2->ext_fail_stage = 3u; s2->ext_last_err = rc;
    }
    if (g_ge2d.disabled_by_fault || g_ge2d.ownership_paused) return 0;

    /* 3. SCALER0 Bilinear: Downscale 32x16 -> 28x14 (0.875x) + Upscale 32x16 -> 36x18 (1.125x) */
    for (uint16_t y = 0u; y < 16u; y++)
        for (uint16_t x = 0u; x < 32u; x++)
            pl.src[(uint32_t)y * 64u + x] = (x < 16u) ? 0xF800u : 0x001Fu;
    asuka_ge2d_s2_fill_u16(pl.dst, 2048u, 0x07E0u);
    d.op = ASUKA_GE_OP_SCALE;
    d.src_stride = stride; d.src_fmt = ASUKA_GE_FMT_RGB565; d.alpha_mode = 0u;
    d.src_x = 0u; d.src_y = 0u; d.src_w = 32u; d.src_h = 16u;
    d.dst_x = 4u; d.dst_y = 4u; d.dst_w = 28u; d.dst_h = 14u;
    uint32_t ts = asuka_ge2d_now_ms();
    rc = asuka_ge2d_exec_desc(&d);
    uint32_t sdiff = 0u;
    if (rc == ASUKA_GE_ERR_NONE) {
        for (uint16_t y = 0u; y < 32u; y++)
            for (uint16_t x = 0u; x < 64u; x++) {
                uint16_t px = pl.dst[(uint32_t)y * 64u + x];
                if (x >= 4u && x < 32u && y >= 4u && y < 18u) {
                    if (x < 16u && px != 0xF800u) sdiff++;
                    else if (x >= 20u && px != 0x001Fu) sdiff++;
                } else if (px != 0x07E0u) {
                    sdiff++;
                }
            }
        if (!sdiff) s2->ext_sub_pass |= 8u;
        /* Upscale 32x16 -> 36x18 (1.125x) */
        asuka_ge2d_s2_fill_u16(pl.dst, 2048u, 0x07E0u);
        d.dst_w = 36u; d.dst_h = 18u;
        uint32_t udiff = 0u;
        uint8_t rc_up = asuka_ge2d_exec_desc(&d);
        if (rc_up == ASUKA_GE_ERR_NONE) {
            for (uint16_t y = 4u; y < 22u; y++) {
                if (pl.dst[(uint32_t)y * 64u + 6u] != 0xF800u) udiff++;
                if (pl.dst[(uint32_t)y * 64u + 37u] != 0x001Fu) udiff++;
            }
            if (pl.dst[22u * 64u + 4u] != 0x07E0u || pl.dst[4u * 64u + 40u] != 0x07E0u) udiff++;
            if (!udiff) s2->ext_sub_pass |= 16u;
        } else {
            udiff = 0xFFFFu;
            if (!s2->ext_last_err) s2->ext_last_err = rc_up;
        }
        sdiff += udiff;
        s2->scale_ms = asuka_ge2d_s2_clamp_ms(asuka_ge2d_now_ms() - ts);
        uint16_t gerr = asuka_ge2d_s2_check_all_guards(&pl);
        if (!sdiff && !gerr) s2->scale_passed = 1u;
        else { s2->scale_diffs = (uint16_t)(sdiff + gerr > 0xFFFFu ? 0xFFFFu : sdiff + gerr); if (!s2->ext_fail_stage) s2->ext_fail_stage = (s2->ext_sub_pass & 8u) ? 6u : 4u; }
    } else if (!s2->ext_fail_stage) {
        s2->scale_ms = asuka_ge2d_s2_clamp_ms(asuka_ge2d_now_ms() - ts);
        s2->ext_fail_stage = 4u; s2->ext_last_err = rc;
    }
    return (int)(s2->roi_passed && s2->blend_passed && s2->scale_passed);
}

static __attribute__((unused, noinline)) int asuka_ge2d_stage2_run_once(uint32_t now_ms) {
    if (!ge_requested) return 0;
    if (g_ge2d.stage2.ran) return (int)g_ge2d.stage2.passed;
#if defined(ASUKA_QEMU) || defined(QEMU_SIM) || (defined(GE2D_HOST_TEST) && !defined(ASUKA_GE2D_HOST_ALLOC_PROVIDED)) || defined(ASUKA_OS3_HOST_TEST)
    (void)now_ms;
    return 0;
#else
    if (!g_ge2d.stage1.stage1_ready || g_ge2d.disabled_by_fault ||
        g_ge2d.ownership_paused || g_ge2d.ota_paused) {
        return 0;
    }
    /* Phase A: 8.2 KiB scout CMA block first; immediately reuse it for Phase D (ROI/BLEND/SCALER0). */
    uint32_t small_phy = asuka_mpp_phy_alloc(ASUKA_GE2D_S2_SMALL_TOTAL_BYTES);
    if (!asuka_ge2d_buf_ok((void *)(uintptr_t)small_phy, ASUKA_GE2D_S2_SMALL_TOTAL_BYTES)) {
        if (small_phy) asuka_mpp_phy_free(small_phy);
        g_ge2d.stage2.ran = 1u; g_ge2d.stage2.fail_stage = 12u; g_ge2d.stage2.ran_ms = now_ms;
        asuka_ge2d_record_first_err(ASUKA_GE_ERR_BUSY, 12u, now_ms);
        return 0;
    }
    int t0_ok = asuka_ge2d_stage2_run_tier0_with_buf((void *)(uintptr_t)small_phy, now_ms);
    if (t0_ok && !g_ge2d.disabled_by_fault && !g_ge2d.ownership_paused && !g_ge2d.ota_paused) {
        (void)asuka_ge2d_stage2_ext_with_buf((void *)(uintptr_t)small_phy, now_ms);
    }
    uintptr_t sbase = ((uintptr_t)small_phy + 31u) & ~(uintptr_t)31u;
    uint32_t s_src = (uint32_t)(sbase + ASUKA_GE2D_S2_CANARY_BYTES);
    uint32_t s_dst = (uint32_t)(sbase + ASUKA_GE2D_S2_CANARY_BYTES * 2u + ASUKA_GE2D_S2_SMALL_PLANE_BYTES);
    if (!asuka_ge2d_is_quarantined(s_src) && !asuka_ge2d_is_quarantined(s_dst)) {
        asuka_mpp_phy_free(small_phy);
    }
    if (!t0_ok || g_ge2d.disabled_by_fault || g_ge2d.ownership_paused) return 0;

    /* Phase B: Full 4-tier CMA benchmark. Try 1x 510KiB first, else fall back to 2x 255KiB split blocks. */
    int ok = 0;
    uint32_t raw_phy = asuka_mpp_phy_alloc(ASUKA_GE2D_S2_TOTAL_BYTES);
    if (asuka_ge2d_buf_ok((void *)(uintptr_t)raw_phy, ASUKA_GE2D_S2_TOTAL_BYTES)) {
        ok = asuka_ge2d_stage2_run_with_buf((void *)(uintptr_t)raw_phy, now_ms);
        uintptr_t base = ((uintptr_t)raw_phy + 31u) & ~(uintptr_t)31u;
        uint32_t src_phys = (uint32_t)(base + ASUKA_GE2D_S2_CANARY_BYTES);
        uint32_t dst_phys = (uint32_t)(base + ASUKA_GE2D_S2_CANARY_BYTES * 2u + ASUKA_GE2D_S2_PLANE_BYTES);
        if (!asuka_ge2d_is_quarantined(src_phys) && !asuka_ge2d_is_quarantined(dst_phys)) {
            asuka_mpp_phy_free(raw_phy);
        }
    } else {
        if (raw_phy) asuka_mpp_phy_free(raw_phy);
        uint32_t s_phy = asuka_mpp_phy_alloc(ASUKA_GE2D_S2_ONE_PLANE_BYTES);
        uint32_t d_phy = asuka_ge2d_buf_ok((void *)(uintptr_t)s_phy, ASUKA_GE2D_S2_ONE_PLANE_BYTES)
                             ? asuka_mpp_phy_alloc(ASUKA_GE2D_S2_ONE_PLANE_BYTES) : 0u;
        if (asuka_ge2d_buf_ok((void *)(uintptr_t)s_phy, ASUKA_GE2D_S2_ONE_PLANE_BYTES) &&
            asuka_ge2d_buf_ok((void *)(uintptr_t)d_phy, ASUKA_GE2D_S2_ONE_PLANE_BYTES)) {
            ok = asuka_ge2d_stage2_run_split_bufs((void *)(uintptr_t)s_phy, (void *)(uintptr_t)d_phy, now_ms);
            uintptr_t sb = ((uintptr_t)s_phy + 31u) & ~(uintptr_t)31u;
            uintptr_t db = ((uintptr_t)d_phy + 31u) & ~(uintptr_t)31u;
            if (!asuka_ge2d_is_quarantined((uint32_t)(sb + ASUKA_GE2D_S2_CANARY_BYTES))) asuka_mpp_phy_free(s_phy);
            if (!asuka_ge2d_is_quarantined((uint32_t)(db + ASUKA_GE2D_S2_CANARY_BYTES))) asuka_mpp_phy_free(d_phy);
        } else {
            if (d_phy) asuka_mpp_phy_free(d_phy);
            if (s_phy) asuka_mpp_phy_free(s_phy);
            g_ge2d.stage2.fail_stage = 13u;
            asuka_ge2d_record_first_err(ASUKA_GE_ERR_BUSY, 13u, now_ms);
            return 0;
        }
    }

#ifdef PP_TRACE
    /* Phase C: 8.2 KiB system-heap PSRAM DMA scout. */
    if (ok && !g_ge2d.disabled_by_fault && !g_ge2d.ownership_paused && !g_ge2d.ota_paused) {
        uint32_t pq[4] = {0};
        if (pp_info(0, pq) && pq[2] >= 512u * 1024u && pq[3] >= ASUKA_GE2D_S2_SMALL_TOTAL_BYTES + 64u) {
            uint32_t praw = PP_MALLOC(ASUKA_GE2D_S2_SMALL_TOTAL_BYTES);
            if (praw >= 0x404ac52cu && praw <= 0x40660000u - ASUKA_GE2D_S2_SMALL_TOTAL_BYTES &&
                asuka_ge2d_buf_ok((void *)(uintptr_t)praw, ASUKA_GE2D_S2_SMALL_TOTAL_BYTES)) {
                (void)asuka_ge2d_stage2_psram_probe_with_buf((void *)(uintptr_t)praw, now_ms);
                uintptr_t pbase = ((uintptr_t)praw + 31u) & ~(uintptr_t)31u;
                uint32_t p_src = (uint32_t)(pbase + ASUKA_GE2D_S2_CANARY_BYTES);
                uint32_t p_dst = (uint32_t)(pbase + ASUKA_GE2D_S2_CANARY_BYTES * 2u + ASUKA_GE2D_S2_SMALL_PLANE_BYTES);
                if (!asuka_ge2d_is_quarantined(p_src) && !asuka_ge2d_is_quarantined(p_dst)) {
                    PP_FREE(praw);
                }
            } else {
                if (praw) PP_FREE(praw);
                g_ge2d.stage2.psram_probe_status = 3u;
            }
        } else {
            g_ge2d.stage2.psram_probe_status = 3u;
        }
    }
#endif
    return ok;
#endif
}

#endif /* ASUKA_OS3_GE2D_SELFTEST_H */
