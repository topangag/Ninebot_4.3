/* OS3.9.9 (Stage 2): Comprehensive host verification for stock-locked GE2D executor,
 * off-screen CMA self-test, canary guard bands, timeout quarantine, circuit breaker,
 * 1st-ambiguity ownership pause, OTA preemption, and LOG2 238-243 and 250 CRC/export CRC32 telemetry. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define VEHICLE_STATE_HOST_TEST 1
/* Simulated MMIO only. Production remains compiled out. */
#define ASUKA_GE2D_STAGE3_COMPILE_ENABLE 1
#define GE2D_HOST_TEST          1
#define ASUKA_GE2D_HOST_MMIO_PROVIDED 1

/* Mock exchanged_data */
typedef struct { uint32_t prop; int32_t val; } MockProp;
static MockProp g_mock[16];
static unsigned g_mock_n;
static void mock_set(uint32_t prop, int32_t val) {
    for (unsigned i = 0; i < g_mock_n; i++) {
        if (g_mock[i].prop == prop) { g_mock[i].val = val; return; }
    }
    g_mock[g_mock_n].prop = prop; g_mock[g_mock_n].val = val; g_mock_n++;
}
static int32_t n3_get_exchanged_data(uint32_t prop_id) {
    for (unsigned i = 0; i < g_mock_n; i++) if (g_mock[i].prop == prop_id) return g_mock[i].val;
    return 0;
}

/* Mock GE2D hardware + stock RTOS mutex + dcache */
static uint32_t g_mmio[0x240u >> 2];
static uint32_t g_now_ms = 1000u;
static int      g_mutex_busy = 0;
static int      g_mutex_held = 0;
static int      g_dcache_calls = 0;
static int      g_mock_mode = 0; /* 0=ok, 1=corrupt_pixel, 2=corrupt_guard, 3=timeout, 4=hw_err */
static uint32_t g_ctrl_seen_nonzero = 0u;

/* Contiguous mock CMA buffer with 32B alignment */
static uint8_t  g_mock_cma[600000] __attribute__((aligned(64)));

