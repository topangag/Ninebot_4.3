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
static uint32_t mock_irq_word;
#define V141_IRQ_WORD mock_irq_word
#include "v141_fence.h"

static uint32_t mock_cma_free = 311492u;
static uint32_t mock_sys_free = 700u * 1024u;
static uint32_t mock_mallocs = 0u, mock_frees = 0u, mock_cma_allocs = 0u, mock_cma_frees = 0u;
static uint32_t mock_fb_cur = 0x40680020u;
#define PP_FB_IDLE_MOCK mock_fb_cur

static int mock_pp_query(int k, uint32_t *q) {
    q[0] = 1572864u;
    q[1] = 0u;
    q[2] = k ? mock_cma_free : mock_sys_free;
    q[3] = k ? mock_cma_free : mock_sys_free;
    return 0;
}
#define PP_QUERY(k, q) mock_pp_query(k, q)

static uint8_t frame_pool[0x180000] __attribute__((aligned(64)));
static uint32_t mock_cma_alloc(uint32_t n) {
    assert(n == 261120u);
    if (mock_cma_free <= n + 1024u) return 0u;
    mock_cma_free -= (n + 1048u);
    mock_cma_allocs++;
    return 0x40700000u;
}
static void mock_cma_free_fn(uint32_t p) {
    assert(p == 0x40700000u);
    mock_cma_free += 262168u;
    mock_cma_frees++;
}
static uint32_t mock_sys_alloc(uint32_t n) {
    assert(n == 261152u);
    mock_mallocs++;
    mock_sys_free -= (n + 24u);
    return 0x40500000u;
}
static void mock_sys_free_fn(uint32_t p) {
    assert(p == 0x40500000u);
    mock_frees++;
    mock_sys_free += 261176u;
}
#define asuka_mpp_phy_alloc(n) mock_cma_alloc(n)
#define asuka_mpp_phy_free(p) mock_cma_free_fn(p)
#define PP_MALLOC(n) mock_sys_alloc(n)
#define PP_FREE(p) mock_sys_free_fn(p)

static uint32_t fake_mmio[0x240u >> 2];
static uint32_t fake_now_ms = 100u;
static const void *fake_ge_ptr = 0;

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
static inline uint32_t asuka_ge2d_now_ms(void) { return fake_now_ms; }
static inline int32_t asuka_ge_mutex_take(void *m, uint32_t t) { (void)m; (void)t; return 0; }
static inline int32_t asuka_ge_mutex_give(void *m) { (void)m; return 0; }
static inline void asuka_ge_dcache_clean_inv(void *a, int32_t sz) { (void)a; (void)sz; }
static inline int32_t asuka_ge_clk_is_enabled(uint32_t id) { (void)id; return 1; }
static inline const void *asuka_ge2d_stock_ge_raw(void) { return fake_ge_ptr; }
#define asuka_ge2d_stock_ge_ptr() ((const AsukaGeData *)asuka_ge2d_stock_ge_raw())

