/* V59 (OS3.9.27): Host verification for bounded one-shot CarPlay GE2D trial,
 * manual/OTA/ownership gates, positive GE2D copy, duplicate skip, no-stage fallback,
 * timeout quarantine, mixed-path & low-CMA skip, quarantine replacement failure/recovery,
 * and post-trial direct-callback arming/retirement. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Simulated MMIO only. Production remains compiled out unless explicitly enabled. */
#define V59_CP_ONLY                   1
#define PP_MEM_TEST                   1
#define PP_MALLOC(n)                  0u
#define PP_FREE(p)                    ((void)0)
#define ASUKA_GE2D_STAGE3_COMPILE_ENABLE 1
#define GE2D_HOST_TEST                1
#define ASUKA_GE2D_HOST_MMIO_PROVIDED 1
#define ASUKA_OS3_HOST_TEST           1

#define MOCK_SRC_PHY   0x403270BCu
#define MOCK_BUF0_PHY  0x40700000u
#define MOCK_BUF1_PHY  0x40780000u
#define MOCK_FRESH_PHY 0x40800000u

static uint32_t g_mmio[0x240u >> 2];
static uint32_t g_now_ms = 1000u;
static uint32_t g_cp_ts  = 100u;
static uint32_t g_cp_dirty = 0u;
static int      g_mock_mode = 0; /* 0=ok, 1=timeout, 2=race_ts */
static int      g_mutex_held = 0;
static int      g_phy_free_calls = 0;
static uint32_t g_last_freed = 0u;
static uint32_t g_alloc_ret = 0u;
static uint32_t g_cma_free = 600000u;
static uint32_t g_cma_contig = 400000u;
static int      g_mock_navi_ctx = 1;

/* Large contiguous mock CMA arena so all buffers share the same 64-bit upper bits */
static uint8_t  g_arena[3 * 1024 * 1024] __attribute__((aligned(64)));

static uint32_t *mock_pixels(uint32_t phy) {
    if (phy == MOCK_SRC_PHY)   return (uint32_t *)(g_arena + 28u);
    if (phy == MOCK_BUF0_PHY)  return (uint32_t *)(g_arena + 0x040000u);
    if (phy == MOCK_BUF1_PHY)  return (uint32_t *)(g_arena + 0x080000u);
    if (phy == MOCK_FRESH_PHY) return (uint32_t *)(g_arena + 0x0C0000u);
    return (uint32_t *)(uintptr_t)phy;
}

static int mock_pp_query(int k, uint32_t *q) {
    q[0] = 1572864u;
    q[1] = 0u;
    q[2] = k ? g_cma_free : 900000u;
    q[3] = k ? g_cma_contig : 600000u;
    return 0;
}

static uint32_t mock_phy_alloc(uint32_t sz) {
    (void)sz;
    return g_alloc_ret;
}

static void mock_phy_free(uint32_t p) {
    g_phy_free_calls++;
    g_last_freed = p;
}

