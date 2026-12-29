/* OS3.9.9 (Stage 2): Isolated off-screen CMA self-test with canary guard bands.
 * - Runs once in GUI context after stage1_ready == 1.
 * - Never touches live LVGL/DE display buffers.
 * - Never frees a quarantined CMA block if a GE timeout occurs. */
#ifndef ASUKA_OS3_GE2D_SELFTEST_H
#define ASUKA_OS3_GE2D_SELFTEST_H

#include <stdint.h>

#define ASUKA_GE2D_S2_CANARY_WORD  0xA55A5AA5u
#define ASUKA_GE2D_S2_CANARY_WORDS 16u /* 64 bytes */
#define ASUKA_GE2D_S2_CANARY_BYTES 64u
#define ASUKA_GE2D_S2_PLANE_BYTES  (480u * 272u * 2u) /* 261,120 bytes (32B aligned) */
#define ASUKA_GE2D_S2_TOTAL_BYTES  (ASUKA_GE2D_S2_CANARY_BYTES * 3u + ASUKA_GE2D_S2_PLANE_BYTES * 2u + 32u)

static inline void asuka_ge2d_s2_fill_canary(uint32_t *p) {
    for (uint32_t i = 0u; i < ASUKA_GE2D_S2_CANARY_WORDS; i++) p[i] = ASUKA_GE2D_S2_CANARY_WORD;
}

static inline uint16_t asuka_ge2d_s2_check_canary(const uint32_t *p) {
    uint16_t errs = 0u;
    for (uint32_t i = 0u; i < ASUKA_GE2D_S2_CANARY_WORDS; i++) {
        if (p[i] != ASUKA_GE2D_S2_CANARY_WORD) errs++;
    }
    return errs;
}

static inline uint16_t asuka_ge2d_s2_pattern(uint16_t x, uint16_t y, uint16_t salt) {
    return (uint16_t)(((uint32_t)y * 37u + (uint32_t)x * 13u + salt) ^ 0x5A3Cu);
}

static inline uint8_t asuka_ge2d_s2_clamp_ms(uint32_t dt) {
    return dt > 255u ? 255u : (uint8_t)dt;
}

/* Execute Stage 2 progressive matrix on caller-supplied contiguous buffer (>= ASUKA_GE2D_S2_TOTAL_BYTES).
 * Returns 1 if all 4 tiers (FILLRECT + BITBLT + sub-rect/stride row-tail + guard bands) pass, else 0. */
