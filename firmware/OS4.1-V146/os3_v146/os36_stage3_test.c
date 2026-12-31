/* OS3.9.10 (Stage 3): Host verification for self-test-gated real-path GE2D offload,
 * manual switch, CarPlay 480x272 cp_copy_ge2d + race/duplicate/quarantine,
 * ARGB8888/RGB565 pixel-threshold gating, and OTA/ownership instant CPU fallback. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Simulated MMIO only. Production remains compiled out. */
#define ASUKA_GE2D_STAGE3_COMPILE_ENABLE 1
#define GE2D_HOST_TEST                1
#define ASUKA_GE2D_HOST_MMIO_PROVIDED 1
#define ASUKA_OS3_HOST_TEST           1

static uint32_t g_mmio[0x240u >> 2];
static uint32_t g_now_ms = 1000u;
static uint32_t g_cp_ts  = 100u;
static uint32_t g_cp_dirty = 0u;
static int      g_mock_mode = 0; /* 0=ok, 1=timeout, 2=race_ts */
static int      g_mutex_held = 0;
static int      g_phy_free_calls = 0;

/* Large contiguous mock CMA arena so all buffers share the same 64-bit upper bits */
static uint8_t  g_arena[2 * 1024 * 1024] __attribute__((aligned(64)));

static inline void *mock_phys_to_ptr(uint32_t phys32) {
    uintptr_t base = (uintptr_t)g_arena;
    uintptr_t hi = base & ~(uintptr_t)0xFFFFFFFFu;
    uintptr_t full = hi | (uintptr_t)phys32;
    if (full < base || full >= base + sizeof(g_arena)) {
        full += ((uintptr_t)1u << 32);
    }
    return (void *)full;
}

static uint16_t mock_argb8888_to_rgb565(uint32_t argb) {
    uint16_t r = (uint16_t)((argb >> 19) & 0x1Fu);
    uint16_t g = (uint16_t)((argb >> 10) & 0x3Fu);
    uint16_t b = (uint16_t)((argb >> 3)  & 0x1Fu);
    return (uint16_t)((r << 11) | (g << 5) | b);
}

static inline volatile uint32_t *asuka_ge2d_mmio_base(void) { return g_mmio; }
static inline uint32_t asuka_ge2d_now_ms(void) {
    if (g_mock_mode == 1) g_now_ms += 4u;
    return g_now_ms;
}
static inline int32_t asuka_ge_mutex_take(void *m, uint32_t t) {
    (void)m; (void)t;
    if (g_mutex_held) return -1;
    g_mutex_held = 1;
    return 0;
}
static inline int32_t asuka_ge_mutex_give(void *m) {
    (void)m;
    assert(g_mutex_held == 1);
    g_mutex_held = 0;
    return 0;
}
static inline void asuka_ge_dcache_clean_inv(void *a, int32_t sz) {
    assert((((uintptr_t)a) & 31u) == 0u);
    assert(sz > 0 && (sz & 31) == 0);
}
static inline int32_t asuka_ge_clk_is_enabled(uint32_t id) { assert(id == 28u); return 1; }

static const void *g_mock_ge_ptr = 0;
static inline const void *asuka_ge2d_stock_ge_raw(void) { return g_mock_ge_ptr; }
#define asuka_ge2d_stock_ge_ptr() ((const AsukaGeData *)asuka_ge2d_stock_ge_raw())

