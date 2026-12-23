/* V46: manual GE2D selection, gated by the stock probe and CMA self-test. */
#include "ge2d_switch.h"
#ifndef ASUKA_OS3_GE2D_ACCEL_H
#define ASUKA_OS3_GE2D_ACCEL_H

#include <stdint.h>

/* V47 Phase 1: Normal-Mode MMIO executor frozen (0) to prevent LVGL CmdQ corruption.
 * Stage 1 read-only probe and UI switch remain active for Phase 2 stock CmdQ work. */
#ifndef ASUKA_GE2D_STAGE3_COMPILE_ENABLE
#define ASUKA_GE2D_STAGE3_COMPILE_ENABLE 0
#endif

#define ASUKA_GE_OP_FILLRECT      1u
#define ASUKA_GE_OP_BITBLT        2u
#define ASUKA_GE_OP_FILL_ARGB     3u

#define ASUKA_D13X_SID_VER_ADDR   0x190100FCu
#define ASUKA_D13X_SID_VER_EXPECT 0x00000101u
#define ASUKA_D13X_SID_VER_REV102 0x00000102u
static inline int asuka_ge2d_sid_ok(uint32_t sid) {
    return sid == ASUKA_D13X_SID_VER_EXPECT || sid == ASUKA_D13X_SID_VER_REV102;
}
#define ASUKA_STOCK_GE_DATA_PTR   0x403C9FB8u
#define ASUKA_GE_MMIO_BASE        0x18B00000u
#define ASUKA_GE_RESET_ID         0x16u
#define ASUKA_GE_FMT_ARGB8888     0u
#define ASUKA_GE_FMT_RGB565       14u
#define ASUKA_GE_MIN_PIXELS       2048u
#define ASUKA_GE_TIMEOUT_MS       12u

#define ASUKA_GE_REG_CTRL         0x000u
#define ASUKA_GE_REG_STATUS       0x004u
#define ASUKA_GE_REG_START        0x008u
#define ASUKA_GE_REG_VERSION_ID   0x00Cu
#define ASUKA_GE_REG_SRC_CTRL     0x010u
#define ASUKA_GE_REG_SRC_SIZE     0x014u
#define ASUKA_GE_REG_SRC_STRIDE   0x018u
#define ASUKA_GE_REG_SRC_COLOR    0x01Cu
#define ASUKA_GE_REG_SRC_ADDR0    0x020u
#define ASUKA_GE_REG_SRC_ADDR1    0x024u
#define ASUKA_GE_REG_SRC_ADDR2    0x028u
#define ASUKA_GE_REG_DST_CTRL     0x050u
#define ASUKA_GE_REG_BLEND_CTRL   0x090u
#define ASUKA_GE_REG_OUT_CTRL     0x100u
#define ASUKA_GE_REG_OUT_SIZE     0x104u
#define ASUKA_GE_REG_OUT_STRIDE   0x108u
#define ASUKA_GE_REG_OUT_ADDR0    0x110u
#define ASUKA_GE_REG_OUT_ADDR1    0x114u
#define ASUKA_GE_REG_OUT_ADDR2    0x118u
#define ASUKA_GE_REG_DITHER_ADDR  0x120u
#define ASUKA_GE_REG_SCALER0_CTRL 0x200u

#define ASUKA_GE_STATUS_FINISH    (1u << 0)
#define ASUKA_GE_STATUS_HW_ERR    (1u << 1)
#define ASUKA_GE_STATUS_TIMEOUT   (1u << 3)
#define ASUKA_GE_STATUS_BUSY      (1u << 5)
#define ASUKA_GE_START_NORMAL     ((1u << 2) | (1u << 0))

#define ASUKA_GE_ERR_NONE         0u
#define ASUKA_GE_ERR_BUSY         1u
#define ASUKA_GE_ERR_HW_ERR       2u
#define ASUKA_GE_ERR_TIMEOUT      3u
#define ASUKA_GE_ERR_OWNERSHIP    4u
#define ASUKA_GE_ERR_QUARANTINE   5u
#define ASUKA_GE_ERR_ALIGN        6u
#define ASUKA_GE_ERR_LOCK         7u

