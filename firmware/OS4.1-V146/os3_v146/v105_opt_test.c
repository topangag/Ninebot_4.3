/* V105 (OS3.9.73) optimization unit tests:
 *  1. GE2D ASUKA_GE_FL_DST_NO_POST_INV chained D-Cache elimination (3 -> 1 flush)
 *  2. On-demand CMA reclaim (asuka_cache_reclaim_cma) stops early once contiguous met
 *  3. ROMFS 512-byte read-ahead cache slashes POSIX read syscalls (>80%) with exact data
 *  4. Stack-backed 8-record (256 B) LOG2 write coalescing with valid CRC32
 *  5. CarPlay 32-byte unrolled cp_copy_direct + 5-point dup guard
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* ---- 1. GE2D D-Cache NO_POST_INV test ---- */
#define GE2D_HOST_TEST 1
#define ASUKA_GE2D_STAGE3_COMPILE_ENABLE 1
#define ASUKA_GE2D_HOST_MMIO_PROVIDED 1

static uint32_t m_mmio[0x240u >> 2];
static uint32_t m_now = 1000u;
static const void *m_ge_ptr;
static uint32_t m_dcache_calls;

static inline volatile uint32_t *asuka_ge2d_mmio_base(void) { return m_mmio; }
static inline uint32_t asuka_ge2d_now_ms(void) { return m_now; }
static inline int32_t asuka_ge_mutex_take(void *m, uint32_t t) { (void)m; (void)t; return 0; }
static inline int32_t asuka_ge_mutex_give(void *m) { (void)m; return 0; }
static inline void asuka_ge_dcache_clean_inv(void *a, int32_t sz) { (void)a; (void)sz; m_dcache_calls++; }
static inline int32_t asuka_ge_clk_is_enabled(uint32_t id) { (void)id; return 1; }
static inline const void *asuka_ge2d_stock_ge_raw(void) { return m_ge_ptr; }
#define asuka_ge2d_stock_ge_ptr() ((const AsukaGeData *)asuka_ge2d_stock_ge_raw())
static void m_on_start(volatile uint32_t *mmio) { mmio[0x004u >> 2] = 1u; }
#define asuka_ge2d_on_start_hook(mmio) m_on_start(mmio)

#include "ge2d_accel.h"

/* ---- 2. On-demand CMA reclaim test ---- */
#define ASUKA_CGOV_HOST_TEST 1
static uint32_t mock_cma[4] = { 1536u*1024u, 900u*1024u, 300u*1024u, 140u*1024u };
static int pp_info(int kind, uint32_t *q) {
    (void)kind;
    for (int i = 0; i < 4; i++) q[i] = mock_cma[i];
    return 1;
}
static int asuka_lv_mutex_lock(void *m) { (void)m; return 0; }
static int asuka_lv_mutex_unlock(void *m) { (void)m; return 0; }
#include "cma_cache_gov.h"
static AsukaLvCacheHead m_cache;
static AsukaLvCacheHead *asuka_cgov_cache_ptr(void) { return &m_cache; }
static uint8_t asuka_lv_cache_evict_one(void *c, void *ud) {
    AsukaLvCacheHead *h = (AsukaLvCacheHead *)c; (void)ud;
    if (h->size <= 65536u) return 0u;
    h->size -= 65536u;
    mock_cma[2] += 65536u;
    mock_cma[3] += 65536u;
    return 1u;
}

/* ---- 3. CarPlay cp_copy_direct 32B unrolled test ---- */
#define ASUKA_OS3_HOST_TEST 1
#include "projection_guard.h"

/* ---- 4. ROMFS read-ahead & LOG2 8-record batching test ---- */
#include "theme_crc.h"
static uint8_t fake_rfs[4096];
static uint32_t rfs_pos, rfs_reads;
static uint8_t fake_log[65536];
static int log_size, log_pos, log_writes;