static void mock_ge_exec(volatile uint32_t *mmio) {
    assert(mmio[0x000u >> 2] == 0u); /* GE_CTRL IRQ always disabled */
    if (g_mock_mode == 1) {
        mmio[0x004u >> 2] = (1u << 5); /* BUSY -> timeout */
        return;
    }
    uint32_t src_ctrl   = mmio[0x010u >> 2];
    uint32_t out_ctrl   = mmio[0x100u >> 2];
    uint32_t out_size   = mmio[0x104u >> 2];
    uint32_t out_stride = mmio[0x108u >> 2];
    uint32_t out_addr   = mmio[0x110u >> 2];
    assert((src_ctrl & 1u) == 1u);
    uint16_t w = (uint16_t)(out_size & 0x1FFFu);
    uint16_t h = (uint16_t)((out_size >> 16) & 0x1FFFu);
    uint32_t fmt = (out_ctrl >> 8) & 0x7Fu;

    if (((src_ctrl >> 2) & 3u) == 1u) {
        if (fmt == 0u) {
            /* ARGB8888 fill */
            uint32_t *dst32 = (uint32_t *)mock_phys_to_ptr(out_addr);
            uint32_t dp = out_stride >> 2;
            uint32_t c32 = mmio[0x01Cu >> 2];
            for (uint16_t y = 0u; y < h; y++)
                for (uint16_t x = 0u; x < w; x++) dst32[(uint32_t)y * dp + x] = c32;
        } else {
            /* RGB565 fill */
            uint16_t *dst16 = (uint16_t *)mock_phys_to_ptr(out_addr);
            uint32_t dp = out_stride >> 1;
            uint16_t c16 = mock_argb8888_to_rgb565(mmio[0x01Cu >> 2]);
            for (uint16_t y = 0u; y < h; y++)
                for (uint16_t x = 0u; x < w; x++) dst16[(uint32_t)y * dp + x] = c16;
        }
    } else {
        uint32_t src_stride = mmio[0x018u >> 2];
        uint32_t src_addr   = mmio[0x020u >> 2];
        const uint16_t *src = (const uint16_t *)mock_phys_to_ptr(src_addr);
        uint16_t *dst = (uint16_t *)mock_phys_to_ptr(out_addr);
        uint32_t sp = src_stride >> 1, dp = out_stride >> 1;
        for (uint16_t y = 0u; y < h; y++)
            for (uint16_t x = 0u; x < w; x++) dst[(uint32_t)y * dp + x] = src[(uint32_t)y * sp + x];
        if (g_mock_mode == 2) g_cp_ts++; /* Simulate VE mid-blit overwrite */
    }
    g_now_ms += 1u;
    mmio[0x004u >> 2] = (1u << 0); /* FINISH */
}
#define asuka_ge2d_on_start_hook(mmio) mock_ge_exec(mmio)

#define CP_TICK()  g_now_ms
#define CP_TS()    g_cp_ts
#define CP_DIRTY() g_cp_dirty

static int no_stage;
#define GE_CP_TEST_ALLOC() (no_stage ? (uint32_t *)0 : (uint32_t *)(g_arena + 64))
#include "ge2d_accel.h"
#include "de_dual_layer.h"
#include "ge2d_selftest.h"

/* Override asuka_mpp_phy_free in a local helper check for quarantine safety */
static void test_setup_passed_stage2(AsukaGeData *ge, int *lock_obj, int *ev_obj) {
    memset(&g_ge2d, 0, sizeof(g_ge2d));
    memset(&cp_stats, 0, sizeof(cp_stats));
    cp_reset();
    memset(g_mmio, 0, sizeof(g_mmio));
    memset(ge, 0, sizeof(*ge));
    ge->lock = lock_obj;
    ge->wait_event = ev_obj;
    ge->ge_mode = 1u;
    ge->cmd_phys = 0x40710000u;
    ge->base_phys = 0x40710000u;
    ge->dither_phys = 0x40720000u;
    ge->total_size = 0x780u;
    ge->empty_size = 0x780;
    g_mock_ge_ptr = ge;
    g_mock_mode = 0;
    g_mutex_held = 0;
    g_now_ms = 1000u;
    g_cp_ts = 100u;
    g_cp_dirty = 0u;
    g_ge2d.stage1.queue_abi_ok = 1u;
    g_ge2d.stage1.hal_ge_ok = 1u;
    assert(asuka_ge2d_stage1_probe_from(ge, 0x00010000u, ASUKA_D13X_SID_VER_EXPECT, 1000u) == 1);
    assert(asuka_ge2d_stage2_run_with_buf(g_arena, 1000u) == 1);
}