typedef struct AsukaListHead { struct AsukaListHead *next, *prev; } AsukaListHead;
typedef struct { AsukaListHead list; int32_t offset, length, client_id; } AsukaGeBatch;
typedef struct {
    uint32_t pad0[4]; void *lock; uint32_t h_lock; void *wait_event;
    uint32_t status, cur_id; uint8_t hw_running, batch_full; uint16_t pad1;
    AsukaListHead free_list, ready_list; AsukaGeBatch *cur_batch;
    uint8_t *cmd_ptr; uint32_t cmd_phys; uint8_t *base_ptr; uint32_t base_phys;
    uint8_t *dither_ptr; uint32_t dither_phys; uint32_t total_size;
    int32_t empty_size, write_offset; AsukaListHead client_list; uint32_t ge_mode;
} AsukaGeData;

#if UINTPTR_MAX == 0xFFFFFFFFu
_Static_assert(sizeof(AsukaGeData) == 0x6Cu, "AsukaGeData 0x6C ABI");
_Static_assert(sizeof(AsukaGeBatch) == 0x14u, "AsukaGeBatch 0x14 ABI");
#endif

typedef struct {
    uint32_t sid_ver, ge_ptr, ge_version_id, cmd_phys, total_size;
    int32_t  empty_size;
    uint32_t ge_mode, probed_ms, base_phys, dither_phys, status;
    uint8_t  hw_running, lock_ok, event_ok, stage1_ready, qemu_skipped, log_written, ops_ok, hal_ge_ok;
} AsukaGe2dProbeSnapshot;

typedef struct {
    uint8_t  ran, passed, fail_stage, tests_passed;
    uint16_t pixel_diffs, guard_errs;
    uint8_t  quarantined_count, min_size_idx, log_written, pad_s2;
    uint32_t quarantined_addrs[4];
    uint8_t  fill_ms[4], blit_ms[4], cpu_fill_ms[4], cpu_blit_ms[4];
    uint32_t ran_ms;
} AsukaGe2dStage2State;

typedef struct {
    uint8_t  probed, hw_ready, disabled_by_fault, consec_faults;
    uint32_t fill_ok, blit_ok, fallback_count, timeout_count;
    uint32_t last_op, last_dst;
    uint16_t last_w, last_h;
    uint8_t  last_err, peak_ms, ota_paused, ownership_paused;
    uint8_t  first_err, first_err_stage, first_err_pad0, first_err_pad1;
    uint32_t first_err_ms;
    uint32_t s3_carplay_blits, s3_argb_fills;
    uint8_t  s3_en_clear, s3_en_cp_copy, last_selection, s3_pad;
    uint32_t s3_min_pixels;
    AsukaGe2dProbeSnapshot stage1;
    AsukaGe2dStage2State   stage2;
} AsukaGe2dState;

__attribute__((used)) AsukaGe2dState g_ge2d;

typedef int32_t (*asuka_ge_mutex_take_fn)(void *mutex, uint32_t timeout_ms);
typedef int32_t (*asuka_ge_mutex_give_fn)(void *mutex);
typedef void    (*asuka_ge_dcache_fn)(void *addr, int32_t size);

#ifndef GE2D_HOST_TEST
#define asuka_ge2d_mmio_base()                ((volatile uint32_t *)(uintptr_t)ASUKA_GE_MMIO_BASE)
#define asuka_ge2d_now_ms()                   (*(volatile uint32_t *)0x40426E10u)
#define asuka_ge_mutex_take(m, t)             (((asuka_ge_mutex_take_fn)0x4016D066u)((m), (t)))
#define asuka_ge_mutex_give(m)                (((asuka_ge_mutex_give_fn)0x4016D172u)((m)))
#define asuka_ge_dcache_clean_inv(a, sz)      (((asuka_ge_dcache_fn)0x400AB1DAu)((a), (sz)))
static inline const AsukaGeData *asuka_ge2d_stock_ge_ptr(void) {
    uint32_t raw = *(volatile uint32_t *)(uintptr_t)ASUKA_STOCK_GE_DATA_PTR;
    return (raw >= 0x40000000u && !(raw & 3u) && raw <= 0x40800000u - sizeof(AsukaGeData))
               ? (const AsukaGeData *)(uintptr_t)raw : (const AsukaGeData *)0;
}
#define asuka_ge2d_on_start_hook(mmio)        do { (void)(mmio); } while (0)
#ifdef __riscv
#define asuka_ge2d_mem_barrier()              __asm__ volatile("fence iorw, iorw" ::: "memory")
#else
#define asuka_ge2d_mem_barrier()              do {} while (0)
#endif
#else
#ifndef ASUKA_GE2D_HOST_MMIO_PROVIDED
static uint32_t asuka_ge2d_host_mmio_stub[0x240u >> 2];
static inline volatile uint32_t *asuka_ge2d_mmio_base(void) { return asuka_ge2d_host_mmio_stub; }
static inline uint32_t asuka_ge2d_now_ms(void) { return 0u; }
static inline int32_t asuka_ge_mutex_take(void *m, uint32_t t) { (void)m; (void)t; return 0; }
static inline int32_t asuka_ge_mutex_give(void *m) { (void)m; return 0; }
static inline void asuka_ge_dcache_clean_inv(void *a, int32_t sz) { (void)a; (void)sz; }
static inline const AsukaGeData *asuka_ge2d_stock_ge_ptr(void) { return (const AsukaGeData *)0; }
#define asuka_ge2d_on_start_hook(mmio)        do { (void)(mmio); } while (0)
#endif
#define asuka_ge2d_mem_barrier()              do {} while (0)
#endif