static __attribute__((unused, noinline)) int asuka_ge2d_stage2_run_with_buf(void *raw_buf, uint32_t now_ms) {
    AsukaGe2dStage2State *s2 = &g_ge2d.stage2;
    s2->ran = 1u;
    s2->passed = 0u;
    s2->fail_stage = 0u;
    s2->tests_passed = 0u;
    s2->pixel_diffs = 0u;
    s2->guard_errs = 0u;
    s2->ran_ms = now_ms;
    s2->min_size_idx = 1u; /* default >= 8192 px */

    if (!raw_buf || !g_ge2d.stage1.stage1_ready || g_ge2d.disabled_by_fault ||
        g_ge2d.ownership_paused || g_ge2d.ota_paused) {
        s2->fail_stage = 1u;
        return 0;
    }

    uintptr_t base = ((uintptr_t)raw_buf + 31u) & ~(uintptr_t)31u;
    uint32_t *guard0 = (uint32_t *)base;
    uint16_t *src    = (uint16_t *)(base + ASUKA_GE2D_S2_CANARY_BYTES);
    uint32_t *guard1 = (uint32_t *)(base + ASUKA_GE2D_S2_CANARY_BYTES + ASUKA_GE2D_S2_PLANE_BYTES);
    uint16_t *dst    = (uint16_t *)(base + ASUKA_GE2D_S2_CANARY_BYTES * 2u + ASUKA_GE2D_S2_PLANE_BYTES);
    uint32_t *guard2 = (uint32_t *)(base + ASUKA_GE2D_S2_CANARY_BYTES * 2u + ASUKA_GE2D_S2_PLANE_BYTES * 2u);

    asuka_ge2d_s2_fill_canary(guard0);
    asuka_ge2d_s2_fill_canary(guard1);
    asuka_ge2d_s2_fill_canary(guard2);

    static const uint16_t tw[4] = { 64u, 128u, 256u, 480u };
    static const uint16_t th[4] = { 32u,  64u, 128u, 272u };
    static const uint16_t fill_colors[4] = { 0xF800u, 0x07E0u, 0x001Fu, 0xF81Fu };

    for (uint8_t i = 0u; i < 4u; i++) {
        uint16_t w = tw[i], h = th[i];
        uint32_t pixels = (uint32_t)w * (uint32_t)h;
        uint32_t stride = (uint32_t)w * 2u;

        /* 1. CPU baseline timing for fill + blit */
        uint32_t tc0 = asuka_ge2d_now_ms();
        for (uint32_t p = 0u; p < pixels; p++) dst[p] = 0x1234u;
        s2->cpu_fill_ms[i] = asuka_ge2d_s2_clamp_ms(asuka_ge2d_now_ms() - tc0);

        for (uint16_t y = 0u; y < h; y++) {
            for (uint16_t x = 0u; x < w; x++) {
                src[(uint32_t)y * w + x] = asuka_ge2d_s2_pattern(x, y, (uint16_t)(i * 17u));
            }
        }
        uint32_t tc1 = asuka_ge2d_now_ms();
        for (uint32_t p = 0u; p < pixels; p++) dst[p] = src[p];
        s2->cpu_blit_ms[i] = asuka_ge2d_s2_clamp_ms(asuka_ge2d_now_ms() - tc1);

        /* 2. HW FILLRECT */
        uint16_t col = fill_colors[i];
        for (uint32_t p = 0u; p < pixels; p++) dst[p] = (uint16_t)(col ^ 0xFFFFu);
        uint32_t tf0 = asuka_ge2d_now_ms();
        uint8_t rc = asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_FILLRECT, dst, stride, 0, 0u, w, h, col);
        s2->fill_ms[i] = asuka_ge2d_s2_clamp_ms(asuka_ge2d_now_ms() - tf0);
        if (rc != ASUKA_GE_ERR_NONE) {
            s2->fail_stage = (uint8_t)(2u + i * 2u);
            asuka_ge2d_record_first_err(rc, s2->fail_stage, now_ms);
            return 0;
        }
        uint32_t diffs = 0u;
        for (uint32_t p = 0u; p < pixels; p++) {
            if (dst[p] != col) diffs++;
        }
        uint16_t gerr = (uint16_t)(asuka_ge2d_s2_check_canary(guard0) +
                                   asuka_ge2d_s2_check_canary(guard1) +
                                   asuka_ge2d_s2_check_canary(guard2));
        if (diffs || gerr) {
            s2->pixel_diffs = (uint16_t)(diffs > 0xFFFFu ? 0xFFFFu : diffs);
            s2->guard_errs = gerr;
            s2->fail_stage = (uint8_t)(2u + i * 2u);
            asuka_ge2d_record_first_err(ASUKA_GE_ERR_HW_ERR, s2->fail_stage, now_ms);
            return 0;
        }
        s2->tests_passed++;

        /* Tier 0 extra: sub-rect FILLRECT (48x24 inside 64x32 stride=128) row-tail boundary check */
        if (i == 0u) {
            for (uint32_t p = 0u; p < pixels; p++) dst[p] = 0x3333u;
            rc = asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_FILLRECT, dst, stride, 0, 0u, 48u, 24u, 0x07FFu);
            if (rc != ASUKA_GE_ERR_NONE) {
                s2->fail_stage = 10u;
                asuka_ge2d_record_first_err(rc, 10u, now_ms);
                return 0;
            }
            diffs = 0u;
            for (uint16_t y = 0u; y < 32u; y++) {
                for (uint16_t x = 0u; x < 64u; x++) {
                    uint16_t expect = (x < 48u && y < 24u) ? 0x07FFu : 0x3333u;
                    if (dst[(uint32_t)y * 64u + x] != expect) diffs++;
                }
            }
            gerr = (uint16_t)(asuka_ge2d_s2_check_canary(guard0) +
                              asuka_ge2d_s2_check_canary(guard1) +
                              asuka_ge2d_s2_check_canary(guard2));
            if (diffs || gerr) {
                s2->pixel_diffs = (uint16_t)(diffs > 0xFFFFu ? 0xFFFFu : diffs);
                s2->guard_errs = gerr;
                s2->fail_stage = 10u;
                asuka_ge2d_record_first_err(ASUKA_GE_ERR_HW_ERR, 10u, now_ms);
                return 0;
            }
        }

        /* 3. HW BITBLT */
        for (uint32_t p = 0u; p < pixels; p++) dst[p] = 0x2468u;
        uint32_t tb0 = asuka_ge2d_now_ms();
        rc = asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_BITBLT, dst, stride, src, stride, w, h, 0u);
        s2->blit_ms[i] = asuka_ge2d_s2_clamp_ms(asuka_ge2d_now_ms() - tb0);
        if (rc != ASUKA_GE_ERR_NONE) {
            s2->fail_stage = (uint8_t)(3u + i * 2u);
            asuka_ge2d_record_first_err(rc, s2->fail_stage, now_ms);
            return 0;
        }
        diffs = 0u;
        for (uint32_t p = 0u; p < pixels; p++) {
            if (dst[p] != src[p]) diffs++;
        }
        gerr = (uint16_t)(asuka_ge2d_s2_check_canary(guard0) +
                          asuka_ge2d_s2_check_canary(guard1) +
                          asuka_ge2d_s2_check_canary(guard2));
        if (diffs || gerr) {
            s2->pixel_diffs = (uint16_t)(diffs > 0xFFFFu ? 0xFFFFu : diffs);
            s2->guard_errs = gerr;
            s2->fail_stage = (uint8_t)(3u + i * 2u);
            asuka_ge2d_record_first_err(ASUKA_GE_ERR_HW_ERR, s2->fail_stage, now_ms);
            return 0;
        }
        s2->tests_passed++;

        /* Tier 1 extra: mismatched stride BITBLT (src_stride=512, dst_stride=320, 128x64) */
        if (i == 1u) {
            for (uint16_t y = 0u; y < 64u; y++) {
                for (uint16_t x = 0u; x < 256u; x++) src[(uint32_t)y * 256u + x] = asuka_ge2d_s2_pattern(x, y, 99u);
                for (uint16_t x = 0u; x < 160u; x++) dst[(uint32_t)y * 160u + x] = 0x55AAu;
            }
            rc = asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_BITBLT, dst, 320u, src, 512u, 128u, 64u, 0u);
            if (rc != ASUKA_GE_ERR_NONE) {
                s2->fail_stage = 11u;
                asuka_ge2d_record_first_err(rc, 11u, now_ms);
                return 0;
            }
            diffs = 0u;
            for (uint16_t y = 0u; y < 64u; y++) {
                for (uint16_t x = 0u; x < 160u; x++) {
                    uint16_t expect = (x < 128u) ? src[(uint32_t)y * 256u + x] : 0x55AAu;
                    if (dst[(uint32_t)y * 160u + x] != expect) diffs++;
                }
            }
            gerr = (uint16_t)(asuka_ge2d_s2_check_canary(guard0) +
                              asuka_ge2d_s2_check_canary(guard1) +
                              asuka_ge2d_s2_check_canary(guard2));
            if (diffs || gerr) {
                s2->pixel_diffs = (uint16_t)(diffs > 0xFFFFu ? 0xFFFFu : diffs);
                s2->guard_errs = gerr;
                s2->fail_stage = 11u;
                asuka_ge2d_record_first_err(ASUKA_GE_ERR_HW_ERR, 11u, now_ms);
                return 0;
            }
        }
    }

    s2->passed = 1u;
    /* Calibrate minimum beneficial pixel threshold (never below 8192 px). */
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
    g_ge2d.s3_en_clear = 1u;
    g_ge2d.s3_en_cp_copy = 1u;