int main(void) {
    int lock_obj = 1, ev_obj = 1;
    AsukaGeData ge;

    /* 1. Stage 2 gate: before Stage 2 passes, Stage 3 MUST be locked out */
    memset(&g_ge2d, 0, sizeof(g_ge2d));
    g_ge2d.stage1.stage1_ready = 1u;
    g_ge2d.hw_ready = 1u;
    assert(asuka_ge2d_stage3_ready() == 0);

    /* 2. Stage 2 pass + V126 default-ON switch (explicitly test OFF gate first) */
    test_setup_passed_stage2(&ge, &lock_obj, &ev_obj);
    assert(ge_requested == 1u && asuka_ge2d_stage3_ready());
    ge_requested = 0u;
    assert(!asuka_ge2d_stage3_ready());
    assert(g_ge2d.s3_en_clear == 1u && g_ge2d.s3_en_cp_copy == 1u);

    uint32_t *src_fb = (uint32_t *)(g_arena + 700032);  /* 32B aligned */
    uint32_t *dst_fb = (uint32_t *)(g_arena + 1000000); /* 32B aligned */
    uint32_t *old_fb = (uint32_t *)(g_arena + 1300032); /* 32B aligned */
    uint32_t count = 480u * 272u / 2u;
    for (uint32_t i = 0u; i < count; i++) {
        src_fb[i] = 0x11223344u ^ i;
        old_fb[i] = 0x55667788u;
        dst_fb[i] = 0x0u;
    }

    g_now_ms=200000u;
    assert(!ge_cp_gui_path());
    assert(asuka_de_cp_copy_ge2d(dst_fb, src_fb, old_fb, count, g_cp_ts) == 1);
    assert(g_ge2d.s3_carplay_blits == 0u && dst_fb[123] == src_fb[123]);
    ge_requested=1;
    assert(ge_cp_gui_path());
    ge_requested=0;
    assert(!ge_cp_gui_path());
    ge_requested=1;
    assert(ge_cp_gui_path());
    memset(dst_fb, 0, count * 4u);
    assert(asuka_de_cp_copy_ge2d(dst_fb, src_fb, old_fb, count, g_cp_ts) == 1);
    assert(g_ge2d.s3_carplay_blits == 1u && dst_fb[0] == src_fb[0] && dst_fb[count - 1u] == src_fb[count - 1u]);

    /* 3. Duplicate frame skip -> no GE submit */
    assert(asuka_de_cp_copy_ge2d(dst_fb, src_fb, src_fb, count, g_cp_ts) == 0);
    assert(g_ge2d.s3_carplay_blits == 1u && cp_stats.duplicate == 1u);

    /* 4. Timestamp race mid-blit -> abort without committing */
    g_mock_mode = 2;
    assert(asuka_de_cp_copy_ge2d(dst_fb, src_fb, old_fb, count, g_cp_ts) == 0);
    assert(g_ge2d.s3_carplay_blits == 1u && cp_stats.races == 1u);
    g_mock_mode = 0;

    /* 5. ARGB8888 & RGB565 pixel-threshold gating + last_op/dst/w/h diagnostics */
    uint32_t *argb_buf = (uint32_t *)(g_arena + 1600000);
    uint32_t fb_before = g_ge2d.fallback_count;
    asuka_ge2d_fillrect_argb8888(argb_buf, 480u * 4u, 0xFF112233u); /* 1920 px < 8192 -> CPU */
    assert(g_ge2d.s3_argb_fills == 0u && g_ge2d.fallback_count == fb_before + 1u);
    asuka_ge2d_fillrect_argb8888(argb_buf, 480u * 32u, 0xFF445566u); /* 15360 px >= 8192 -> GE2D */
    assert(g_ge2d.s3_argb_fills == 1u && argb_buf[15359] == 0xFF445566u);
    assert(g_ge2d.last_op == ASUKA_GE_OP_FILL_ARGB && g_ge2d.last_w == 480u && g_ge2d.last_h == 32u &&
           g_ge2d.last_dst == (uint32_t)(uintptr_t)argb_buf);

    uint16_t *rgb_buf = (uint16_t *)(g_arena + 1700032);
    assert(asuka_ge2d_fillrect_rgb565(rgb_buf, 128u, 64u, 0xF800u) == 0); /* 8192 px -> GE2D */
    assert(rgb_buf[8191] == 0xF800u);

    /* 6. OTA preemption -> instant CPU fallback */
    g_ge2d.ota_paused = 1u;
    assert(asuka_de_cp_copy_ge2d(dst_fb, src_fb, old_fb, count, g_cp_ts) == 1);
    assert(g_ge2d.s3_carplay_blits == 1u); /* stayed on CPU */
    g_ge2d.ota_paused = 0u;

    /* 7. Timeout in cp_copy_ge2d -> quarantine dst, return 0 (no flip), keep previous frame */
    g_mock_mode = 1;
    assert(asuka_de_cp_copy_ge2d(dst_fb, src_fb, old_fb, count, g_cp_ts) == 0);
    assert(asuka_ge2d_is_quarantined((uint32_t)(uintptr_t)dst_fb) == 1);
    assert(asuka_ge2d_is_quarantined((uint32_t)(uintptr_t)src_fb) == 1);
    assert(g_ge2d.timeout_count == 1u && g_ge2d.s3_carplay_blits == 1u);
    /* Subsequent call on quarantined dst_fb immediately returns 0 without touching buffer */
    g_mock_mode = 0;
    assert(asuka_de_cp_copy_ge2d(dst_fb, src_fb, old_fb, count, g_cp_ts) == 0);
    /* Regression: fresh non-quarantined dst_fb2 with quarantined src_fb falls back to CPU cp_copy (no freeze!) */
    uint32_t *dst_fb2 = (uint32_t *)(g_arena + 1732800); /* 32B aligned, clean */
    memset(dst_fb2, 0, count * 4u);
    assert(asuka_de_cp_copy_ge2d(dst_fb2, src_fb, old_fb, count, g_cp_ts) == 1);
    assert(dst_fb2[0] == src_fb[0] && dst_fb2[count - 1u] == src_fb[count - 1u]);

    /* 8. First-fault latch immutability (subsequent faults never overwrite first_err/stage/ms) */
    assert(g_ge2d.first_err == ASUKA_GE_ERR_TIMEOUT && g_ge2d.first_err_stage == 31u);
    uint32_t first_ms_saved = g_ge2d.first_err_ms;
    asuka_ge2d_record_first_err(ASUKA_GE_ERR_HW_ERR, 99u, first_ms_saved + 5000u);
    assert(g_ge2d.first_err == ASUKA_GE_ERR_TIMEOUT && g_ge2d.first_err_stage == 31u &&
           g_ge2d.first_err_ms == first_ms_saved);

    /* Toggling must not clear a fault. A fresh setup models a cold boot. */
    ge_requested=0; ge_requested=1;
    assert(!ge_cp_gui_path());
    test_setup_passed_stage2(&ge, &lock_obj, &ev_obj);
    assert(ge_cp_gui_path());
    uint32_t *mailbox=src_fb+7;
    assert(((uintptr_t)mailbox & 31u)==28u);
    no_stage=1;
    assert(asuka_de_cp_copy_ge2d(dst_fb,mailbox,old_fb,count,g_cp_ts)==1);
    assert(!g_ge2d.s3_carplay_blits && g_ge2d.first_err_stage==32u);
    asuka_de_pp_release();
    no_stage=0;
    for(unsigned frame=0;frame<3;frame++) {
        mailbox[0]=frame+42;
        assert(asuka_de_cp_copy_ge2d(dst_fb,mailbox,old_fb,count,g_cp_ts)==1);
        assert(!memcmp(dst_fb,mailbox,count*4u));
        assert(g_mmio[0x20/4]==(uint32_t)(uintptr_t)ge_cp_stage);
    }
    assert(g_ge2d.s3_carplay_blits==3u);
    g_mock_mode=1;
    assert(!asuka_de_cp_copy_ge2d(dst_fb,mailbox,old_fb,count,g_cp_ts));
    assert(!ge_cp_gui_path() && asuka_ge2d_is_quarantined((uint32_t)(uintptr_t)ge_cp_stage));
    assert(!asuka_ge2d_is_quarantined((uint32_t)(uintptr_t)mailbox));
    uint32_t before=dst_fb[0];
    asuka_ge2d_fillrect_argb8888(dst_fb,count,0xFF000000u);
    assert(dst_fb[0]==before);
    assert(asuka_ge2d_fillrect_rgb565((uint16_t *)dst_fb,480,272,0)==-1);
    assert(asuka_ge2d_bitblt_rgb565((uint16_t *)dst_fb,960,(uint16_t *)src_fb,960,480,272)==-1);
    assert(dst_fb[0]==before);
    asuka_de_pp_release();
    assert(!ge_cp_stage);
    (void)g_phy_free_calls;

    puts("PASS OS3914 real mailbox alignment, 3 staged frames, low CMA, timeout isolation, Stage 3 self-test gate, manual switch, cp_copy_ge2d, race/dup/quarantine fallback, first-fault latch, ARGB/RGB565 threshold, OTA fallback");
    return 0;
}