static inline void *mock_phys_to_ptr(uint32_t phys32) {
    uintptr_t base = (uintptr_t)g_mock_cma;
    uintptr_t hi = base & ~(uintptr_t)0xFFFFFFFFu;
    uintptr_t full = hi | (uintptr_t)phys32;
    if (full < base || full >= base + sizeof(g_mock_cma)) {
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
    if (g_mock_mode == 3) g_now_ms += 4u;
    return g_now_ms;
}
static inline int32_t asuka_ge_mutex_take(void *m, uint32_t t) {
    (void)m; (void)t;
    if (g_mutex_busy || g_mutex_held) return -1;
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
    g_dcache_calls++;
}
static int g_clk_enabled = 1;
static inline int32_t asuka_ge_clk_is_enabled(uint32_t id) { assert(id == 28u); return g_clk_enabled; }

static const void *g_mock_ge_ptr = 0;
static inline const void *asuka_ge2d_stock_ge_raw(void) { return g_mock_ge_ptr; }
#define asuka_ge2d_stock_ge_ptr() ((const AsukaGeData *)asuka_ge2d_stock_ge_raw())

static void mock_ge_execute(volatile uint32_t *mmio) {
    if (mmio[0x000u >> 2] != 0u) g_ctrl_seen_nonzero++;
    if (g_mock_mode == 3) {
        /* Timeout: leave STATUS without FINISH */
        mmio[0x004u >> 2] = (1u << 5); /* BUSY */
        return;
    }
    if (g_mock_mode == 5 || g_mock_mode == 6) {
        mmio[1] = g_mock_mode == 5 ? 9u : 32u;
        return;
    }
    if (g_mock_mode == 4) {
        mmio[0x004u >> 2] = (1u << 1); /* HW_ERR */
        return;
    }
    uint32_t src_ctrl   = mmio[0x010u >> 2];
    uint32_t src_size   = mmio[0x014u >> 2];
    uint32_t out_size   = mmio[0x104u >> 2];
    uint32_t out_stride = mmio[0x108u >> 2];
    uint32_t out_addr   = mmio[0x110u >> 2];
    /* Strict ArtInChip hal_ge_reg.h verification */
    assert((src_ctrl & 1u) == 1u); /* SRC_SURFACE_EN must be 1 */
    assert(src_size == out_size);
    uint16_t w = (uint16_t)(out_size & 0x1FFFu);
    uint16_t h = (uint16_t)((out_size >> 16) & 0x1FFFu);
    assert(w > 0u && h > 0u);
    uint16_t *dst = (uint16_t *)mock_phys_to_ptr(out_addr);
    uint32_t dp = out_stride >> 1;

    uint32_t src_mode = (src_ctrl >> 2) & 3u;
    if (src_mode == 1u) {
        /* FILLRECT: hal_ge_normal.c mandates src_fmt == ARGB8888 (0) and valid SRC addr/stride */
        assert(((src_ctrl >> 8) & 0x7Fu) == 0u);
        assert(mmio[0x020u >> 2] != 0u && mmio[0x018u >> 2] != 0u);
        uint16_t c565 = mock_argb8888_to_rgb565(mmio[0x01Cu >> 2]);
        for (uint16_t y = 0u; y < h; y++) {
            for (uint16_t x = 0u; x < w; x++) {
                dst[(uint32_t)y * dp + x] = c565;
            }
        }
    } else {
        /* BITBLT: SOURCE_MODE == 0 */
        assert(src_mode == 0u);
        uint32_t src_stride = mmio[0x018u >> 2];
        uint32_t src_addr   = mmio[0x020u >> 2];
        const uint16_t *src = (const uint16_t *)mock_phys_to_ptr(src_addr);
        uint32_t sp = src_stride >> 1;
        for (uint16_t y = 0u; y < h; y++) {
            for (uint16_t x = 0u; x < w; x++) {
                dst[(uint32_t)y * dp + x] = src[(uint32_t)y * sp + x];
            }
        }
    }
    if (g_mock_mode == 1) {
        dst[7] ^= 0x0001u; /* Inject 1-pixel mismatch */
    } else if (g_mock_mode == 2) {
        /* Corrupt tail canary right after dst plane */
        uint32_t *tail = (uint32_t *)((uint8_t *)dst + (480u * 272u * 2u));
        tail[3] = 0xDEADBEEFu;
    }
    g_now_ms += 1u;
    mmio[0x004u >> 2] = (1u << 0); /* FINISH */
}
#define asuka_ge2d_on_start_hook(mmio) mock_ge_execute(mmio)

#define ASUKA_VEHICLE_STATE_IMPLEMENTATION
#include "vehicle_state.h"
#include "ge2d_accel.h"
#include "ge2d_selftest.h"
#include "theme_crc.h"

/* Minimal mock POSIX + diagnostics.h for LOG2 238-243 and 250 CRC/export verification */
#define N3_O_RDWR 2
#define N3_O_CREAT 4
#define N3_O_RDONLY 0
static uint8_t g_log_file[1048576];
static int g_log_size, g_log_pos;
static int page = 1;
static struct { int opt[8]; } profile;
static struct { uint32_t contig_min, low_skips; } ve_cma = { 1024u, 0u };
static struct { uint32_t commits; } ve_metrics = { 5u };
static int n3_posix_open(const char *p, int f, int m) { (void)p;(void)f;(void)m; g_log_pos = 0; return 1; }
static int n3_posix_lseek(int fd, int off, int how) { (void)fd; g_log_pos = (how == 2) ? g_log_size : off; return g_log_pos; }
static int n3_posix_write(int fd, const void *p, int n) { (void)fd; memcpy(g_log_file + g_log_pos, p, (size_t)n); g_log_size = g_log_pos + n; return n; }
static int n3_posix_read(int fd, void *p, int n) { (void)fd; memcpy(p, g_log_file + g_log_pos, (size_t)n); return n; }
static int n3_posix_unlink(const char *p) { (void)p; return 0; }
static int n3_posix_rename(const char *a, const char *b) { (void)a;(void)b; return 0; }
static int n3_posix_close(int fd) { (void)fd; return 0; }
#include "diagnostics.h"

static void reset_env(AsukaGeData *ge, int *lock_obj, int *ev_obj) {
    memset(&g_ge2d, 0, sizeof(g_ge2d));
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
    g_mutex_busy = 0;
    g_mutex_held = 0;
    g_dcache_calls = 0;
    g_mock_mode = 0;
    g_ctrl_seen_nonzero = 0u;
    g_now_ms = 1000u;
    g_ge2d.stage1.queue_abi_ok = 1u;
    g_ge2d.stage1.hal_ge_ok = 1u;
    assert(asuka_ge2d_stage1_probe_from(ge, 0x00010000u, ASUKA_D13X_SID_VER_EXPECT, 1000u) == 1);
}

int main(void) {
    /* 1. Verify vehicle_state global API */
    mock_set(N3_PROP_TURN_WORK_STATUS, 3);
    mock_set(N3_PROP_REVERSE_MODE, 1);
    asuka_vehicle_state_poll(100u, 1, 0);
    assert(asuka_is_hazard_on() == 1 && asuka_is_reverse_gear() == 1 && asuka_is_parking_gear() == 0);

    int lock_obj = 1, ev_obj = 1;
    AsukaGeData ge;

    /* 2. Full Stage 2 isolated off-screen self-test PASS */
    reset_env(&ge, &lock_obj, &ev_obj);
    assert(asuka_ge2d_stage2_run_with_buf(g_mock_cma, 1000u) == 1);
    assert(g_ge2d.stage2.ran == 1u && g_ge2d.stage2.passed == 1u);
    assert(g_ge2d.stage2.tests_passed == 8u && g_ge2d.stage2.pixel_diffs == 0u && g_ge2d.stage2.guard_errs == 0u);
    assert(g_ge2d.fill_ok == 5u && g_ge2d.blit_ok == 5u);
    assert(g_ctrl_seen_nonzero == 0u); /* GE_CTRL always 0 (IRQ disabled) */
    assert(g_dcache_calls >= 25);      /* pre-submit + post-finish cache ops verified */
    assert(g_mutex_held == 0);
    /* V126: ge_requested defaults ON; explicitly turning it OFF keeps display paths 100% CPU. */
    assert(ge_requested == 1u);
    ge_requested = 0u;
    assert(!ge_requested && !asuka_ge2d_stage3_ready());
    static uint16_t disp_dst[4096] __attribute__((aligned(64)));
    static uint16_t disp_src[4096] __attribute__((aligned(64)));
    assert(asuka_ge2d_fillrect_rgb565(disp_src, 64, 64, 0x07E0u) == 1);
    assert(asuka_ge2d_bitblt_rgb565(disp_dst, 128, disp_src, 128, 64, 64) == 1);
    assert(disp_dst[4095] == 0x07E0u && g_ge2d.fallback_count == 2u);

    /* 3. LOG2 pages 238, 239, 240, 241, 242, 243 + 120s re-emit CRC32 check */
    g_log_size = 0;
    diag_ge2d_s2_last_ms = 0u;
    diag_ge2d_sum_last_ms = 0u;
    diag_write_ge2d_probe(5000u);
    diag_write_ge2d_probe(130000u); /* triggers 120s summary re-emit */
    assert(g_log_size >= 10 * 32);
    int seen[256] = {0};
    for (int off = 0; off < g_log_size; off += 32) {
        uint32_t rec[8];
        memcpy(rec, g_log_file + off, 32);
        assert(rec[0] == 0x32474F4Cu);
        assert(rec[7] == theme_crc32((const uint8_t *)rec, 28u));
        seen[rec[5] & 0xFFu]++;
    }
    assert(seen[238] >= 2 && seen[239] >= 2 && seen[240] >= 2 && seen[241] >= 2 && seen[242] >= 2 && seen[243] >= 2);

    ge_requested=1;
    diag_write_ge2d_probe(131000u);
    unsigned switch_rec[8];
    assert((g_log_file[g_log_size-32+20]==253) && (g_log_file[g_log_size-64+20]==252));
    assert(g_log_file[g_log_size-96+20]==226);
    memcpy(switch_rec,g_log_file+g_log_size-128,32);
    assert((switch_rec[5]&0xFFFu)==(243u|(15u<<8)));
    ge_requested=0;
    diag_write_ge2d_probe(132000u);
    assert((g_log_file[g_log_size-32+20]==253) && (g_log_file[g_log_size-64+20]==252) && (g_log_file[g_log_size-96+20]==226));
    memcpy(switch_rec,g_log_file+g_log_size-128,32);
    assert((switch_rec[5]&0xFFFu)==(243u|(3u<<8)));
    /* 4. Pixel diff detection */
    reset_env(&ge, &lock_obj, &ev_obj);
    g_mock_mode = 1;
    assert(asuka_ge2d_stage2_run_with_buf(g_mock_cma, 2000u) == 0);
    assert(g_ge2d.stage2.passed == 0u && g_ge2d.stage2.pixel_diffs == 1u);

    /* 5. Canary guard-band overflow detection */
    reset_env(&ge, &lock_obj, &ev_obj);
    g_mock_mode = 2;
    assert(asuka_ge2d_stage2_run_with_buf(g_mock_cma, 3000u) == 0);
    assert(g_ge2d.stage2.passed == 0u && g_ge2d.stage2.guard_errs == 1u);

    /* 6. Timeout -> immediate ownership_paused + quarantine (no reset, no 2nd submit while ambiguous) */
    reset_env(&ge, &lock_obj, &ev_obj);
    g_mock_mode = 3;
    uint16_t *b1 = (uint16_t *)(g_mock_cma + 64);
    uint16_t *b2 = (uint16_t *)(g_mock_cma + 64 + 65536);
    assert(asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_FILLRECT, b1, 128u, 0, 0u, 64u, 32u, 0xF800u) == ASUKA_GE_ERR_TIMEOUT);
    assert(g_ge2d.timeout_count == 1u && g_ge2d.consec_faults == 1u && g_ge2d.ownership_paused == 1u);
    assert(g_ge2d.req_seq == 1u && g_ge2d.done_seq == 0u);
    assert(asuka_ge2d_is_quarantined((uint32_t)(uintptr_t)b1) == 1);
    /* Must NOT keep submitting after 1st timeout ambiguity */
    g_mmio[ASUKA_GE_REG_STATUS >> 2] = 0u;
    assert(asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_FILLRECT, b2, 128u, 0, 0u, 64u, 32u, 0xF800u) == ASUKA_GE_ERR_BUSY);
    assert(g_ge2d.req_seq == 1u && g_ge2d.stage2.quarantined_count == 1u);
    /* Even if ownership_paused were cleared, quarantined buffer must still be rejected */
    g_ge2d.ownership_paused = 0u;
    assert(asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_FILLRECT, b1, 128u, 0, 0u, 64u, 32u, 0xF800u) == ASUKA_GE_ERR_QUARANTINE);
    /* Overlapping src/dst BITBLT must be rejected before HW submit */
    reset_env(&ge, &lock_obj, &ev_obj);
    assert(asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_BITBLT, b1 + 16, 128u, b1, 128u, 64u, 32u, 0u) == ASUKA_GE_ERR_ALIGN);
    assert(g_ge2d.req_seq == 0u);

    /* 7. 1st ownership ambiguity (mutex busy or cur_batch != NULL) -> immediate pause */
    reset_env(&ge, &lock_obj, &ev_obj);
    g_mutex_busy = 1;
    assert(asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_FILLRECT, b1, 128u, 0, 0u, 64u, 32u, 0xF800u) == ASUKA_GE_ERR_LOCK);
    assert(g_ge2d.ownership_paused == 1u);

    reset_env(&ge, &lock_obj, &ev_obj);
    AsukaGeBatch fake_batch;
    memset(&fake_batch, 0, sizeof(fake_batch));
    ge.cur_batch = &fake_batch;
    assert(asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_FILLRECT, b1, 128u, 0, 0u, 64u, 32u, 0xF800u) == ASUKA_GE_ERR_OWNERSHIP);
    assert(g_ge2d.ownership_paused == 1u && g_mutex_held == 0);

    /* 8. HW_ERR x2 -> circuit breaker */
    reset_env(&ge, &lock_obj, &ev_obj);
    g_mock_mode = 4;
    assert(asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_FILLRECT, b1, 128u, 0, 0u, 64u, 32u, 0xF800u) == ASUKA_GE_ERR_HW_ERR);
    assert(g_ge2d.disabled_by_fault == 0u);
    assert(asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_FILLRECT, b1, 128u, 0, 0u, 64u, 32u, 0xF800u) == ASUKA_GE_ERR_HW_ERR);
    assert(g_ge2d.disabled_by_fault == 1u);

    /* 9. OTA preemption */
    reset_env(&ge, &lock_obj, &ev_obj);
    g_ge2d.ota_paused = 1u;
    assert(asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_FILLRECT, b1, 128u, 0, 0u, 64u, 32u, 0xF800u) == ASUKA_GE_ERR_BUSY);

    /* 10. Regression: GE_CTRL save/restore on FINISH & HW_ERR, stay 0 on TIMEOUT */
    reset_env(&ge, &lock_obj, &ev_obj);
    g_mmio[ASUKA_GE_REG_CTRL >> 2] = 0x5u; /* stock CMDQ + IRQ enable bits */
    assert(asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_FILLRECT, b1, 128u, 0, 0u, 64u, 32u, 0xF800u) == ASUKA_GE_ERR_NONE);
    assert(g_ctrl_seen_nonzero == 0u);
    assert(g_mmio[ASUKA_GE_REG_CTRL >> 2] == 0x5u);
    g_mock_mode = 4; /* HW_ERR */
    assert(asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_FILLRECT, b1, 128u, 0, 0u, 64u, 32u, 0xF800u) == ASUKA_GE_ERR_HW_ERR);
    assert(g_mmio[ASUKA_GE_REG_CTRL >> 2] == 0x5u);
    g_mock_mode = 3; /* TIMEOUT: must NOT re-enable stock IRQ */
    assert(asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_FILLRECT, b1, 128u, 0, 0u, 64u, 32u, 0xF800u) == ASUKA_GE_ERR_TIMEOUT);
    assert(g_mmio[ASUKA_GE_REG_CTRL >> 2] == 0u);

    for (int mode=5; mode<=6; mode++) {
        reset_env(&ge, &lock_obj, &ev_obj);
        g_mock_mode = mode; /* TIMEOUT + FINISH, then stuck BUSY with a frozen clock */
        assert(asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_FILLRECT, b1, 128u, 0, 0u, 64u, 32u, 0xF800u) == ASUKA_GE_ERR_TIMEOUT);
        assert(g_ge2d.timeout_count == 1 && !g_ge2d.fill_ok && !g_mutex_held);
    }
    /* 11. Regression: diag_read(1, 0) before probe must NOT latch stage1.log_written */
    memset(&g_ge2d, 0, sizeof(g_ge2d));
    g_log_size = 0;
    uint8_t export_buf[2048];
    unsigned export_total = 0u;
    (void)diag_read(1u, 0u, export_buf, &export_total);
    assert(g_ge2d.probed == 0u && g_ge2d.stage1.log_written == 0u);
    diag_write_ge2d_probe(6000u);
    assert(g_ge2d.probed == 1u && g_ge2d.stage1.log_written == 1u);

    int found250=0, found251=0;
    for(int i=0;i+32<=g_log_size;i+=32){
        uint32_t r[8];memcpy(r,g_log_file+i,32);
        assert(r[0]==0x32474f4cu && r[7]==theme_crc32(g_log_file+i,28));
        if((r[5]&255u)==250u){
            assert((r[5]>>8&255u)==113 && r[2]==0 && r[3]==0 && (r[4]&4u)==4u);
            found250=1;
        }
        if((r[5]&255u)==251u){
            found251=1;
        }
    }
    assert(found250 && found251);
    assert(diag_read(1,0,export_buf,&export_total)>0);
    int exported250=0, exported251=0;
    for(unsigned i=0;i+32<=export_total && i+32<=sizeof export_buf;i+=32){
        if(export_buf[i+20]==250 && export_buf[i+21]==113)exported250=1;
        if(export_buf[i+20]==251)exported251=1;
    }
    assert(exported250 && exported251);
    for(int i=32;i<2048;i+=32) memcpy(g_log_file+i,g_log_file,32);
    /* Verify exact 27-record (864B) export headroom guard: 26 slots left must NOT append/rotate */
    g_log_size = DIAG_LIMIT - 26*32;
    assert(diag_read(1,0,export_buf,&export_total)==2048);
    assert(export_total==DIAG_LIMIT-26*32 && g_log_size==DIAG_LIMIT-26*32);
    /* 27 slots left MUST flush cleanly without exceeding DIAG_LIMIT */
    g_log_size = DIAG_LIMIT - 27*32;
    assert(diag_read(1,0,export_buf,&export_total)==2048);
    assert(g_log_size <= DIAG_LIMIT && g_log_size > DIAG_LIMIT - 27*32);
    puts("PASS OS3922 V54 Stage 2 off-screen CMA self-test, canary, overlap, 1st-timeout pause, circuit breaker, GE_CTRL restore, LOG2 238-251 CRC/export");
    return 0;
}
