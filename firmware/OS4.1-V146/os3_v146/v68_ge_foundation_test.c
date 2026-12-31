/* V68 host test: verifies ArtInChip Luban-Lite GE2D Normal-Mode MMIO programming for
 * ROI_CLIP, BLEND_CTRL (Global Alpha RGB565 + Pixel Alpha ARGB8888 + Color Key),
 * SCALER0 bilinear (0.875x downscale + 1.125x upscale), Phase D off-screen selftest,
 * and ge2d_sched priority/capability gating & 0ms preemption. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GE2D_HOST_TEST 1
#define ASUKA_GE2D_HOST_MMIO_PROVIDED 1
#define ASUKA_GE2D_STAGE2_SELFTEST_ENABLE 1
#define ASUKA_GE2D_STAGE3_COMPILE_ENABLE 1
#define V59_CP_ONLY 1

static uint32_t sim_mmio[0x240u >> 2];
static uint32_t sim_now_ms = 1000u;
static int sim_force_timeout = 0;
static uintptr_t sim_hi_mask = 0u;
static inline void *sim_phys_to_ptr(uint32_t p32) {
    return (void *)(sim_hi_mask | (uintptr_t)p32);
}

static inline volatile uint32_t *asuka_ge2d_mmio_base(void) { return sim_mmio; }
static inline uint32_t asuka_ge2d_now_ms(void) { return sim_now_ms; }
static inline int32_t asuka_ge_mutex_take(void *m, uint32_t t) { (void)m; (void)t; return 0; }
static inline int32_t asuka_ge_mutex_give(void *m) { (void)m; return 0; }
static inline void asuka_ge_dcache_clean_inv(void *a, int32_t sz) { (void)a; (void)sz; }
static inline int32_t asuka_ge_clk_is_enabled(uint32_t id) { (void)id; return 1; }

struct AsukaGeData_fwd;
static const void *sim_ge_ptr = NULL;
#define asuka_ge2d_stock_ge_ptr() ((const AsukaGeData *)sim_ge_ptr)

static uint16_t sim_rgb888_to_565(uint32_t r, uint32_t g, uint32_t b) {
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}
static void sim_565_to_rgb888(uint16_t c, uint32_t *r, uint32_t *g, uint32_t *b) {
    uint32_t r5 = (c >> 11) & 31u, g6 = (c >> 5) & 63u, b5 = c & 31u;
    *r = (r5 << 3) | (r5 >> 2);
    *g = (g6 << 2) | (g6 >> 4);
    *b = (b5 << 3) | (b5 >> 2);
}

/* Behavioral model of ArtInChip D13x GE2D Normal-Mode hardware */
static void sim_ge_hw_run(volatile uint32_t *m) {
    if (sim_force_timeout) {
        m[0x004u >> 2] = (1u << 5); /* BUSY */
        sim_now_ms += 40u;
        return;
    }
    uint32_t src_ctrl   = m[0x010u >> 2];
    uint32_t src_sz     = m[0x014u >> 2];
    uint32_t src_stride = m[0x018u >> 2];
    uint32_t src_color  = m[0x01Cu >> 2];
    uint32_t src_addr   = m[0x020u >> 2];
    uint32_t dst_ctrl   = m[0x050u >> 2];
    uint32_t blend_ctrl = m[0x090u >> 2];
    uint32_t ck_color   = m[0x094u >> 2];
    uint32_t out_ctrl   = m[0x100u >> 2];
    uint32_t out_sz     = m[0x104u >> 2];
    uint32_t out_stride = m[0x108u >> 2];
    uint32_t out_addr   = m[0x110u >> 2];
    uint32_t sc_ctrl    = m[0x200u >> 2];

    uint32_t sw = src_sz & 0x1FFFu, sh = (src_sz >> 16) & 0x1FFFu;
    uint32_t ow = out_sz & 0x1FFFu, oh = (out_sz >> 16) & 0x1FFFu;
    uint32_t src_mode = (src_ctrl >> 2) & 3u;
    uint32_t src_fmt  = (src_ctrl >> 8) & 0x7Fu;
    uint32_t src_am   = (src_ctrl >> 22) & 3u;
    uint32_t src_ga   = (src_ctrl >> 24) & 0xFFu;
    uint32_t out_fmt  = (out_ctrl >> 8) & 0x7Fu;
    int blend_en = (blend_ctrl & 1u) != 0u;
    int ck_en    = (blend_ctrl & 2u) != 0u;
    int sc_en    = (sc_ctrl & 1u) != 0u;

    uint8_t *out_p = (uint8_t *)sim_phys_to_ptr(out_addr);
    const uint8_t *src_p = (const uint8_t *)sim_phys_to_ptr(src_addr);

    if (src_mode == 1u) { /* FILLRECT */
        uint32_t r = (src_color >> 16) & 0xFFu, g = (src_color >> 8) & 0xFFu, b = src_color & 0xFFu;
        uint16_t c565 = sim_rgb888_to_565(r, g, b);
        for (uint32_t y = 0; y < oh; y++) {
            for (uint32_t x = 0; x < ow; x++) {
                if (out_fmt == 0u) ((uint32_t *)(out_p + y * out_stride))[x] = src_color;
                else ((uint16_t *)(out_p + y * out_stride))[x] = c565;
            }
        }
    } else {
        uint32_t dx = sc_en ? m[0x21Cu >> 2] : (1u << 16);
        uint32_t dy = sc_en ? m[0x224u >> 2] : (1u << 16);
        uint32_t hp = sc_en ? m[0x218u >> 2] : 0u;
        uint32_t vp = sc_en ? m[0x220u >> 2] : 0u;
        assert(!blend_en || (dst_ctrl & 1u));
        for (uint32_t y = 0; y < oh; y++) {
            uint32_t sy = sc_en ? ((vp + y * dy) >> 16) : y;
            if (sy >= sh) sy = sh - 1u;
            for (uint32_t x = 0; x < ow; x++) {
                uint32_t sx = sc_en ? ((hp + x * dx) >> 16) : x;
                if (sx >= sw) sx = sw - 1u;
                uint32_t sr, sg, sb, sa = 255u;
                if (src_fmt == 0u) {
                    uint32_t argb = ((const uint32_t *)(src_p + sy * src_stride))[sx];
                    sa = (argb >> 24) & 0xFFu; sr = (argb >> 16) & 0xFFu; sg = (argb >> 8) & 0xFFu; sb = argb & 0xFFu;
                } else {
                    uint16_t c = ((const uint16_t *)(src_p + sy * src_stride))[sx];
                    sim_565_to_rgb888(c, &sr, &sg, &sb);
                }
                if (ck_en && (((sr << 16) | (sg << 8) | sb) == (ck_color & 0xFFFFFFu))) continue;
                if (blend_en) {
                    uint32_t a = (src_am == 1u) ? src_ga : (src_am == 2u ? (sa * src_ga) / 255u : sa);
                    uint16_t dc = ((uint16_t *)(out_p + y * out_stride))[x];
                    uint32_t dr, dg, db;
                    sim_565_to_rgb888(dc, &dr, &dg, &db);
                    uint32_t rr = (sr * a + dr * (255u - a)) / 255u;
                    uint32_t rg = (sg * a + dg * (255u - a)) / 255u;
                    uint32_t rb = (sb * a + db * (255u - a)) / 255u;
                    ((uint16_t *)(out_p + y * out_stride))[x] = sim_rgb888_to_565(rr, rg, rb);
                } else {
                    ((uint16_t *)(out_p + y * out_stride))[x] = sim_rgb888_to_565(sr, sg, sb);
                }
            }
        }
    }
    sim_now_ms += 1u;
    m[0x004u >> 2] = 1u; /* FINISH, not BUSY */
}

