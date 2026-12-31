#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define GE2D_HOST_TEST 1
#define ASUKA_OS3_HOST_TEST 1
#define ASUKA_GE2D_STAGE3_COMPILE_ENABLE 1
#define ASUKA_GE2D_HOST_MMIO_PROVIDED 1
#define V59_CP_ONLY 1
#define PP_MEM_TEST 1
#define PP_MALLOC(n) 0u
#define PP_FREE(p) ((void)0)
static int fake_pp_query(int k, uint32_t *q) {
    (void)k;
    q[0] = 1572864u; q[1] = 0u; q[2] = 600000u; q[3] = 400000u;
    return 0;
}
#define PP_QUERY(k, q) fake_pp_query(k, q)

static uint32_t fake_mmio[0x240u >> 2];
static uint32_t fake_now_ms = 100u;
static int fake_hw_err = 0;
static int fake_timeout = 0;
static uint8_t frame_pool[0x140000] __attribute__((aligned(64)));
static const void *fake_ge_ptr = 0;

static void *phys_to_host(uint32_t phys32) {
    uintptr_t base = (uintptr_t)frame_pool;
    uintptr_t hi = base & ~(uintptr_t)0xFFFFFFFFu;
    uintptr_t full = hi | (uintptr_t)phys32;
    if (full < base || full >= base + sizeof(frame_pool)) full += ((uintptr_t)1u << 32);
    return (void *)full;
}

#define OS38_PIXELS(x) ((uint32_t *)phys_to_host((uint32_t)(x)))
#define CP_TICK() fake_now_ms
#define CP_TS() 0u
#define CP_DIRTY() 0u

static inline volatile uint32_t *asuka_ge2d_mmio_base(void) { return fake_mmio; }
static inline uint32_t asuka_ge2d_now_ms(void) {
    if (fake_timeout) fake_now_ms += 5u;
    return fake_now_ms;
}
static inline int32_t asuka_ge_mutex_take(void *m, uint32_t t) { (void)m; (void)t; return 0; }
static inline int32_t asuka_ge_mutex_give(void *m) { (void)m; return 0; }
static inline void asuka_ge_dcache_clean_inv(void *a, int32_t sz) { (void)a; (void)sz; }
static inline int32_t asuka_ge_clk_is_enabled(uint32_t id) { (void)id; return 1; }
static inline const void *asuka_ge2d_stock_ge_raw(void) { return fake_ge_ptr; }
#define asuka_ge2d_stock_ge_ptr() ((const AsukaGeData *)asuka_ge2d_stock_ge_raw())

static void fake_ge_on_start(volatile uint32_t *mmio) {
    fake_now_ms += 2u;
    if (fake_timeout) { mmio[0x004u >> 2] = (1u << 5); return; }
    if (fake_hw_err) { mmio[0x004u >> 2] = (1u << 1); return; }
    uint32_t out_size = mmio[0x104u >> 2];
    uint16_t w = (uint16_t)(out_size & 0x1FFFu);
    uint16_t h = (uint16_t)((out_size >> 16) & 0x1FFFu);
    uint32_t dst_stride = mmio[0x108u >> 2];
    uint32_t src_stride = mmio[0x018u >> 2];
    uint8_t *dst = (uint8_t *)phys_to_host(mmio[0x110u >> 2]);
    const uint8_t *src = (const uint8_t *)phys_to_host(mmio[0x020u >> 2]);
    for (uint16_t y = 0; y < h; y++) {
        memcpy(dst + (uint32_t)y * dst_stride, src + (uint32_t)y * src_stride, (size_t)w * 2u);
    }
    mmio[0x004u >> 2] = 1u;
}
#define asuka_ge2d_on_start_hook(mmio) fake_ge_on_start(mmio)

#include "ge2d_accel.h"
#include "de_dual_layer.h"