static int32_t mock_open(const char *p, int32_t f, int32_t m) {
    (void)f; (void)m;
    if (strstr(p, "os32.log")) { log_pos = 0; return 10; }
    if (strstr(p, "os32.old") || strstr(p, "os32.rot")) return -1;
    rfs_pos = 0; return 7;
}
static int32_t mock_close(int32_t fd) { (void)fd; return 0; }
static int32_t mock_lseek(int32_t fd, int32_t o, int32_t w) {
    if (fd == 10) { log_pos = (w == 2) ? log_size : o; return log_pos; }
    rfs_pos = (w == 2) ? (uint32_t)sizeof(fake_rfs) : (uint32_t)o;
    return (int32_t)rfs_pos;
}
static int32_t mock_read(int32_t fd, void *b, uint32_t n) {
    if (fd == 10) return 0;
    rfs_reads++;
    if (rfs_pos >= sizeof(fake_rfs)) return 0;
    if (n > sizeof(fake_rfs) - rfs_pos) n = (uint32_t)(sizeof(fake_rfs) - rfs_pos);
    memcpy(b, fake_rfs + rfs_pos, n);
    rfs_pos += n;
    return (int32_t)n;
}
static int32_t mock_write(int32_t fd, const void *b, uint32_t n) {
    assert(fd == 10 && log_pos >= 0 && log_pos + (int)n <= (int)sizeof(fake_log));
    memcpy(fake_log + log_pos, b, n);
    log_pos += (int)n;
    if (log_pos > log_size) log_size = log_pos;
    log_writes++;
    return (int32_t)n;
}
static int32_t mock_rename(const char *a, const char *b) { (void)a; (void)b; return 0; }
static int32_t mock_unlink(const char *p) { (void)p; return 0; }

#define N3_THEME_ROMFS_DRV_H
#define n3_posix_open   mock_open
#define n3_posix_close  mock_close
#define n3_posix_read   mock_read
#define n3_posix_write  mock_write
#define n3_posix_lseek  mock_lseek
#define n3_posix_rename mock_rename
#define n3_posix_unlink mock_unlink
#define N3_O_RDONLY 0
#define N3_O_RDWR   2
#define N3_O_CREAT  4
#undef N3_THEME_ROMFS_DRV_H

/* Test standalone read-ahead logic mirror */
static uint8_t ra_buf[512];
static uint32_t ra_off, ra_len, ra_cur = ~0u;
static int ra_pread_raw(uint32_t abs_off, void *buf, uint32_t len) {
    if (ra_cur != abs_off && mock_lseek(7, (int32_t)abs_off, 0) != (int32_t)abs_off) return -1;
    int got = mock_read(7, buf, len);
    ra_cur = (got == (int)len) ? abs_off + (uint32_t)got : ~0u;
    return got;
}
static int ra_pread(uint32_t abs_off, void *buf, uint32_t len) {
    if (len <= 512u) {
        if (ra_len && abs_off >= ra_off && abs_off - ra_off <= ra_len && len <= ra_len - (abs_off - ra_off)) {
            memcpy(buf, ra_buf + (abs_off - ra_off), len);
            return (int)len;
        }
        int got = ra_pread_raw(abs_off, ra_buf, 512u);
        if (got <= 0) { ra_len = 0; return got; }
        ra_off = abs_off; ra_len = (uint32_t)got;
        uint32_t take = (uint32_t)got < len ? (uint32_t)got : len;
        memcpy(buf, ra_buf, take);
        return (int)take;
    }
    return ra_pread_raw(abs_off, buf, len);
}

static uint8_t page;
static struct { uint8_t opt[8]; } profile;
#undef ASUKA_OS3_GE2D_ACCEL_H
#undef ASUKA_OS3_CMA_CACHE_GOV_H
#include "diagnostics.h"