static inline uint32_t asuka_rgb565_to_argb8888(uint16_t c) {
    uint32_t r = (uint32_t)((c >> 11) & 0x1Fu);
    uint32_t g = (uint32_t)((c >> 5)  & 0x3Fu);
    uint32_t b = (uint32_t)(c & 0x1Fu);
    r = (r << 3) | (r >> 2);
    g = (g << 2) | (g >> 4);
    b = (b << 3) | (b >> 2);
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

static inline uint32_t asuka_ge2d_align32_up(uint32_t n) {
    return (n + 31u) & ~31u;
}

static inline __attribute__((always_inline)) int asuka_ge2d_buf_ok(const void *ptr, uint32_t bytes) {
#ifdef GE2D_HOST_TEST
    return ptr != 0 && (((uintptr_t)ptr) & 3u) == 0u && bytes >= 4u;
#else
    uintptr_t a = (uintptr_t)ptr;
    return a >= 0x40320000u && bytes <= 0x004E0000u && a <= (0x40800000u - bytes) && ((a & 3u) == 0u);
#endif
}

static inline int asuka_ge2d_is_quarantined(uint32_t phys_addr) {
    if (!phys_addr) return 0;
    for (uint8_t i = 0u; i < g_ge2d.stage2.quarantined_count && i < 4u; i++) {
        if (g_ge2d.stage2.quarantined_addrs[i] == phys_addr) return 1;
    }
    return 0;
}

static inline void asuka_ge2d_record_first_err(uint8_t err, uint8_t stage, uint32_t now_ms) {
    if (err && !g_ge2d.first_err) {
        g_ge2d.first_err = err;
        g_ge2d.first_err_stage = stage;
        g_ge2d.first_err_ms = now_ms;
    }
}

static inline void asuka_ge2d_quarantine_add(uint32_t phys_addr) {
    if (!phys_addr || asuka_ge2d_is_quarantined(phys_addr)) return;
    if (g_ge2d.stage2.quarantined_count < 4u) {
        g_ge2d.stage2.quarantined_addrs[g_ge2d.stage2.quarantined_count] = phys_addr;
    }
    if (g_ge2d.stage2.quarantined_count < 255u) {
        g_ge2d.stage2.quarantined_count++;
    }
}

static inline __attribute__((always_inline)) int asuka_ge2d_stage3_ready(void) {
#if ASUKA_GE2D_STAGE3_COMPILE_ENABLE
    return ge_requested && g_ge2d.stage1.stage1_ready && g_ge2d.stage2.passed && g_ge2d.hw_ready &&
           !g_ge2d.disabled_by_fault && !g_ge2d.ownership_paused && !g_ge2d.ota_paused;
#else
    return 0;
#endif
}

static inline __attribute__((always_inline)) int asuka_ge2d_can_use_hw(void) {
    return asuka_ge2d_stage3_ready();
}

static inline uint32_t asuka_ge2d_read_u32_unaligned(uint32_t addr) {
    volatile const uint16_t *p = (volatile const uint16_t *)(uintptr_t)addr;
    return (uint32_t)p[0] | ((uint32_t)p[1] << 16);
}

static int __attribute__((unused)) asuka_ge2d_stage1_probe_from(const AsukaGeData *ge,
                                        uint32_t ge_ver_id, uint32_t sid_ver, uint32_t now_ms) {
    AsukaGe2dProbeSnapshot *s = &g_ge2d.stage1;
    s->sid_ver = sid_ver; s->ge_version_id = ge_ver_id; s->probed_ms = now_ms;
    s->qemu_skipped = 0u; s->stage1_ready = 0u;
    g_ge2d.probed = 1u; g_ge2d.hw_ready = 0u;
    if (!ge) return 0;
    s->ge_ptr = (uint32_t)(uintptr_t)ge;
    s->hw_running = ge->hw_running;
    s->cmd_phys = ge->cmd_phys; s->total_size = ge->total_size; s->empty_size = ge->empty_size;
    s->base_phys=ge->base_phys; s->dither_phys=ge->dither_phys; s->status=ge->status;
    s->ge_mode = ge->ge_mode; s->lock_ok = ge->lock != 0; s->event_ok = ge->wait_event != 0;
    s->stage1_ready = (uint8_t)(s->ops_ok && asuka_ge2d_sid_ok(sid_ver) && ge->ge_mode <= 1u &&
                                ge_ver_id != 0u && ge_ver_id != 0xFFFFFFFFu && !ge->hw_running && s->lock_ok &&
                                s->event_ok && s->cmd_phys && s->base_phys && s->dither_phys &&
                                !s->status && s->total_size && s->empty_size >= 0 &&
                                (uint32_t)s->empty_size <= s->total_size && ge->cur_batch == 0);
    /* Stage 1 probe never enables hw_ready on its own; Stage 2 self-test must pass first. */
    return (int)s->stage1_ready;
}

static int __attribute__((unused)) asuka_ge2d_stage1_probe(uint32_t now_ms) {
    if (g_ge2d.probed) return (int)g_ge2d.stage1.stage1_ready;
#if defined(ASUKA_QEMU) || defined(QEMU_SIM) || defined(GE2D_HOST_TEST) || defined(ASUKA_OS3_HOST_TEST)
    g_ge2d.probed = 1u; g_ge2d.hw_ready = 0u;
    g_ge2d.stage1.qemu_skipped = 1u; g_ge2d.stage1.probed_ms = now_ms;
    return 0;
#else
    uint32_t sid = *(volatile uint32_t *)(uintptr_t)ASUKA_D13X_SID_VER_ADDR;
    if (!asuka_ge2d_sid_ok(sid)) {
        g_ge2d.probed = 1u; g_ge2d.hw_ready = 0u;
        g_ge2d.stage1.sid_ver = sid; g_ge2d.stage1.qemu_skipped = 1u; g_ge2d.stage1.probed_ms = now_ms;
        return 0;
    }
    /* Compare pinned stock 1945 image fingerprints (ops table + hal_ge/mutex/dcache entry words). */
    static const uint32_t expected[]={0x400a3b2au,0x400a3a56u,0,0,0x400a3a02u,0x400a39eau,0,0x400a39c8u};
    volatile const uint32_t *ops=(volatile const uint32_t *)0x4024225cu;
    unsigned i=0;
    while(i<8 && ops[i]==expected[i]) i++;
    uint8_t hal_ok = (uint8_t)(
        asuka_ge2d_read_u32_unaligned(0x400AB1DAu) == 0x01F57793u &&
        asuka_ge2d_read_u32_unaligned(0x400AB298u) == 0xA7B71101u &&
        asuka_ge2d_read_u32_unaligned(0x400AB382u) == 0xCE061101u &&
        asuka_ge2d_read_u32_unaligned(0x4016D066u) == 0xD6067179u &&
        asuka_ge2d_read_u32_unaligned(0x4016D172u) == 0xC6061141u);
    g_ge2d.stage1.hal_ge_ok = hal_ok;
    g_ge2d.stage1.ops_ok = (uint8_t)((i == 8u) && hal_ok);
    const AsukaGeData *ge = asuka_ge2d_stock_ge_ptr();
    return asuka_ge2d_stage1_probe_from(ge, asuka_ge2d_mmio_base()[ASUKA_GE_REG_VERSION_ID >> 2], sid, now_ms);
#endif
}

/* Stock-locked, non-resetting Normal Mode HW executor.
 * - Acquires stock ge->lock non-blocking (timeout=0); 1st ambiguity immediately sets ownership_paused=1.
 * - Keeps GE_CTRL=0 (IRQ disabled) so stock aic_ge_handler never fires with cur_batch==NULL.
 * - Cleans+invalidates src & dst (32B lines) before submit and dst after FINISH.
 * - On timeout: NEVER calls GE hard-reset; quarantines in-flight buffers; trips circuit breaker at 2 faults. */
static __attribute__((unused, noinline)) uint8_t asuka_ge2d_hw_exec_locked(
        uint32_t op, void *dst_ptr, uint32_t dst_stride,
        const void *src_ptr, uint32_t src_stride,
        uint16_t w, uint16_t h, uint32_t color) {
#if !ASUKA_GE2D_STAGE3_COMPILE_ENABLE
    (void)op; (void)dst_ptr; (void)dst_stride; (void)src_ptr; (void)src_stride;
    (void)w; (void)h; (void)color;
    return ASUKA_GE_ERR_BUSY;
#endif
    if (!g_ge2d.stage1.stage1_ready || g_ge2d.disabled_by_fault ||
        g_ge2d.ownership_paused || g_ge2d.ota_paused) {
        return ASUKA_GE_ERR_BUSY;
    }
    if (!dst_ptr || !w || !h) return ASUKA_GE_ERR_ALIGN;
    uint32_t bpp = (op == ASUKA_GE_OP_FILL_ARGB) ? 4u : 2u;
    if (dst_stride < (uint32_t)w * bpp || (dst_stride & 3u) != 0u) return ASUKA_GE_ERR_ALIGN;
    uint32_t dst_bytes = dst_stride * (uint32_t)h;
    uint32_t dst_phys = (uint32_t)(uintptr_t)dst_ptr;
    if ((dst_phys & 31u) != 0u || !asuka_ge2d_buf_ok(dst_ptr, dst_bytes)) {
        g_ge2d.last_err = ASUKA_GE_ERR_ALIGN;
        return ASUKA_GE_ERR_ALIGN;
    }
    if (asuka_ge2d_is_quarantined(dst_phys)) {
        g_ge2d.last_err = ASUKA_GE_ERR_QUARANTINE;
        return ASUKA_GE_ERR_QUARANTINE;
    }

    uint32_t src_phys = 0u, src_bytes = 0u;
    if (op == ASUKA_GE_OP_BITBLT) {
        if (!src_ptr || src_stride < (uint32_t)w * bpp || (src_stride & 3u) != 0u) {
            g_ge2d.last_err = ASUKA_GE_ERR_ALIGN;
            return ASUKA_GE_ERR_ALIGN;
        }
        src_bytes = src_stride * (uint32_t)h;
        src_phys = (uint32_t)(uintptr_t)src_ptr;
        if ((src_phys & 31u) != 0u || !asuka_ge2d_buf_ok(src_ptr, src_bytes)) {
            g_ge2d.last_err = ASUKA_GE_ERR_ALIGN;
            return ASUKA_GE_ERR_ALIGN;
        }
        if (asuka_ge2d_is_quarantined(src_phys)) {
            g_ge2d.last_err = ASUKA_GE_ERR_QUARANTINE;
            return ASUKA_GE_ERR_QUARANTINE;
        }
    }

    const AsukaGeData *ge = asuka_ge2d_stock_ge_ptr();
    if (!ge || !ge->lock || (uint32_t)(uintptr_t)ge != g_ge2d.stage1.ge_ptr) {
        g_ge2d.ownership_paused = 1u;
        g_ge2d.last_err = ASUKA_GE_ERR_OWNERSHIP;
        asuka_ge2d_record_first_err(ASUKA_GE_ERR_OWNERSHIP, 20u, asuka_ge2d_now_ms());
        return ASUKA_GE_ERR_OWNERSHIP;
    }
    if (asuka_ge_mutex_take(ge->lock, 0u) != 0) {
        /* 1st ownership ambiguity: pause immediately without blocking GUI. */
        g_ge2d.ownership_paused = 1u;
        g_ge2d.last_err = ASUKA_GE_ERR_LOCK;
        asuka_ge2d_record_first_err(ASUKA_GE_ERR_LOCK, 21u, asuka_ge2d_now_ms());
        return ASUKA_GE_ERR_LOCK;
    }

    volatile uint32_t *mmio = asuka_ge2d_mmio_base();
    if (ge->hw_running || ge->status || ge->cur_batch != 0 || ge->ge_mode > 1u ||
        ge->dither_phys != g_ge2d.stage1.dither_phys || !ge->wait_event ||
        (mmio[ASUKA_GE_REG_STATUS >> 2] & ASUKA_GE_STATUS_BUSY)) {
        (void)asuka_ge_mutex_give(ge->lock);
        g_ge2d.ownership_paused = 1u;
        g_ge2d.last_err = ASUKA_GE_ERR_OWNERSHIP;
        asuka_ge2d_record_first_err(ASUKA_GE_ERR_OWNERSHIP, 22u, asuka_ge2d_now_ms());
        return ASUKA_GE_ERR_OWNERSHIP;
    }

    /* Cache coherency: clean+invalidate src and dst BEFORE HW submit. */
    if (op == ASUKA_GE_OP_BITBLT) {
        asuka_ge_dcache_clean_inv((void *)(uintptr_t)src_ptr, (int32_t)asuka_ge2d_align32_up(src_bytes));
    }
    asuka_ge_dcache_clean_inv(dst_ptr, (int32_t)asuka_ge2d_align32_up(dst_bytes));

    uint32_t fmt = (op == ASUKA_GE_OP_FILL_ARGB) ? ASUKA_GE_FMT_ARGB8888 : ASUKA_GE_FMT_RGB565;
    uint32_t sz_reg = ((uint32_t)(h - 1u) << 16) | (uint32_t)(w - 1u);

    /* Save stock GE_CTRL (IRQ/CMDQ mode), then clear to 0 during Normal Mode so stock aic_ge_handler
     * never fires with cur_batch==NULL; restored on clean completion/HW_ERR before releasing ge->lock. */
    uint32_t saved_ctrl = mmio[ASUKA_GE_REG_CTRL >> 2];
    mmio[ASUKA_GE_REG_CTRL >> 2]         = 0u;
    mmio[ASUKA_GE_REG_STATUS >> 2]       = ASUKA_GE_STATUS_FINISH | ASUKA_GE_STATUS_HW_ERR | ASUKA_GE_STATUS_TIMEOUT;
    mmio[ASUKA_GE_REG_DITHER_ADDR >> 2]  = ge->dither_phys;
    mmio[ASUKA_GE_REG_SCALER0_CTRL >> 2] = 0u;
    mmio[ASUKA_GE_REG_BLEND_CTRL >> 2]   = 0u;
    mmio[ASUKA_GE_REG_DST_CTRL >> 2]     = 0u;

    if (op == ASUKA_GE_OP_BITBLT) {
        mmio[ASUKA_GE_REG_SRC_CTRL >> 2]   = (fmt << 8);
        mmio[ASUKA_GE_REG_SRC_SIZE >> 2]   = sz_reg;
        mmio[ASUKA_GE_REG_SRC_STRIDE >> 2] = src_stride;
        mmio[ASUKA_GE_REG_SRC_COLOR >> 2]  = 0u;
        mmio[ASUKA_GE_REG_SRC_ADDR0 >> 2]  = src_phys;
        mmio[ASUKA_GE_REG_SRC_ADDR1 >> 2]  = 0u;
        mmio[ASUKA_GE_REG_SRC_ADDR2 >> 2]  = 0u;
    } else {
        uint32_t argb = (op == ASUKA_GE_OP_FILL_ARGB) ? color : asuka_rgb565_to_argb8888((uint16_t)color);
        mmio[ASUKA_GE_REG_SRC_CTRL >> 2]   = 1u | (fmt << 8);
        mmio[ASUKA_GE_REG_SRC_SIZE >> 2]   = sz_reg;
        mmio[ASUKA_GE_REG_SRC_STRIDE >> 2] = 0u;
        mmio[ASUKA_GE_REG_SRC_COLOR >> 2]  = argb;
        mmio[ASUKA_GE_REG_SRC_ADDR0 >> 2]  = 0u;
        mmio[ASUKA_GE_REG_SRC_ADDR1 >> 2]  = 0u;
        mmio[ASUKA_GE_REG_SRC_ADDR2 >> 2]  = 0u;
    }

    mmio[ASUKA_GE_REG_OUT_CTRL >> 2]   = (fmt << 8);
    mmio[ASUKA_GE_REG_OUT_SIZE >> 2]   = sz_reg;
    mmio[ASUKA_GE_REG_OUT_STRIDE >> 2] = dst_stride;
    mmio[ASUKA_GE_REG_OUT_ADDR0 >> 2]  = dst_phys;
    mmio[ASUKA_GE_REG_OUT_ADDR1 >> 2]  = 0u;
    mmio[ASUKA_GE_REG_OUT_ADDR2 >> 2]  = 0u;

    asuka_ge2d_mem_barrier();
    uint32_t t0 = asuka_ge2d_now_ms();
    mmio[ASUKA_GE_REG_START >> 2] = ASUKA_GE_START_NORMAL;
    asuka_ge2d_on_start_hook(mmio);

    uint8_t err = ASUKA_GE_ERR_TIMEOUT;
    uint32_t elapsed = 0u;
    for (uint32_t polls = 0; polls < 1000000u; ++polls) {
        uint32_t st = mmio[ASUKA_GE_REG_STATUS >> 2];
        if (st & ASUKA_GE_STATUS_TIMEOUT) break;
        if ((st & ASUKA_GE_STATUS_BUSY) && (st & ASUKA_GE_STATUS_HW_ERR)) break;
        if (st & ASUKA_GE_STATUS_HW_ERR) {
            mmio[ASUKA_GE_REG_STATUS >> 2] = st;
            err = ASUKA_GE_ERR_HW_ERR;
            break;
        }
        if ((st & ASUKA_GE_STATUS_FINISH) && !(st & ASUKA_GE_STATUS_BUSY)) {
            mmio[ASUKA_GE_REG_STATUS >> 2] = st;
            err = ASUKA_GE_ERR_NONE;
            break;
        }
        elapsed = asuka_ge2d_now_ms() - t0;
        if (elapsed >= ASUKA_GE_TIMEOUT_MS) {
            err = ASUKA_GE_ERR_TIMEOUT;
            break;
        }
    }

    if (err == ASUKA_GE_ERR_NONE) {
        asuka_ge_dcache_clean_inv(dst_ptr, (int32_t)asuka_ge2d_align32_up(dst_bytes));
        elapsed = asuka_ge2d_now_ms() - t0;
        if (elapsed > 255u) elapsed = 255u;
        if ((uint8_t)elapsed > g_ge2d.peak_ms) g_ge2d.peak_ms = (uint8_t)elapsed;
        g_ge2d.consec_faults = 0u;
        g_ge2d.last_err = ASUKA_GE_ERR_NONE;
        if (op == ASUKA_GE_OP_BITBLT) g_ge2d.blit_ok++;
        else g_ge2d.fill_ok++;
    } else {
        /* NEVER hard-reset GE. Quarantine in-flight buffers on timeout; trip breaker at 2 faults. */
        if (err == ASUKA_GE_ERR_TIMEOUT) {
            g_ge2d.timeout_count++;
            /* A timed-out live transfer has unknown ownership. Do not resubmit. */
            if (g_ge2d.stage2.passed) g_ge2d.ownership_paused = 1u;
            asuka_ge2d_quarantine_add(dst_phys);
            if (op == ASUKA_GE_OP_BITBLT) asuka_ge2d_quarantine_add(src_phys);
        }
        if (g_ge2d.consec_faults < 255u) g_ge2d.consec_faults++;
        if (g_ge2d.consec_faults >= 2u) g_ge2d.disabled_by_fault = 1u;
        g_ge2d.last_err = err;
        asuka_ge2d_record_first_err(err, (uint8_t)(op == ASUKA_GE_OP_BITBLT ? 31u : 30u), asuka_ge2d_now_ms());
    }

    if (err != ASUKA_GE_ERR_TIMEOUT) {
        mmio[ASUKA_GE_REG_CTRL >> 2] = saved_ctrl;
        asuka_ge2d_mem_barrier();
    }

    (void)asuka_ge_mutex_give(ge->lock);
    return err;
}

static __attribute__((unused, noinline)) void asuka_ge2d_fillrect_argb8888(uint32_t *dst, uint32_t count, uint32_t argb) {
    if (!dst || !count) return;
#if ASUKA_GE2D_STAGE3_COMPILE_ENABLE
    if (asuka_ge2d_stage3_ready() && g_ge2d.s3_en_clear &&
        count >= (g_ge2d.s3_min_pixels ? g_ge2d.s3_min_pixels : 8192u) &&
        (count % 480u) == 0u && (count / 480u) <= 65535u) {
        uint16_t h = (uint16_t)(count / 480u);
        g_ge2d.last_op = ASUKA_GE_OP_FILL_ARGB;
        g_ge2d.last_dst = (uint32_t)(uintptr_t)dst;
        g_ge2d.last_w = 480u;
        g_ge2d.last_h = h;
        if (asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_FILL_ARGB, dst, 480u * 4u, 0, 0u, 480u, h, argb) == ASUKA_GE_ERR_NONE) {
            g_ge2d.s3_argb_fills++;
            return;
        }
    }
#endif
    if (asuka_ge2d_is_quarantined((uint32_t)(uintptr_t)dst)) return;
    g_ge2d.fallback_count++;
    while (count--) *dst++ = argb;
}