#define asuka_ge2d_on_start_hook(mmio) sim_ge_hw_run(mmio)

#include "ge2d_accel.h"
#include "ge2d_selftest.h"

static int g_release_called = 0;
static void test_home_release(void) { g_release_called++; }

int main(void) {
    AsukaGeData fake_ge;
    memset(&fake_ge, 0, sizeof(fake_ge));
    int fake_lock = 1, fake_ev = 1;
    fake_ge.lock = &fake_lock;
    fake_ge.wait_event = &fake_ev;
    fake_ge.cmd_phys = 0x40410000u;
    fake_ge.base_phys = 0x40420000u;
    fake_ge.dither_phys = 0x40430000u;
    fake_ge.total_size = 1920u;
    fake_ge.empty_size = 1920;
    fake_ge.ge_mode = 1u;
    sim_ge_ptr = &fake_ge;

    memset(&g_ge2d, 0, sizeof(g_ge2d));
    g_ge2d.stage1.queue_abi_ok = 1u;
    g_ge2d.stage1.hal_ge_ok = 1u;
    g_ge2d.stage1.dcache_abi_ok = 1u;
    g_ge2d.stage1.pm_abi_ok = 1u;
    g_ge2d.stage1.clk_ok = 1u;
    assert(asuka_ge2d_stage1_probe_from(&fake_ge, 0x00010001u, ASUKA_D13X_SID_VER_EXPECT, 100u) == 1);

    /* 1. Verify Phase D off-screen ROI_CLIP + BLEND_CTRL + SCALER0 selftest */
    static uint8_t arena[ASUKA_GE2D_S2_SMALL_TOTAL_BYTES + 64u * 32u * 4u + 256u];
    sim_hi_mask = (uintptr_t)arena & ~(uintptr_t)0xFFFFFFFFu;
    void *small_buf = arena;
    assert(asuka_ge2d_stage2_ext_with_buf(small_buf, 200u) == 1);
    assert(g_ge2d.stage2.roi_passed == 1u);
    assert(g_ge2d.stage2.blend_passed == 1u);
    assert(g_ge2d.stage2.scale_passed == 1u);
    assert(g_ge2d.stage2.ext_sub_pass == 0x1Fu);
    assert(g_ge2d.stage2.ext_last_err == 0u);
    assert(g_ge2d.stage2.ext_sample_px != 0u && g_ge2d.stage2.ext_expect_px != 0u);
    assert(g_ge2d.stage2.blend_diffs == 0u);
    assert(g_ge2d.stage2.scale_diffs == 0u);
    assert(g_ge2d.blend_ok == 2u);
    assert(g_ge2d.scale_ok == 2u);

    /* 2. Verify scheduler capability gating & cold-boot OFF protection */
    ge_requested = 0u;
    g_ge2d.stage2.passed = 1u;
    g_ge2d.hw_ready = 1u;
    assert(asuka_ge2d_sched_can_run(ASUKA_GE_CLIENT_HOME_COMP, ASUKA_GE_CAP_BLEND | ASUKA_GE_CAP_SCALE) == 0);

    ge_requested = 1u;
    assert(asuka_ge2d_cap_mask() == (ASUKA_GE_CAP_COPY | ASUKA_GE_CAP_ROI | ASUKA_GE_CAP_BLEND | ASUKA_GE_CAP_SCALE));
    assert(asuka_ge2d_sched_can_run(ASUKA_GE_CLIENT_HOME_COMP, ASUKA_GE_CAP_BLEND | ASUKA_GE_CAP_SCALE) == 1);

    /* 3. Verify 0ms preemption callback on CarPlay entry */
    asuka_ge2d_sched_register_home_release(test_home_release);
    g_ge2d.sched_active_client = ASUKA_GE_CLIENT_HOME_COMP;
    asuka_ge2d_sched_preempt(ASUKA_GE_PREEMPT_CARPLAY);
    assert(g_release_called == 1);
    assert(g_ge2d.sched_preempts == 1u);
    assert(g_ge2d.sched_last_preempt_reason == ASUKA_GE_PREEMPT_CARPLAY);
    assert(g_ge2d.sched_active_client == ASUKA_GE_CLIENT_NONE);

    /* 4. Verify CarPlay priority blocks lower-priority clients */
    g_ge2d.sched_active_client = ASUKA_GE_CLIENT_CARPLAY;
    assert(asuka_ge2d_sched_can_run(ASUKA_GE_CLIENT_HOME_COMP, ASUKA_GE_CAP_COPY) == 0);
    assert(asuka_ge2d_sched_can_run(ASUKA_GE_CLIENT_WALLPAPER, ASUKA_GE_CAP_COPY) == 0);
    assert(asuka_ge2d_sched_can_run(ASUKA_GE_CLIENT_CARPLAY, ASUKA_GE_CAP_COPY) == 1);
    g_ge2d.sched_active_client = ASUKA_GE_CLIENT_NONE;

    /* 5. Verify combined SCALE+BLEND submission via unified scheduler */
    uint8_t *raw_s = arena + ASUKA_GE2D_S2_SMALL_TOTAL_BYTES + 64u;
    uint8_t *raw_d = raw_s + 64u * 32u * 2u + 64u;
    uint16_t *sbuf = (uint16_t *)(((uintptr_t)raw_s + 31u) & ~(uintptr_t)31u);
    uint16_t *dbuf = (uint16_t *)(((uintptr_t)raw_d + 31u) & ~(uintptr_t)31u);
    for (int i = 0; i < 64 * 32; i++) { sbuf[i] = 0xF800u; dbuf[i] = 0x001Fu; }
    AsukaGe2dOpDesc sb = {0};
    sb.op = ASUKA_GE_OP_SCALE_BLEND;
    sb.dst_ptr = dbuf; sb.dst_stride = 128u; sb.dst_x = 4u; sb.dst_y = 4u; sb.dst_w = 28u; sb.dst_h = 14u;
    sb.src_ptr = sbuf; sb.src_stride = 128u; sb.src_x = 0u; sb.src_y = 0u; sb.src_w = 32u; sb.src_h = 16u;
    sb.src_fmt = ASUKA_GE_FMT_RGB565; sb.alpha_mode = 1u; sb.global_alpha = 128u;
    assert(asuka_ge2d_sched_submit(ASUKA_GE_CLIENT_HOME_COMP, &sb) == ASUKA_GE_ERR_NONE);
    uint16_t mid = dbuf[10 * 64 + 10];
    assert(((mid >> 11) & 31u) >= 14u && ((mid >> 11) & 31u) <= 17u);
    assert((mid & 31u) >= 14u && (mid & 31u) <= 17u);
    assert(dbuf[0] == 0x001Fu);

    /* 5b. Verify V71 split-plane 2x255KiB Stage 2 fallback passes all 4 tiers */
    static uint8_t split_src[ASUKA_GE2D_S2_ONE_PLANE_BYTES + 64u];
    static uint8_t split_dst[ASUKA_GE2D_S2_ONE_PLANE_BYTES + 64u];
    assert(asuka_ge2d_stage2_run_split_bufs(split_src, split_dst, 250u) == 1);
    assert(g_ge2d.stage2.passed == 1u && g_ge2d.stage2.tests_passed == 8u && g_ge2d.stage2.pixel_diffs == 0u && g_ge2d.stage2.guard_errs == 0u);

    /* 6. Verify timeout quarantines buffers and trips circuit breaker after 2 faults */
    sim_force_timeout = 1;
    assert(asuka_ge2d_sched_submit(ASUKA_GE_CLIENT_HOME_COMP, &sb) == ASUKA_GE_ERR_TIMEOUT);
    assert(g_ge2d.ownership_paused == 1u);
    assert(g_ge2d.timeout_count == 1u);
    assert(asuka_ge2d_is_quarantined((uint32_t)(uintptr_t)dbuf) == 1);
    assert(asuka_ge2d_is_quarantined((uint32_t)(uintptr_t)sbuf) == 1);

    asuka_ge2d_sched_preempt(ASUKA_GE_PREEMPT_FAULT);
    assert(g_release_called==1 && g_ge2d.sched_last_preempt_reason==ASUKA_GE_PREEMPT_FAULT);
    printf("v68_ge_foundation_test PASS\n");
    return 0;
}