int main(void) {
    AsukaGeData fake_ge_data;
    memset(&g_ge2d, 0, sizeof(g_ge2d));
    memset(&g_de_dual, 0, sizeof(g_de_dual));
    memset(&fake_ge_data, 0, sizeof(fake_ge_data));
    memset(fake_mmio, 0, sizeof(fake_mmio));
    fake_ge_data.lock = (void *)0x1234u;
    fake_ge_data.wait_event = (void *)0x5678u;
    fake_ge_ptr = &fake_ge_data;
    g_ge2d.stage1.ge_ptr = (uint32_t)(uintptr_t)&fake_ge_data;
    g_ge2d.stage1.stage1_ready = 1u;
    g_ge2d.stage2.passed = 1u;
    g_ge2d.stage2.psram_probe_status = 1u;
    g_ge2d.hw_ready = 1u;
    g_ge2d.s3_en_cp_copy = 1u;
    ge_requested = 1u;

    uint8_t *b0 = frame_pool;
    uint8_t *b1 = frame_pool + 0x40000u;
    uint8_t *src_aligned = frame_pool + 0x80000u;
    uint8_t *src_unaligned = frame_pool + 0xC0000u + 28u; /* 28 mod 32 like stock 0x403270BC */
    memset(src_aligned, 0x5A, 0x3FC00u);
    memset(src_unaligned, 0xA5, 0x3FC00u);

    g_de_dual.pp_buf[0] = (uint32_t)(uintptr_t)b0;
    g_de_dual.pp_buf[1] = (uint32_t)(uintptr_t)b1;
    g_de_dual.pp_mode = 2u;
    g_de_dual.pp_ready = 1u;
    g_de_dual.pp_front = 0u;
    de_set(DE_IDLE);

    /* 1. Aligned src -> GE2D BITBLT succeeds */
    asuka_navi_video_cb(0, src_aligned, 0x3FC00u);
    assert(de_state() == DE_READY);
    assert(cp_ge_ok == 1u && cp_ge_fb_count == 0u && cp_ge_fb_reason == 0u);
    assert(b1[0] == 0x5A && b1[0x3FBFFu] == 0x5A);
    g_de_dual.pp_front = 1u;
    de_set(DE_IDLE);

    /* 2. Unaligned src -> instant CPU fallback logged with reason=2 */
    asuka_navi_video_cb(0, src_unaligned, 0x3FC00u);
    assert(de_state() == DE_READY);
    assert(cp_ge_ok == 1u && cp_ge_fb_count == 1u && cp_ge_fb_reason == 2u);
    assert(b0[0] == 0xA5 && b0[0x3FBFFu] == 0xA5);
    g_de_dual.pp_front = 0u;
    de_set(DE_IDLE);

    /* 3. HW error -> instant CPU fallback logged with reason=6 */
    cp_ge_fb_reason = 0u;
    fake_hw_err = 1;
    memset(src_aligned, 0x3C, 0x3FC00u);
    asuka_navi_video_cb(0, src_aligned, 0x3FC00u);
    assert(de_state() == DE_READY);
    assert(cp_ge_fb_count == 2u && cp_ge_fb_reason == 6u);
    assert(b1[0] == 0x3C && b1[0x3FBFFu] == 0x3C);
    fake_hw_err = 0;
    g_de_dual.pp_front = 1u;
    de_set(DE_IDLE);

    /* 4. Timeout -> quarantine dst + disable GE2D + next frame cleanly runs CPU */
    cp_ge_fb_reason = 0u;
    fake_timeout = 1;
    memset(src_aligned, 0x77, 0x3FC00u);
    asuka_navi_video_cb(0, src_aligned, 0x3FC00u);
    assert(de_state() == DE_IDLE); /* front buffer untouched! */
    assert(cp_ge_fb_reason == 5u && g_ge2d.disabled_by_fault == 1u);
    fake_timeout = 0;

    printf("PASS v61_ge_cp_test (GE2D BITBLT + unaligned/hw_err/timeout CPU fallback & logging)\n");
    return 0;
}