static void fake_ge_on_start(volatile uint32_t *mmio) {
    fake_now_ms += 2u;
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
    mock_irq_word=1;
    assert(!pp_fb_idle_probe(0x40700000u) && !pp_fb_idle && !pp_fb_idle_ever);
    mock_irq_word=0;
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

    /* Test 1: Defer FB_IDLE during LVGL reveal -> 1x CMA, 0 mallocs, then upgrade after reveal! */
    ge_requested = 0u;
    pp_fb_idle_defer = 1u;
    assert(asuka_de_pp_ensure(261120u) == 1);
    assert(g_de_dual.pp_mode == 1u && pp_fb_idle == 0u && mock_mallocs == 0u);
    pp_fb_idle_defer = 0u;
    assert(asuka_de_pp_upgrade_fb_idle() == 1);
    assert(g_de_dual.pp_mode == 2u);
    assert(g_de_dual.pp_buf[0] == 0x40700000u);
    assert(g_de_dual.pp_buf[1] == 0x406bfc20u);
    assert(pp_fb_idle == 0x406bfc20u && pp_fb_idle_ever == 1u);
    assert(mock_mallocs == 0u && mock_sys_free == 700u * 1024u);
    assert(asuka_de_retire() == 1);
    assert(pp_fb_idle == 0u && mock_cma_frees == 1u && mock_frees == 0u);

    /* Test 2: GE2D ON -> 3-slot mode uses CMA + FB_IDLE + guarded PSRAM! */
    ge_requested = 1u;
    pp_fb_idle_defer = 0u;
    assert(asuka_de_pp_ensure(261120u) == 1);
    assert(g_de_dual.pp_mode == 3u);
    assert(g_de_dual.pp_buf[0] == 0x40700000u);
    assert(g_de_dual.pp_buf[1] == 0x406bfc20u);
    assert(g_de_dual.pp_buf[2] == 0x40500000u);
    assert(mock_mallocs == 1u);

    /* Test 3: 3-slot concurrent ring rotation while GUI waits on VSync */
    pp_disp_slot = 0u;
    pp_pending_slot = 0u;
    g_de_dual.pp_front = 0u;
    de_set(DE_IDLE);

    uint8_t *src = frame_pool + 0xC0000u;
    /* Frame 1 -> callback picks slot 2 (since disp=0, pend=0) */
    memset(src, 0x11, 0x3FC00u);
    asuka_navi_video_cb(0, src, 0x3FC00u);
    assert(de_state() == DE_READY && g_de_dual.pp_front == 2u);
    assert(((uint8_t *)phys_to_host(0x40500000u))[0] == 0x11);

    /* GUI submits slot 2 to DE and releases DE_IDLE BEFORE VSync finishes */
    pp_pending_slot = 2u;
    de_set(DE_IDLE);

    /* Frame 2 arrives DURING VSync wait -> callback MUST succeed (0 busy) and pick slot 1! */
    memset(src, 0x22, 0x3FC00u);
    asuka_navi_video_cb(0, src, 0x3FC00u);
    assert(de_state() == DE_READY && g_de_dual.pp_front == 1u);
    assert(cp_busy_n == 0u);
    assert(((uint8_t *)phys_to_host(0x406bfc20u))[0] == 0x22);

    /* VSync finishes -> disp becomes 2; GUI submits slot 1 and releases DE_IDLE */
    pp_disp_slot = 2u;
    pp_pending_slot = 1u;
    de_set(DE_IDLE);

    /* Frame 3 arrives DURING VSync wait -> callback MUST pick slot 0 (freed after VSync)! */
    memset(src, 0x33, 0x3FC00u);
    asuka_navi_video_cb(0, src, 0x3FC00u);
    assert(de_state() == DE_READY && g_de_dual.pp_front == 0u);
    assert(cp_busy_n == 0u);
    assert(((uint8_t *)phys_to_host(0x40700000u))[0] == 0x33);

    /* Sparse duplicate check skips identical frame */
    pp_disp_slot = 1u;
    pp_pending_slot = 0u;
    de_set(DE_IDLE);
    uint32_t ok_before = cp_ge_ok;
    asuka_navi_video_cb(0, src, 0x3FC00u);
    assert(de_state() == DE_IDLE && cp_ge_ok == ok_before && cp_dup_n == 1u);

    /* Clean retire releases CMA + PSRAM and clears FB_IDLE without freeing FB_IDLE */
    assert(asuka_de_retire() == 1);
    assert(pp_fb_idle == 0u && mock_cma_frees == mock_cma_allocs && mock_frees == mock_mallocs);
    assert(mock_sys_free == 700u * 1024u);

    printf("PASS v62_mem_slot3_test (FB_IDLE +255KiB zero-copy + 3-slot lock-free ring + sparse dup)\n");
    return 0;
}
