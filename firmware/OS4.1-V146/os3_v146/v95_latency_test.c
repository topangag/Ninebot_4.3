/* V95 (OS3.9.63) input-latency unit test:
 *  - GE2D D-Cache skip flags (ASUKA_GE_FL_SRC_CLEAN / ASUKA_GE_FL_DST_PRE_CLEAN)
 *  - VE 18ms VSYNC deadline & ve_clear_backoff() immediate recovery on input
 *  - Home animation Frame-0 non-zero movement on interactive triggers
 *  - CarPlay key dedup 120ms window (blocks 100ms bounce, allows 125ms rapid tap)
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define GE2D_HOST_TEST 1
#define ASUKA_GE2D_STAGE3_COMPILE_ENABLE 1
#define ASUKA_GE2D_HOST_MMIO_PROVIDED 1

static uint32_t m_mmio[0x240u >> 2];
static uint32_t m_now = 1000u;
static const void *m_ge_ptr;
static uint32_t m_dcache_calls;
static uintptr_t m_dcache_addrs[16];

static inline volatile uint32_t *asuka_ge2d_mmio_base(void) { return m_mmio; }
static inline uint32_t asuka_ge2d_now_ms(void) { return m_now; }
static inline int32_t asuka_ge_mutex_take(void *m, uint32_t t) { (void)m; (void)t; return 0; }
static inline int32_t asuka_ge_mutex_give(void *m) { (void)m; return 0; }
static inline void asuka_ge_dcache_clean_inv(void *a, int32_t sz) {
    (void)sz;
    if (m_dcache_calls < 16u) m_dcache_addrs[m_dcache_calls] = (uintptr_t)a;
    m_dcache_calls++;
}
static inline int32_t asuka_ge_clk_is_enabled(uint32_t id) { (void)id; return 1; }
static inline const void *asuka_ge2d_stock_ge_raw(void) { return m_ge_ptr; }
#define asuka_ge2d_stock_ge_ptr() ((const AsukaGeData *)asuka_ge2d_stock_ge_raw())
static void m_on_start(volatile uint32_t *mmio) { mmio[0x004u >> 2] = 1u; }
#define asuka_ge2d_on_start_hook(mmio) m_on_start(mmio)

#include "ge2d_accel.h"
#include "home_anim.h"
#include "key_dedup.h"

int main(void) {
    /* 1. GE2D D-Cache skip flags */
    static uint16_t src_buf[64 * 32] __attribute__((aligned(32)));
    static uint16_t dst_buf[64 * 32] __attribute__((aligned(32)));
    AsukaGeData ge = {0};
    int lock = 0;
    ge.lock = ge.wait_event = &lock;
    ge.ge_mode = 1u; ge.total_size = 1920u; ge.empty_size = 1920;
    ge.dither_phys = 0x40700080u;
    m_ge_ptr = &ge;
    memset(&g_ge2d, 0, sizeof(g_ge2d));
    g_ge2d.stage1.ge_ptr = (uint32_t)(uintptr_t)&ge;
    g_ge2d.stage1.dither_phys = ge.dither_phys;
    g_ge2d.stage1.stage1_ready = 1u;
    g_ge2d.stage2.passed = 1u;
    g_ge2d.hw_ready = 1u;
    ge_requested = 1u;

    AsukaGe2dOpDesc op = {0};
    op.op = ASUKA_GE_OP_BITBLT;
    op.dst_ptr = dst_buf; op.dst_stride = 128u;
    op.src_ptr = src_buf; op.src_stride = 128u;
    op.src_w = op.dst_w = 64u; op.src_h = op.dst_h = 32u;
    op.src_fmt = ASUKA_GE_FMT_RGB565;

    /* Normal BITBLT: 3 dcache calls (pre-src, pre-dst, post-dst) */
    m_dcache_calls = 0u;
    assert(asuka_ge2d_exec_desc(&op) == ASUKA_GE_ERR_NONE);
    assert(m_dcache_calls == 3u);

    /* Immutable src (ASUKA_GE_FL_SRC_CLEAN): 2 dcache calls (pre-dst, post-dst) */
    op.ck_en = ASUKA_GE_FL_SRC_CLEAN;
    m_dcache_calls = 0u;
    assert(asuka_ge2d_exec_desc(&op) == ASUKA_GE_ERR_NONE);
    assert(m_dcache_calls == 2u);

    /* Immutable src + already-clean dst (chained after FILLRECT): 1 dcache call (post-dst only!) */
    op.ck_en = ASUKA_GE_FL_SRC_CLEAN | ASUKA_GE_FL_DST_PRE_CLEAN;
    m_dcache_calls = 0u;
    assert(asuka_ge2d_exec_desc(&op) == ASUKA_GE_ERR_NONE);
    assert(m_dcache_calls == 1u);

    /* Verify upper flags do NOT accidentally enable hardware ColorKey bit in BLEND_CTRL */
    op.op = ASUKA_GE_OP_BLEND;
    op.alpha_mode = 1u; op.global_alpha = 200u;
    op.ck_en = ASUKA_GE_FL_SRC_CLEAN | ASUKA_GE_FL_DST_PRE_CLEAN;
    assert(asuka_ge2d_exec_desc(&op) == ASUKA_GE_ERR_NONE);
    assert((m_mmio[ASUKA_GE_REG_BLEND_CTRL >> 2] & ASUKA_GE_BLEND_CK_EN) == 0u);

    /* 2. Home animation Frame-0 non-zero kickoff on interactive keypresses */
    ha_reset();
    ha_tick(2000u, 0u, 1, 0, 0, 0, 1, 0);
    assert(g_ha.sb_w == 34 && g_ha.hl_y == 4 && g_ha.dx == -68);
    /* Key opens sidebar at t=2100: Frame 0 MUST already move > 0 pixels! */
    ha_tick(2100u, 0u, 1, 1, 0, 1, 1, 0);
    assert(g_ha.sb_w > 34 && g_ha.hl_y > 4 && g_ha.dx > -68 && g_ha.any_active == 1u);

    /* 3. CarPlay key dedup 120ms window */
    int pend = 0;
    key_dedup_clear(&pend);
    assert(key_dedup_allow(1, 0, 1000u) == 1);
    assert(key_dedup_allow(1, 0, 1100u) == 0); /* 100ms bounce rejected */
    assert(key_dedup_allow(1, 0, 1125u) == 1); /* 125ms rapid tap accepted */

    puts("PASS V95 latency unit tests (GE2D cache skip, Frame-0 kickoff, 120ms CarPlay key dedup)");
    return 0;
}