static __attribute__((unused, noinline)) int asuka_ge2d_fillrect_rgb565(uint16_t *dst, uint16_t w, uint16_t h, uint16_t color565) {
    if (!dst || !w || !h) return -1;
    uint32_t pixels=(uint32_t)w*h;
    g_ge2d.last_op = ASUKA_GE_OP_FILLRECT; g_ge2d.last_dst = (uint32_t)(uintptr_t)dst;
    g_ge2d.last_w = w; g_ge2d.last_h = h;
#if ASUKA_GE2D_STAGE3_COMPILE_ENABLE
    if (asuka_ge2d_stage3_ready() && g_ge2d.s3_en_clear &&
        pixels >= (g_ge2d.s3_min_pixels ? g_ge2d.s3_min_pixels : 8192u)) {
        if (asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_FILLRECT, dst, (uint32_t)w * 2u, 0, 0u, w, h, color565) == ASUKA_GE_ERR_NONE) {
            return 0;
        }
    }
#endif
    if (asuka_ge2d_is_quarantined((uint32_t)(uintptr_t)dst)) return -1;
    uint16_t *p = dst;
    while (pixels--) *p++ = color565;
    g_ge2d.fallback_count++;
    return 1;
}

static __attribute__((unused, noinline)) int asuka_ge2d_bitblt_rgb565(uint16_t *dst, uint16_t dst_stride_bytes,
                                    const uint16_t *src, uint16_t src_stride_bytes,
                                    uint16_t w, uint16_t h) {
    if (!dst || !src || !w || !h ||
        ((src_stride_bytes|dst_stride_bytes)&1u) || dst_stride_bytes < w*2u || src_stride_bytes < w*2u) return -1;
    g_ge2d.last_op = ASUKA_GE_OP_BITBLT; g_ge2d.last_dst = (uint32_t)(uintptr_t)dst;
    g_ge2d.last_w = w; g_ge2d.last_h = h;
#if ASUKA_GE2D_STAGE3_COMPILE_ENABLE
    uint32_t pixels = (uint32_t)w * (uint32_t)h;
    if (asuka_ge2d_stage3_ready() && g_ge2d.s3_en_cp_copy &&
        pixels >= (g_ge2d.s3_min_pixels ? g_ge2d.s3_min_pixels : 8192u)) {
        if (asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_BITBLT, dst, dst_stride_bytes, src, src_stride_bytes, w, h, 0u) == ASUKA_GE_ERR_NONE) {
            return 0;
        }
    }
#endif
    if (asuka_ge2d_is_quarantined((uint32_t)(uintptr_t)dst)) return -1;
    uint16_t dp = (uint16_t)(dst_stride_bytes >> 1), sp = (uint16_t)(src_stride_bytes >> 1);
    for (uint16_t y = 0u; y < h; y++) {
        uint16_t *d = dst + (uint32_t)y * dp;
        const uint16_t *s = src + (uint32_t)y * sp;
        for (uint16_t x = 0u; x < w; x++) d[x] = s[x];
    }
    g_ge2d.fallback_count++;
    return 1;
}

#endif /* ASUKA_OS3_GE2D_ACCEL_H */
