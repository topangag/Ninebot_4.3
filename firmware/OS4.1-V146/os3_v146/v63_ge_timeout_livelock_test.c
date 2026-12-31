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

static uint32_t fake_mmio[0x240u >> 2];
static uint32_t fake_now_ms = 100u;
static int sim_preempt_mode = 0; /* 1: 15ms preemption (now <30ms); 2: 35ms preemption with FINISH ready */
static const void *fake_ge_ptr = 0;
static uint8_t frame_pool[0x180000] __attribute__((aligned(64)));

static int mock_pp_query(int k, uint32_t *q) {
    (void)k;
    q[0] = 1572864u; q[1] = 0u; q[2] = 600000u; q[3] = 400000u;
    return 0;
}
#define PP_QUERY(k, q) mock_pp_query(k, q)
#define PP_MALLOC(n) 0u
#define PP_FREE(p) ((void)0)

static void *phys_to_host(uint32_t phys32) {
    if (phys32 == 0x40700000u) return frame_pool + 0x00000u;
    if (phys32 == 0x406bfc20u) return frame_pool + 0x40000u;
    if (phys32 == 0x40500000u) return frame_pool + 0x80000u;
    if (phys32 == (uint32_t)(uintptr_t)(frame_pool + 0xC0000u)) return frame_pool + 0xC0000u;
    return frame_pool + 0x100000u;
}
#define OS38_PIXELS(x) ((uint32_t *)phys_to_host((uint32_t)(x)))
#define CP_TICK() fake_now_ms
#define CP_TS() 0u
#define CP_DIRTY() 0u

static inline volatile uint32_t *asuka_ge2d_mmio_base(void) { return fake_mmio; }
static inline uint32_t asuka_ge2d_now_ms(void) {
    if (sim_preempt_mode == 1) {
        fake_now_ms += 15u; /* 15ms preemption -> old 12ms deadline failed, new 30ms succeeds! */
        fake_mmio[0x004u >> 2] = 1u;
    } else if (sim_preempt_mode == 2) {
        fake_now_ms += 35u; /* >30ms preemption, but hardware already finished (FINISH=1, BUSY=0) */
        fake_mmio[0x004u >> 2] = 1u;
    }
    return fake_now_ms;
}
static inline int32_t asuka_ge_mutex_take(void *m, uint32_t t) { (void)m; (void)t; return 0; }
static inline int32_t asuka_ge_mutex_give(void *m) { (void)m; return 0; }
static inline void asuka_ge_dcache_clean_inv(void *a, int32_t sz) { (void)a; (void)sz; }
static inline int32_t asuka_ge_clk_is_enabled(uint32_t id) { (void)id; return 1; }
static inline const void *asuka_ge2d_stock_ge_raw(void) { return fake_ge_ptr; }
#define asuka_ge2d_stock_ge_ptr() ((const AsukaGeData *)asuka_ge2d_stock_ge_raw())

static void fake_ge_on_start(volatile uint32_t *mmio) {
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
    if (sim_preempt_mode) {
        /* First poll sees BUSY (0x30), then preemption advances clock and sets FINISH (1). */
        mmio[0x004u >> 2] = 0x30u;
    } else {
        mmio[0x004u >> 2] = 1u;
    }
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

    g_de_dual.pp_buf[0] = 0x40700000u;
    g_de_dual.pp_buf[1] = 0x406bfc20u;
    g_de_dual.pp_buf[2] = 0x40500000u;
    g_de_dual.pp_mode = 3u;
    g_de_dual.pp_ready = 1u;
    g_de_dual.pp_front = 1u;
    pp_disp_slot = 1u;
    pp_pending_slot = 1u;
    de_set(DE_IDLE);

    uint8_t *src = frame_pool + 0xC0000u;

    /* Test 1: 15ms RTOS preemption survives new 30ms deadline with ZERO timeout/quarantine */
    sim_preempt_mode = 1;
    memset(src, 0x44, 0x3FC00u);
    asuka_navi_video_cb(0, src, 0x3FC00u);
    assert(de_state() == DE_READY && cp_ge_ok == 1u && g_ge2d.timeout_count == 0u && !g_ge2d.disabled_by_fault);
    assert(g_ge2d.stage2.quarantined_count == 0u);

    /* Test 2: >30ms preemption where HW already set FINISH is accepted cleanly (no false timeout) */
    pp_disp_slot = 0u;
    pp_pending_slot = 0u;
    de_set(DE_IDLE);
    sim_preempt_mode = 2;
    memset(src, 0x55, 0x3FC00u);
    asuka_navi_video_cb(0, src, 0x3FC00u);
    assert(de_state() == DE_READY && cp_ge_ok == 2u && g_ge2d.timeout_count == 0u && !g_ge2d.disabled_by_fault);
    assert(g_ge2d.stage2.quarantined_count == 0u);

    /* Force the only free slot to be borrowed. Never DMA into LVGL storage. */
    pp_fb_idle=0x406bfc20u;
    pp_disp_slot=0; pp_pending_slot=2; de_set(DE_IDLE);
    memset(src,0x65,0x3FC00u);
    asuka_navi_video_cb(0,src,0x3FC00u);
    assert(de_state()==DE_READY && g_de_dual.pp_front==1 && cp_ge_ok==2 && cp_ge_fb_reason==8);
    pp_disp_slot=pp_pending_slot=0; de_set(DE_IDLE);
    memset(src,0x68,0x3FC00u);
    asuka_navi_video_cb(0,src,0x3FC00u);
    assert(de_state()==DE_READY && g_de_dual.pp_front==2 && cp_ge_ok==3);
    /* Test 3: Even if slot 0 IS quarantined & GE2D disabled, 3-slot NEVER livelocks (degrades to slots 1 & 2) */
    sim_preempt_mode = 0;
    asuka_ge2d_quarantine_add(0x40700000u);
    g_ge2d.disabled_by_fault = 1u;
    pp_disp_slot = 1u;
    pp_pending_slot = 1u;
    g_de_dual.pp_front = 1u;
    de_set(DE_IDLE);
    memset(src, 0x66, 0x3FC00u);
    asuka_navi_video_cb(0, src, 0x3FC00u);
    assert(de_state() == DE_READY && g_de_dual.pp_front == 2u); /* skipped quarantined slot 0, picked slot 2! */
    assert(((uint8_t *)phys_to_host(0x40500000u))[0] == 0x66);

    /* Next frame when disp=2, pend=2 -> skips quarantined slot 0, picks slot 1! */
    pp_disp_slot = 2u;
    pp_pending_slot = 2u;
    de_set(DE_IDLE);
    memset(src, 0x77, 0x3FC00u);
    asuka_navi_video_cb(0, src, 0x3FC00u);
    assert(de_state() == DE_READY && g_de_dual.pp_front == 1u);
    assert(((uint8_t *)phys_to_host(0x406bfc20u))[0] == 0x77);

    printf("PASS v63_ge_timeout_livelock_test (30ms deadline + post-deadline FINISH + zero-livelock 3-slot)\n");
    return 0;
}