#endif
    return 1;
}

static __attribute__((unused, noinline)) int asuka_ge2d_stage2_run_once(uint32_t now_ms) {
    if (!ge_requested) return 0;
    if (g_ge2d.stage2.ran) return (int)g_ge2d.stage2.passed;
#if defined(ASUKA_QEMU) || defined(QEMU_SIM) || defined(GE2D_HOST_TEST) || defined(ASUKA_OS3_HOST_TEST)
    (void)now_ms;
    return 0;
#else
    if (!g_ge2d.stage1.stage1_ready || g_ge2d.disabled_by_fault ||
        g_ge2d.ownership_paused || g_ge2d.ota_paused) {
        return 0;
    }
    uint32_t raw_phy = asuka_mpp_phy_alloc(ASUKA_GE2D_S2_TOTAL_BYTES);
    if (!asuka_ge2d_buf_ok((void *)(uintptr_t)raw_phy, ASUKA_GE2D_S2_TOTAL_BYTES)) {
        if (raw_phy) asuka_mpp_phy_free(raw_phy);
        g_ge2d.stage2.ran = 1u;
        g_ge2d.stage2.fail_stage = 12u; /* CMA alloc unavailable */
        g_ge2d.stage2.ran_ms = now_ms;
        asuka_ge2d_record_first_err(ASUKA_GE_ERR_BUSY, 12u, now_ms);
        return 0;
    }
    int ok = asuka_ge2d_stage2_run_with_buf((void *)(uintptr_t)raw_phy, now_ms);
    uintptr_t base = ((uintptr_t)raw_phy + 31u) & ~(uintptr_t)31u;
    uint32_t src_phys = (uint32_t)(base + ASUKA_GE2D_S2_CANARY_BYTES);
    uint32_t dst_phys = (uint32_t)(base + ASUKA_GE2D_S2_CANARY_BYTES * 2u + ASUKA_GE2D_S2_PLANE_BYTES);
    /* CRITICAL SAFETY: Never free an in-flight timed-out buffer; quarantine it instead. */
    if (!asuka_ge2d_is_quarantined(src_phys) && !asuka_ge2d_is_quarantined(dst_phys)) {
        asuka_mpp_phy_free(raw_phy);
    }
    return ok;
#endif
}

#endif /* ASUKA_OS3_GE2D_SELFTEST_H */