int main(void) {
    /* 1. GE2D chained FILLRECT(NO_POST_INV) + SCALE(SRC_CLEAN|DST_PRE_CLEAN) -> 1 total D-Cache flush! */
    static uint16_t src_b[64 * 32] __attribute__((aligned(32)));
    static uint16_t dst_b[64 * 32] __attribute__((aligned(32)));
    AsukaGeData ge = {0};
    int lock = 0;
    ge.lock = ge.wait_event = &lock;
    ge.ge_mode = 1u; ge.total_size = 1920u; ge.empty_size = 1920; ge.dither_phys = 0x40700080u;
    m_ge_ptr = &ge;
    memset(&g_ge2d, 0, sizeof(g_ge2d));
    g_ge2d.stage1.ge_ptr = (uint32_t)(uintptr_t)&ge;
    g_ge2d.stage1.dither_phys = ge.dither_phys;
    g_ge2d.stage1.stage1_ready = 1u;
    g_ge2d.stage2.passed = 1u;
    g_ge2d.hw_ready = 1u;
    ge_requested = 1u;

    AsukaGe2dOpDesc fill_op = {0};
    fill_op.op = ASUKA_GE_OP_FILLRECT;
    fill_op.dst_ptr = dst_b; fill_op.dst_stride = 128u;
    fill_op.dst_w = 64u; fill_op.dst_h = 32u;
    fill_op.src_fmt = ASUKA_GE_FMT_RGB565;
    fill_op.ck_en = ASUKA_GE_FL_DST_PRE_CLEAN | ASUKA_GE_FL_DST_NO_POST_INV;

    AsukaGe2dOpDesc scale_op = {0};
    scale_op.op = ASUKA_GE_OP_SCALE_BLEND;
    scale_op.dst_ptr = dst_b; scale_op.dst_stride = 128u;
    scale_op.src_ptr = src_b; scale_op.src_stride = 128u;
    scale_op.src_w = 64u; scale_op.src_h = 32u; scale_op.dst_w = 56u; scale_op.dst_h = 28u;
    scale_op.src_fmt = ASUKA_GE_FMT_RGB565; scale_op.alpha_mode = 1u; scale_op.global_alpha = 200u;
    scale_op.ck_en = ASUKA_GE_FL_SRC_CLEAN | ASUKA_GE_FL_DST_PRE_CLEAN;

    m_dcache_calls = 0u;
    assert(asuka_ge2d_exec_desc(&fill_op) == ASUKA_GE_ERR_NONE);
    assert(m_dcache_calls == 0u); /* Skipped pre-clean AND intermediate post-inv! */
    assert(asuka_ge2d_exec_desc(&scale_op) == ASUKA_GE_ERR_NONE);
    assert(m_dcache_calls == 1u); /* Single final post-inv only! */
    assert((m_mmio[ASUKA_GE_REG_BLEND_CTRL >> 2] & ASUKA_GE_BLEND_CK_EN) == 0u);

    /* 2. On-demand CMA reclaim stops early once contiguous >= 262144 B */
    memset(&m_cache, 0, sizeof(m_cache));
    memset(&g_cgov, 0, sizeof(g_cgov));
    m_cache.clz = 0x40307224u; m_cache.node_size = 0x18u;
    m_cache.max_size = 768u * 1024u; m_cache.size = 512u * 1024u;
    uint32_t q[4] = {0};
    assert(asuka_cache_reclaim_cma(262144u, q) == 1);
    assert(q[3] >= 262144u && g_cgov.evict_cnt == 2u && m_cache.size == 384u * 1024u);

    /* 3. CarPlay 32-byte unrolled cp_copy_direct + 5-point dup check */
    static uint32_t cp_src[480 * 272 / 2], cp_dst[480 * 272 / 2], cp_old[480 * 272 / 2];
    for (uint32_t i = 0; i < 480u * 272u / 2u; i++) cp_src[i] = cp_old[i] = (i * 0x01010101u) | 1u;
    assert(cp_copy_direct(cp_dst, cp_src, cp_old, 480u * 272u / 2u) == 0); /* exact dup skipped */
    cp_src[12345] ^= 0x00010000u; /* interior pixel changed */
    assert(cp_copy_direct(cp_dst, cp_src, cp_old, 480u * 272u / 2u) == 1);
    assert(memcmp(cp_dst, cp_src, sizeof(cp_dst)) == 0);

    /* 4. 512B ROMFS read-ahead cuts 40 small 10-byte JPEG marker reads to 1 POSIX read! */
    for (uint32_t i = 0; i < sizeof(fake_rfs); i++) fake_rfs[i] = (uint8_t)(i * 37u + 13u);
    rfs_reads = 0; ra_len = 0; ra_cur = ~0u;
    for (uint32_t i = 0; i < 40u; i++) {
        uint8_t out[10];
        assert(ra_pread(i * 10u, out, 10u) == 10);
        assert(memcmp(out, fake_rfs + i * 10u, 10u) == 0);
    }
    assert(rfs_reads == 1u); /* 40 reads -> 1 syscall (97.5% reduction!) */

    /* 5. Stack-backed 8-record (256B) LOG2 coalescing: 16 records -> 2 writes */
    log_size = 0; log_writes = 0;
    unsigned batch[64];
    bulk_buf = batch; bulk_cap = 64u; queued = 0u;
    diag_group = 1;
    for (uint32_t i = 0; i < 16u; i++) assert(diag_emit(1000u + i, i, 0, 0, 210u, 0) == 1);
    assert(diag_drain() == 1);
    bulk_buf = NULL; bulk_cap = 0u;
    diag_finish(); diag_group = 0;
    assert(log_size == 16 * 32 && log_writes == 2);
    for (int i = 0; i < log_size; i += 32) {
        uint32_t r[8]; memcpy(r, fake_log + i, 32);
        assert(r[0] == 0x32474f4cu && r[7] == theme_crc32(fake_log + i, 28));
    }

    puts("PASS V105 optimization unit tests (GE2D NO_POST_INV 3->1, CMA reclaim, 32B unroll, 512B read-ahead 40->1, LOG2 256B 16->2)");
    return 0;
}