#define OS38_PIXELS(x)          mock_pixels(x)
#define PP_QUERY(k, q)          mock_pp_query(k, q)
#define asuka_mpp_phy_alloc(sz) mock_phy_alloc(sz)
#define asuka_mpp_phy_free(p)   mock_phy_free(p)
#define ASUKA_G_NAVI_CTX        (&g_mock_navi_ctx)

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
            uint32_t *dst32 = (uint32_t *)mock_phys_to_ptr(out_addr);
            uint32_t dp = out_stride >> 2;
            uint32_t c32 = mmio[0x01Cu >> 2];
            for (uint16_t y = 0u; y < h; y++)
                for (uint16_t x = 0u; x < w; x++) dst32[(uint32_t)y * dp + x] = c32;
        } else {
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

static int no_stage = 0;
#define GE_CP_TEST_ALLOC() (no_stage ? (uint32_t *)0 : (uint32_t *)(g_arena + 0x100000u))
#include "ge2d_accel.h"
#include "de_dual_layer.h"
#include "ge2d_selftest.h"

static void fill_frame(uint32_t phy, uint32_t pat) {
    uint32_t *p = mock_pixels(phy);
    for (uint32_t i = 0u; i < (480u * 272u) / 2u; i++) p[i] = pat;
}

static void test_setup_passed_stage2(AsukaGeData *ge, int *lock_obj, int *ev_obj) {
    memset(&g_ge2d, 0, sizeof(g_ge2d));
    memset(&g_de_dual, 0, sizeof(g_de_dual));
    g_de_dual.opt_in = 1u;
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
    g_phy_free_calls = 0;
    g_last_freed = 0u;
    g_alloc_ret = 0u;
    g_cma_free = 600000u;
    g_cma_contig = 400000u;
    no_stage = 0;
    ge_cp_stage = 0;
    ge_cp_no_mem = 0;
    ge_live_skip = 0;
    ge_live_attempt = 0;
    ge_live_base = 0;
    ge_live_max = 0;
    ge_requested = 0;
    pp_sys_raw = 0;
    pp_sys_frame = 0;
    de_retiring = 0;
    de_sync_pending = 0;
    de_set(DE_CLOSED);
    g_ge2d.stage1.queue_abi_ok = 1u;
    g_ge2d.stage1.hal_ge_ok = 1u;
    assert(asuka_ge2d_stage1_probe_from(ge, 0x00010000u, ASUKA_D13X_SID_VER_EXPECT, 1000u) == 1);
    assert(asuka_ge2d_stage2_run_with_buf(g_arena + 0x180000u, 1000u) == 1);
}

static void setup_pingpong_session(uint32_t front_pat, uint32_t src_pat) {
    g_de_dual.pp_ready = 1u;
    g_de_dual.pp_mode = 2u;
    g_de_dual.pp_front = 0u;
    g_de_dual.pp_buf[0] = MOCK_BUF0_PHY;
    g_de_dual.pp_buf[1] = MOCK_BUF1_PHY;
    g_de_dual.pp_free_mask = 3u;
    cp_valid = 1;
    fill_frame(MOCK_BUF0_PHY, front_pat);
    fill_frame(MOCK_BUF1_PHY, 0x00000000u);
    fill_frame(MOCK_SRC_PHY, src_pat);
}

int main(void) {
    int lk = 1, ev = 1;
    AsukaGeData ge;

    /* 1. Default Stage 3 gates: benchmark no-win, OTA pause, ownership pause, manual off */
    test_setup_passed_stage2(&ge, &lk, &ev);
    assert(!g_ge2d.s3_en_clear && !g_ge2d.s3_en_cp_copy && !ge_cp_gui_path());
    ge_requested = 1;
    assert(!ge_cp_gui_path());
    g_ge2d.s3_en_cp_copy = 1;
    assert(ge_cp_gui_path());
    g_ge2d.ota_paused = 1;
    assert(!ge_cp_gui_path());
    g_ge2d.ota_paused = 0;
    g_ge2d.ownership_paused = 1;
    assert(!ge_cp_gui_path());
    g_ge2d.ownership_paused = 0;
    ge_requested = 0;
    assert(!ge_cp_gui_path());

    /* 2. Positive one-shot GE2D trial copy + stage buffer freed + post-trial direct-callback arm */
    test_setup_passed_stage2(&ge, &lk, &ev);
    setup_pingpong_session(0x11111111u, 0x22222222u);
    ge_requested = 1;
    g_ge2d.s3_en_cp_copy = 1;
    uint32_t snap = asuka_de_pp_snapshot(MOCK_SRC_PHY, 480u, 272u);
    assert(snap == MOCK_BUF1_PHY);
    assert(g_de_dual.pp_front == 1u && g_de_dual.pp_flips == 1u);
    assert(ge_live_attempt == 1u && ge_live_skip == 0u);
    assert(g_ge2d.s3_carplay_blits == 1u);
    assert(ge_cp_stage == 0); /* Stage buffer released immediately after trial */
    assert(mock_pixels(MOCK_BUF1_PHY)[0] == 0x22222222u);
    assert(mock_pixels(MOCK_BUF1_PHY)[(480u * 272u) / 2u - 1u] == 0x22222222u);
    /* Second frame in same session must NOT run GE again (bounded to 1 trial/session) */
    fill_frame(MOCK_SRC_PHY, 0x33333333u);
    snap = asuka_de_pp_snapshot(MOCK_SRC_PHY, 480u, 272u);
    assert(snap == MOCK_BUF0_PHY && g_ge2d.s3_carplay_blits == 1u && g_de_dual.pp_flips == 2u);
    assert(mock_pixels(MOCK_BUF0_PHY)[0] == 0x33333333u);
    /* Post-trial direct-callback arming & clean retirement */
    asuka_de_direct_arm();
    assert(g_de_dual.direct_hooked == 1u && g_de_dual.direct_en == 1u && de_state() == DE_IDLE);
    assert(asuka_de_retire() == 1);
    assert(de_state() == DE_CLOSED && !g_de_dual.direct_hooked && !g_de_dual.direct_en && !de_retiring);

    /* 3. Duplicate frame must NOT commit or increment GE blits/flips */
    test_setup_passed_stage2(&ge, &lk, &ev);
    setup_pingpong_session(0x44444444u, 0x44444444u);
    ge_requested = 1;
    g_ge2d.s3_en_cp_copy = 1;
    snap = asuka_de_pp_snapshot(MOCK_SRC_PHY, 480u, 272u);
    assert(snap == 0u && cp_stats.duplicate == 1u);
    assert(g_ge2d.s3_carplay_blits == 0u && g_de_dual.pp_flips == 0u && g_de_dual.pp_front == 0u);

    /* 4. No stage buffer available -> safe CPU fallback and frame still commits */
    test_setup_passed_stage2(&ge, &lk, &ev);
    setup_pingpong_session(0x11111111u, 0x55555555u);
    ge_requested = 1;
    g_ge2d.s3_en_cp_copy = 1;
    no_stage = 1;
    snap = asuka_de_pp_snapshot(MOCK_SRC_PHY, 480u, 272u);
    assert(snap == MOCK_BUF1_PHY && ge_cp_no_mem == 1u && g_ge2d.fallback_count >= 1u);
    assert(g_ge2d.s3_carplay_blits == 0u && mock_pixels(MOCK_BUF1_PHY)[0] == 0x55555555u);

    /* 5. Timeout / quarantine: never flips, quarantines in-flight dst & stage, never frees quarantined */
    test_setup_passed_stage2(&ge, &lk, &ev);
    setup_pingpong_session(0x11111111u, 0x66666666u);
    ge_requested = 1;
    g_ge2d.s3_en_cp_copy = 1;
    g_mock_mode = 1; /* BUSY timeout */
    int frees_before = g_phy_free_calls;
    snap = asuka_de_pp_snapshot(MOCK_SRC_PHY, 480u, 272u);
    assert(snap == 0u && g_de_dual.pp_flips == 0u && g_de_dual.pp_front == 0u);
    assert(g_ge2d.s3_carplay_blits == 0u && g_ge2d.last_err == ASUKA_GE_ERR_TIMEOUT);
    assert(asuka_ge2d_is_quarantined((uint32_t)(uintptr_t)mock_pixels(MOCK_BUF1_PHY)) == 1);
    assert(asuka_ge2d_is_quarantined((uint32_t)(uintptr_t)(g_arena + 0x100000u)) == 1);
    assert(g_phy_free_calls == frees_before); /* Quarantined stage buffer MUST NOT be freed */

    /* 6. Mixed-path (system-heap alternate buffer active) skips GE trial cleanly (skip=1) */
    test_setup_passed_stage2(&ge, &lk, &ev);
    setup_pingpong_session(0x11111111u, 0x77777777u);
    ge_requested = 1;
    g_ge2d.s3_en_cp_copy = 1;
    pp_sys_raw = 0x40501234u;
    snap = asuka_de_pp_snapshot(MOCK_SRC_PHY, 480u, 272u);
    assert(snap == MOCK_BUF1_PHY && ge_live_attempt == 1u && ge_live_skip == 1u);
    assert(g_ge2d.s3_carplay_blits == 0u && mock_pixels(MOCK_BUF1_PHY)[0] == 0x77777777u);

    /* 7. Low-CMA headroom skips GE trial cleanly (skip=3) */
    test_setup_passed_stage2(&ge, &lk, &ev);
    setup_pingpong_session(0x11111111u, 0x88888888u);
    ge_requested = 1;
    g_ge2d.s3_en_cp_copy = 1;
    g_cma_free = 300000u;   /* < 393280 */
    g_cma_contig = 200000u; /* < 262144 */
    snap = asuka_de_pp_snapshot(MOCK_SRC_PHY, 480u, 272u);
    assert(snap == MOCK_BUF1_PHY && ge_live_attempt == 1u && ge_live_skip == 3u);
    assert(g_ge2d.s3_carplay_blits == 0u && mock_pixels(MOCK_BUF1_PHY)[0] == 0x88888888u);

    /* 8. Quarantine replacement failure -> no_mem++, no free; then fresh replacement succeeds */
    test_setup_passed_stage2(&ge, &lk, &ev);
    setup_pingpong_session(0x11111111u, 0x99999999u);
    asuka_ge2d_quarantine_add(MOCK_BUF1_PHY);
    frees_before = g_phy_free_calls;
    g_alloc_ret = 0u; /* Replacement alloc fails */
    snap = asuka_de_pp_snapshot(MOCK_SRC_PHY, 480u, 272u);
    assert(snap == 0u && cp_stats.no_mem == 1u && g_de_dual.pp_buf[1] == MOCK_BUF1_PHY);
    assert(g_phy_free_calls == frees_before); /* Quarantined back slot never freed */
    /* Now replacement alloc returns a fresh valid CMA buffer */
    g_alloc_ret = MOCK_FRESH_PHY;
    snap = asuka_de_pp_snapshot(MOCK_SRC_PHY, 480u, 272u);
    assert(snap == MOCK_FRESH_PHY && g_de_dual.pp_buf[1] == MOCK_FRESH_PHY);
    assert(g_phy_free_calls == frees_before && g_last_freed != MOCK_BUF1_PHY);
    assert(mock_pixels(MOCK_FRESH_PHY)[0] == 0x99999999u);

    puts("PASS V59 gate, positive GE trial, duplicate, no-stage, timeout/quarantine, skips, replacement, direct-arm");
    return 0;
}
