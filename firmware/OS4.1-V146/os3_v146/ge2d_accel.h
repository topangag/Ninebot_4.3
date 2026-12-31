/* V68: Unified GE2D Normal-Mode executor (FILLRECT, ROI BITBLT, BLEND_CTRL, SCALER0)
 * strictly aligned with ArtInChip Luban-Lite hal_ge_reg.h / hal_ge_hw.c / hal_ge_normal.c,
 * gated by stock Stage 1 probe and Stage 2 off-screen CMA self-test. */
#include "ge2d_switch.h"
#ifndef ASUKA_OS3_GE2D_ACCEL_H
#define ASUKA_OS3_GE2D_ACCEL_H

#include <stdint.h>

#ifndef ASUKA_GE2D_STAGE2_SELFTEST_ENABLE
#define ASUKA_GE2D_STAGE2_SELFTEST_ENABLE 1
#endif
#ifndef ASUKA_GE2D_STAGE3_COMPILE_ENABLE
#define ASUKA_GE2D_STAGE3_COMPILE_ENABLE 0
#endif

#if ASUKA_GE2D_STAGE3_COMPILE_ENABLE && !defined(GE2D_HOST_TEST) && !defined(V59_CP_ONLY)
#error Stage 3 live render requires on-vehicle Stage 2 pass and perf calibration first
#endif

#define ASUKA_GE_OP_FILLRECT      1u
#define ASUKA_GE_OP_BITBLT        2u
#define ASUKA_GE_OP_FILL_ARGB     3u
#define ASUKA_GE_OP_BLEND         4u
#define ASUKA_GE_OP_SCALE         5u
#define ASUKA_GE_OP_SCALE_BLEND   6u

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
#define ASUKA_GE_TIMEOUT_MS       30u

/* Official ArtInChip Luban-Lite hal_ge_reg.h offsets */
#define ASUKA_GE_REG_CTRL            0x000u
#define ASUKA_GE_REG_STATUS          0x004u
#define ASUKA_GE_REG_START           0x008u
#define ASUKA_GE_REG_VERSION_ID      0x00Cu
#define ASUKA_GE_REG_SRC_CTRL        0x010u
#define ASUKA_GE_REG_SRC_SIZE        0x014u
#define ASUKA_GE_REG_SRC_STRIDE      0x018u
#define ASUKA_GE_REG_SRC_COLOR       0x01Cu
#define ASUKA_GE_REG_SRC_ADDR0       0x020u
#define ASUKA_GE_REG_SRC_ADDR1       0x024u
#define ASUKA_GE_REG_SRC_ADDR2       0x028u
#define ASUKA_GE_REG_DST_CTRL        0x050u
#define ASUKA_GE_REG_DST_SIZE        0x054u
#define ASUKA_GE_REG_DST_STRIDE      0x058u
#define ASUKA_GE_REG_DST_ADDR0       0x060u
#define ASUKA_GE_REG_DST_ADDR1       0x064u
#define ASUKA_GE_REG_DST_ADDR2       0x068u
#define ASUKA_GE_REG_BLEND_CTRL      0x090u
#define ASUKA_GE_REG_CK_COLOR        0x094u
#define ASUKA_GE_REG_OUT_CTRL        0x100u
#define ASUKA_GE_REG_OUT_SIZE        0x104u
#define ASUKA_GE_REG_OUT_STRIDE      0x108u
#define ASUKA_GE_REG_OUT_ADDR0       0x110u
#define ASUKA_GE_REG_OUT_ADDR1       0x114u
#define ASUKA_GE_REG_OUT_ADDR2       0x118u
#define ASUKA_GE_REG_DITHER_ADDR     0x120u
#define ASUKA_GE_REG_SCALER0_CTRL    0x200u
#define ASUKA_GE_REG_SCALER0_IN_SZ   0x210u
#define ASUKA_GE_REG_SCALER0_OUT_SZ  0x214u
#define ASUKA_GE_REG_SCALER0_H_PHASE 0x218u
#define ASUKA_GE_REG_SCALER0_H_RATIO 0x21Cu
#define ASUKA_GE_REG_SCALER0_V_PHASE 0x220u
#define ASUKA_GE_REG_SCALER0_V_RATIO 0x224u

#define ASUKA_GE_STATUS_FINISH    (1u << 0)
#define ASUKA_GE_STATUS_HW_ERR    (1u << 1)
#define ASUKA_GE_STATUS_TIMEOUT   (1u << 3)
#define ASUKA_GE_STATUS_BUSY      (1u << 5)

/* Official ArtInChip hal_ge_reg.h / hal_ge_hw.c bit definitions */
#define ASUKA_GE_START_NORMAL     ((1u << 2) | (1u << 0)) /* GE_SW_RESET | GE_START_EN */
#define ASUKA_GE_SRC_EN           (1u << 0)               /* SRC_SURFACE_EN */
#define ASUKA_GE_SRC_MODE_BUF     (0u << 2)               /* SRC_SURFACE_SOURCE_MODE(0) */
#define ASUKA_GE_SRC_MODE_FILL    (1u << 2)               /* SRC_SURFACE_SOURCE_MODE(1) */
#define ASUKA_GE_SRC_PREMUL(x)    (((uint32_t)(x) & 1u) << 21)
#define ASUKA_GE_SRC_ALPHA_M(x)   (((uint32_t)(x) & 3u) << 22) /* 0=pixel, 1=global, 2=pixel*global */
#define ASUKA_GE_SRC_G_ALPHA(x)   (((uint32_t)(x) & 0xFFu) << 24)
#define ASUKA_GE_DST_EN           (1u << 0)
#define ASUKA_GE_DST_FMT(x)       (((uint32_t)(x) & 0x7Fu) << 8)
#define ASUKA_GE_DST_ALPHA_M(x)   (((uint32_t)(x) & 3u) << 22)
#define ASUKA_GE_DST_G_ALPHA(x)   (((uint32_t)(x) & 0xFFu) << 24)
#define ASUKA_GE_BLEND_EN         (1u << 0)
#define ASUKA_GE_BLEND_CK_EN      (1u << 1)
#define ASUKA_GE_BLEND_DST_COEF(x) (((uint32_t)(x) & 7u) << 8)
#define ASUKA_GE_BLEND_SRC_COEF(x) (((uint32_t)(x) & 7u) << 11)
#define ASUKA_GE_SCALER0_EN       (1u << 0)
#define ASUKA_GE_SIZE_REG(w, h)   ((((uint32_t)(h) & 0x1FFFu) << 16) | ((uint32_t)(w) & 0x1FFFu))
#define ASUKA_GE_INIT_PHASE(step) (((step) >= (1u << 16)) ? (((step) >> 1) - (1u << 15)) : ((step) >> 1))
#define ASUKA_GE_CLK_ID           28u

#define ASUKA_GE_ERR_NONE         0u
#define ASUKA_GE_ERR_BUSY         1u
#define ASUKA_GE_ERR_HW_ERR       2u
#define ASUKA_GE_ERR_TIMEOUT      3u
#define ASUKA_GE_ERR_OWNERSHIP    4u
#define ASUKA_GE_ERR_QUARANTINE   5u
#define ASUKA_GE_ERR_ALIGN        6u
#define ASUKA_GE_ERR_LOCK         7u

/* V95/V105 cache-skip flags carried in AsukaGe2dOpDesc.ck_en upper bits (bit 0 remains CK enable). */
#define ASUKA_GE_FL_SRC_CLEAN       (1u << 1)
#define ASUKA_GE_FL_DST_PRE_CLEAN   (1u << 2)
#define ASUKA_GE_FL_DST_NO_POST_INV (1u << 3)

/* Unified Normal-Mode operation descriptor */
typedef struct {
    uint32_t op;          /* ASUKA_GE_OP_* */
    void    *dst_ptr;     /* base buffer (32B aligned) */
    uint32_t dst_stride;  /* bytes per row (4B aligned) */
    const void *src_ptr;  /* base buffer (32B aligned, NULL for FILL) */
    uint32_t src_stride;  /* bytes per row (4B aligned) */
    uint16_t src_x, src_y, src_w, src_h;
    uint16_t dst_x, dst_y, dst_w, dst_h;
    uint32_t color;       /* fill color or 24-bit color-key RGB */
    uint8_t  src_fmt;     /* ASUKA_GE_FMT_RGB565 or ASUKA_GE_FMT_ARGB8888 */
    uint8_t  alpha_mode;  /* 0=pixel, 1=global, 2=pixel*global */
    uint8_t  global_alpha;/* 0..255 */
    uint8_t  ck_en;       /* 1=enable color key */
} AsukaGe2dOpDesc;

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
#define GE_OFFSET(x,n) _Static_assert(__builtin_offsetof(AsukaGeData,x)==n,#x " stock offset")
GE_OFFSET(lock,0x10); GE_OFFSET(wait_event,0x18); GE_OFFSET(hw_running,0x24);
GE_OFFSET(free_list,0x28); GE_OFFSET(ready_list,0x30); GE_OFFSET(cur_batch,0x38);
GE_OFFSET(cmd_phys,0x40); GE_OFFSET(dither_phys,0x50); GE_OFFSET(total_size,0x54);
GE_OFFSET(empty_size,0x58); GE_OFFSET(write_offset,0x5c); GE_OFFSET(client_list,0x60); GE_OFFSET(ge_mode,0x68);
#undef GE_OFFSET
_Static_assert(sizeof(AsukaGeBatch) == 0x14u, "AsukaGeBatch 0x14 ABI");
#endif

typedef struct {
    uint32_t sid_ver, ge_ptr, ge_version_id, cmd_phys, total_size;
    int32_t  empty_size;
    uint32_t ge_mode, probed_ms, base_phys, dither_phys, status;
    uint8_t  hw_running, lock_ok, event_ok, stage1_ready, qemu_skipped, log_written, queue_abi_ok, hal_ge_ok;
    uint8_t  dcache_abi_ok, pm_abi_ok, clk_ok, pad_p1;
} AsukaGe2dProbeSnapshot;

typedef struct {
    uint8_t  ran, passed, fail_stage, tests_passed;
    uint16_t pixel_diffs, guard_errs;
    uint8_t  quarantined_count, min_size_idx, log_written, pad_s2;
    uint32_t quarantined_addrs[4];
    uint8_t  fill_ms[4], blit_ms[4], cpu_fill_ms[4], cpu_blit_ms[4];
    uint32_t ran_ms;
    uint8_t  psram_probe_status; /* 0=not_run, 1=PASS, 2=FAIL, 3=skipped */
    uint8_t  psram_probe_ms;
    uint16_t psram_probe_diffs;
    /* V68/V69 Phase D off-screen capability selftest results */
    uint8_t  roi_passed, blend_passed, scale_passed, ext_fail_stage;
    uint8_t  blend_ms, scale_ms, roi_ms, ext_sub_pass;
    uint16_t blend_diffs, scale_diffs;
    uint16_t ext_sample_px, ext_expect_px;
    uint8_t  ext_last_err, ext_pad2, ext_pad3, ext_pad4;
} AsukaGe2dStage2State;

typedef struct {
    uint8_t  probed, hw_ready, disabled_by_fault, consec_faults;
    uint32_t fill_ok, blit_ok, fallback_count, timeout_count;
    uint32_t blend_ok, scale_ok, sched_preempts;
    uint32_t req_seq, done_seq, last_hw_status;
    uint32_t pre_status, start_status, first_finish_ms, poll_ms, poll_count, status_edges;
    uint8_t poll_exit; /* 1 done, 2 hw timeout, 3 busy+error, 4 error, 5 deadline, 6 poll bound, 7 acked */
    uint32_t last_op, last_dst;
    uint16_t last_w, last_h;
    uint8_t  last_err, peak_ms, ota_paused, ownership_paused;
    uint8_t  first_err, first_err_stage, sched_last_preempt_reason, sched_active_client;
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
typedef int32_t (*asuka_ge_clk_en_fn)(uint32_t clk_id);

#ifndef GE2D_HOST_TEST
#define asuka_ge2d_mmio_base()                ((volatile uint32_t *)(uintptr_t)ASUKA_GE_MMIO_BASE)
#define asuka_ge2d_now_ms()                   (*(volatile uint32_t *)0x40426E10u)
#define asuka_ge_mutex_take(m, t)             (((asuka_ge_mutex_take_fn)0x4016D066u)((m), (t)))
#define asuka_ge_mutex_give(m)                (((asuka_ge_mutex_give_fn)0x4016D172u)((m)))
#define asuka_ge_dcache_clean_inv(a, sz)      (((asuka_ge_dcache_fn)0x400AB1DAu)((a), (sz)))
#define asuka_ge_clk_is_enabled(id)           (((asuka_ge_clk_en_fn)0x400A8D86u)((id)))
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
static inline int32_t asuka_ge_clk_is_enabled(uint32_t id) { (void)id; return 1; }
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

static inline void asuka_ge2d_dcache_span(uintptr_t start, uint32_t bytes) {
    uintptr_t aligned = start & ~(uintptr_t)31u;
    uint32_t len = asuka_ge2d_align32_up((uint32_t)(start - aligned) + bytes);
    asuka_ge_dcache_clean_inv((void *)aligned, (int32_t)len);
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
    s->stage1_ready = (uint8_t)(s->queue_abi_ok && asuka_ge2d_sid_ok(sid_ver) && ge->ge_mode == 1u &&
                                ge_ver_id != 0u && ge_ver_id != 0xFFFFFFFFu && !ge->hw_running && s->lock_ok &&
                                s->event_ok && s->cmd_phys && s->base_phys && s->dither_phys &&
                                !s->status && s->total_size && s->empty_size >= 0 &&
                                (uint32_t)s->empty_size == s->total_size && !ge->batch_full && ge->cur_batch == 0);
    return (int)s->stage1_ready;
}

static inline unsigned ge_device_mask(const volatile uint8_t *dev){
    if(!dev || dev[0]!='g' || dev[1]!='e' || dev[2]!=0) return 0;
    unsigned mask=64;
    const volatile uint32_t *cb=(const volatile uint32_t *)(dev+0x30);
    for(unsigned i=0;i<6;i++) if(cb[i]) mask|=1u<<i;
    return mask;
}

static inline unsigned ge_queue_state(const volatile AsukaGeData *g){
    if(!g) return 0;
    unsigned q=1;
    if(g->hw_running || g->cur_batch || g->batch_full || g->status) q|=2;
    if(g->ready_list.next!=&g->ready_list || g->ready_list.prev!=&g->ready_list) q|=4;
    if(g->total_size!=1920u || g->empty_size!=1920 || g->ge_mode!=1 ||
       g->write_offset<0 || g->write_offset>=1920 || (g->write_offset&31)) q|=8;
    if(g->client_list.next!=&g->client_list || g->client_list.prev!=&g->client_list) q|=16;
    if(!g->lock || !g->wait_event || !g->cmd_phys || (g->cmd_phys&127u) ||
       !g->base_phys || !g->dither_phys || (g->dither_phys&127u)) q|=32;
    return q;
}

static inline unsigned ge_queue_observe(const volatile AsukaGeData *g){
    unsigned before=ge_queue_state(g);
    asuka_ge2d_mem_barrier();
    unsigned after=ge_queue_state(g);
    return before|after|(before!=after?64u:0u);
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
    static const uint32_t gpai[]={0x400a3b2au,0x400a3a56u,0,0,0x400a3a02u,0x400a39eau,0,0x400a39c8u};
    volatile const uint32_t *slots=(volatile const uint32_t *)0x4024225cu;
    unsigned i=0;
    while(i<8 && slots[i]==gpai[i]) ++i;
    uint8_t queue_ok=(uint8_t)(
        asuka_ge2d_read_u32_unaligned(0x400AB218u)==0x435c5918u &&
        asuka_ge2d_read_u32_unaligned(0x400AB23Au)==0x18b007b7u &&
        asuka_ge2d_read_u32_unaligned(0x400AB302u)==0x4c345c1cu &&
        asuka_ge2d_read_u32_unaligned(0x400AB326u)==0x0b2c20efu &&
        asuka_ge2d_read_u32_unaligned(0x400AB360u)==0xeb9ff0efu &&
        asuka_ge2d_read_u32_unaligned(0x400AB37Cu)==0x05cc20efu &&
        asuka_ge2d_read_u32_unaligned(0x400AB58Eu)==0xfa87ac23u &&
        asuka_ge2d_read_u32_unaligned(0x4016D3D8u)==0xca261101u);
    uint8_t hal_ok = (uint8_t)(
        asuka_ge2d_read_u32_unaligned(0x400AB1DAu) == 0x01F57793u &&
        asuka_ge2d_read_u32_unaligned(0x400AB298u) == 0xA7B71101u &&
        asuka_ge2d_read_u32_unaligned(0x400AB382u) == 0xCE061101u &&
        asuka_ge2d_read_u32_unaligned(0x4016D066u) == 0xD6067179u &&
        asuka_ge2d_read_u32_unaligned(0x4016D172u) == 0xC6061141u);
    uint8_t dcache_ok = (uint8_t)(
        asuka_ge2d_read_u32_unaligned(0x400AB1F4u) == 0x0FF0000Fu &&
        asuka_ge2d_read_u32_unaligned(0x400AB1F8u) == 0x0180000Bu &&
        asuka_ge2d_read_u32_unaligned(0x400AB210u) == 0x02B7800Bu);
    uint8_t pm_ok = (uint8_t)(
        asuka_ge2d_read_u32_unaligned(0x400A3934u) == 0xC6061141u &&
        asuka_ge2d_read_u32_unaligned(0x400A3954u) == 0x146C90EFu &&
        asuka_ge2d_read_u32_unaligned(0x400A3964u) == 0x2E7A60EFu &&
        asuka_ge2d_read_u32_unaligned(0x40368EB0u) == 0x400A399Eu &&
        asuka_ge2d_read_u32_unaligned(0x40368EB4u) == 0x400A3974u &&
        asuka_ge2d_read_u32_unaligned(0x400A8D86u) == 0xFFF50693u &&
        asuka_ge2d_read_u32_unaligned(0x400A8D8Au) == 0x03100793u);
    g_ge2d.stage1.hal_ge_ok = hal_ok;
    g_ge2d.stage1.dcache_abi_ok = dcache_ok;
    g_ge2d.stage1.pm_abi_ok = pm_ok;
    g_ge2d.stage1.queue_abi_ok = (uint8_t)((i == 8u) && hal_ok && queue_ok && dcache_ok && pm_ok);
    if(!g_ge2d.stage1.queue_abi_ok) return asuka_ge2d_stage1_probe_from(0,0,sid,now_ms);
    g_ge2d.stage1.clk_ok = (uint8_t)(asuka_ge_clk_is_enabled(ASUKA_GE_CLK_ID) > 0);
    const AsukaGeData *ge = asuka_ge2d_stock_ge_ptr();
    unsigned q=ge_queue_observe(ge);
    if(!q || (q&32u)) return asuka_ge2d_stage1_probe_from(0,0,sid,now_ms);
    int ok=asuka_ge2d_stage1_probe_from(ge,asuka_ge2d_mmio_base()[ASUKA_GE_REG_VERSION_ID >> 2],sid,now_ms);
    g_ge2d.stage1.stage1_ready=(uint8_t)(ok && g_ge2d.stage1.clk_ok && q==1 && ge_queue_observe(ge)==1);
    return g_ge2d.stage1.stage1_ready;
#endif
}

/* Unified stock-locked, non-resetting Normal Mode HW executor.
 * Supports: FILLRECT, FILL_ARGB, ROI BITBLT, BLEND (global/pixel alpha + optional CK),
 * SCALER0 bilinear scaling, and combined SCALE+BLEND. */
static __attribute__((unused, noinline)) uint8_t asuka_ge2d_exec_desc(const AsukaGe2dOpDesc *d) {
#if !ASUKA_GE2D_STAGE2_SELFTEST_ENABLE && !ASUKA_GE2D_STAGE3_COMPILE_ENABLE
    (void)d;
    return ASUKA_GE_ERR_BUSY;
#endif
    if (!d || !g_ge2d.stage1.stage1_ready || g_ge2d.disabled_by_fault ||
        g_ge2d.ownership_paused || g_ge2d.ota_paused) {
        return ASUKA_GE_ERR_BUSY;
    }
    if (asuka_ge_clk_is_enabled(ASUKA_GE_CLK_ID) <= 0) {
        g_ge2d.stage1.clk_ok = 0u;
        g_ge2d.ownership_paused = 1u;
        g_ge2d.last_err = ASUKA_GE_ERR_OWNERSHIP;
        asuka_ge2d_record_first_err(ASUKA_GE_ERR_OWNERSHIP, 19u, asuka_ge2d_now_ms());
        return ASUKA_GE_ERR_OWNERSHIP;
    }
    g_ge2d.stage1.clk_ok = 1u;

    uint32_t op = d->op;
    uint16_t dw = d->dst_w, dh = d->dst_h;
    uint16_t sw = d->src_w ? d->src_w : dw;
    uint16_t sh = d->src_h ? d->src_h : dh;
    if (!d->dst_ptr || !dw || !dh) { g_ge2d.last_err = ASUKA_GE_ERR_ALIGN; return ASUKA_GE_ERR_ALIGN; }

    int is_fill  = (op == ASUKA_GE_OP_FILLRECT || op == ASUKA_GE_OP_FILL_ARGB);
    int is_blend = (op == ASUKA_GE_OP_BLEND || op == ASUKA_GE_OP_SCALE_BLEND);
    int is_scale = (op == ASUKA_GE_OP_SCALE || op == ASUKA_GE_OP_SCALE_BLEND);
    if (is_scale && (sw < 4u || sh < 4u || dw < 4u || dh < 4u)) {
        g_ge2d.last_err = ASUKA_GE_ERR_ALIGN;
        return ASUKA_GE_ERR_ALIGN;
    }

    uint32_t dst_bpp = (op == ASUKA_GE_OP_FILL_ARGB) ? 4u : 2u;
    uint32_t dst_fmt = (op == ASUKA_GE_OP_FILL_ARGB) ? ASUKA_GE_FMT_ARGB8888 : ASUKA_GE_FMT_RGB565;
    uint32_t dst_end_x = (uint32_t)d->dst_x + (uint32_t)dw;
    uint32_t dst_end_y = (uint32_t)d->dst_y + (uint32_t)dh;
    if (d->dst_stride < dst_end_x * dst_bpp || (d->dst_stride & 3u) != 0u ||
        dst_end_y == 0u || d->dst_stride > (0x004E0000u / dst_end_y)) {
        g_ge2d.last_err = ASUKA_GE_ERR_ALIGN;
        return ASUKA_GE_ERR_ALIGN;
    }
    uint32_t dst_total_bytes = d->dst_stride * dst_end_y;
    uint32_t dst_base_phys = (uint32_t)(uintptr_t)d->dst_ptr;
    if ((dst_base_phys & 31u) != 0u || !asuka_ge2d_buf_ok(d->dst_ptr, dst_total_bytes)) {
        g_ge2d.last_err = ASUKA_GE_ERR_ALIGN;
        return ASUKA_GE_ERR_ALIGN;
    }
    if (asuka_ge2d_is_quarantined(dst_base_phys)) {
        g_ge2d.last_err = ASUKA_GE_ERR_QUARANTINE;
        return ASUKA_GE_ERR_QUARANTINE;
    }
    uint32_t dst_roi_off = (uint32_t)d->dst_y * d->dst_stride + (uint32_t)d->dst_x * dst_bpp;
    uint32_t dst_roi_phys = dst_base_phys + dst_roi_off;
    uint32_t dst_roi_bytes = (uint32_t)(dh - 1u) * d->dst_stride + (uint32_t)dw * dst_bpp;

    uint32_t src_base_phys = 0u, src_roi_phys = 0u, src_roi_bytes = 0u;
    uint32_t src_fmt = (uint32_t)d->src_fmt;
    if (!is_fill) {
        if (src_fmt != ASUKA_GE_FMT_RGB565 && src_fmt != ASUKA_GE_FMT_ARGB8888) {
            g_ge2d.last_err = ASUKA_GE_ERR_ALIGN;
            return ASUKA_GE_ERR_ALIGN;
        }
        uint32_t src_bpp = (src_fmt == ASUKA_GE_FMT_ARGB8888) ? 4u : 2u;
        uint32_t src_end_x = (uint32_t)d->src_x + (uint32_t)sw;
        uint32_t src_end_y = (uint32_t)d->src_y + (uint32_t)sh;
        if (!d->src_ptr || !sw || !sh || d->src_stride < src_end_x * src_bpp ||
            (d->src_stride & 3u) != 0u || d->src_stride > (0x004E0000u / src_end_y)) {
            g_ge2d.last_err = ASUKA_GE_ERR_ALIGN;
            return ASUKA_GE_ERR_ALIGN;
        }
        uint32_t src_total_bytes = d->src_stride * src_end_y;
        src_base_phys = (uint32_t)(uintptr_t)d->src_ptr;
        if ((src_base_phys & 31u) != 0u || !asuka_ge2d_buf_ok(d->src_ptr, src_total_bytes)) {
            g_ge2d.last_err = ASUKA_GE_ERR_ALIGN;
            return ASUKA_GE_ERR_ALIGN;
        }
        uintptr_t s0 = (uintptr_t)d->src_ptr, s1 = s0 + asuka_ge2d_align32_up(src_total_bytes);
        uintptr_t d0 = (uintptr_t)d->dst_ptr, d1 = d0 + asuka_ge2d_align32_up(dst_total_bytes);
        if (s0 < d1 && d0 < s1) {
            g_ge2d.last_err = ASUKA_GE_ERR_ALIGN;
            return ASUKA_GE_ERR_ALIGN;
        }
        if (asuka_ge2d_is_quarantined(src_base_phys)) {
            g_ge2d.last_err = ASUKA_GE_ERR_QUARANTINE;
            return ASUKA_GE_ERR_QUARANTINE;
        }
        uint32_t src_roi_off = (uint32_t)d->src_y * d->src_stride + (uint32_t)d->src_x * src_bpp;
        src_roi_phys = src_base_phys + src_roi_off;
        src_roi_bytes = (uint32_t)(sh - 1u) * d->src_stride + (uint32_t)sw * src_bpp;
    }

    const AsukaGeData *ge = asuka_ge2d_stock_ge_ptr();
    if (!ge || !ge->lock || (uint32_t)(uintptr_t)ge != g_ge2d.stage1.ge_ptr) {
        g_ge2d.ownership_paused = 1u;
        g_ge2d.last_err = ASUKA_GE_ERR_OWNERSHIP;
        asuka_ge2d_record_first_err(ASUKA_GE_ERR_OWNERSHIP, 20u, asuka_ge2d_now_ms());
        return ASUKA_GE_ERR_OWNERSHIP;
    }
    if (asuka_ge_mutex_take(ge->lock, 0u) != 0) {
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

    /* Cache coherency: clean+invalidate 32B-aligned ROI spans before HW submit (skip known-clean immutable/GE-owned surfaces). */
    if (!is_fill && !(d->ck_en & ASUKA_GE_FL_SRC_CLEAN)) asuka_ge2d_dcache_span((uintptr_t)src_roi_phys, src_roi_bytes);
    if (!(d->ck_en & ASUKA_GE_FL_DST_PRE_CLEAN)) asuka_ge2d_dcache_span((uintptr_t)dst_roi_phys, dst_roi_bytes);

    g_ge2d.last_op = op; g_ge2d.last_w = dw; g_ge2d.last_h = dh;
    g_ge2d.pre_status = mmio[ASUKA_GE_REG_STATUS >> 2];
    if (g_ge2d.pre_status & ASUKA_GE_STATUS_BUSY) {
        (void)asuka_ge_mutex_give(ge->lock);
        g_ge2d.ownership_paused = 1u;
        g_ge2d.last_err = ASUKA_GE_ERR_OWNERSHIP;
        asuka_ge2d_record_first_err(ASUKA_GE_ERR_OWNERSHIP, 22u, asuka_ge2d_now_ms());
        return ASUKA_GE_ERR_OWNERSHIP;
    }
    g_ge2d.first_finish_ms = 0xffffffffu;
    g_ge2d.status_edges = 0u;
    g_ge2d.poll_exit = 6u;
    uint32_t saved_ctrl = mmio[ASUKA_GE_REG_CTRL >> 2];
    mmio[ASUKA_GE_REG_CTRL >> 2]        = 0u;
    mmio[ASUKA_GE_REG_STATUS >> 2]      = ASUKA_GE_STATUS_FINISH | ASUKA_GE_STATUS_HW_ERR | ASUKA_GE_STATUS_TIMEOUT;
    mmio[ASUKA_GE_REG_DITHER_ADDR >> 2] = ge->dither_phys;

    uint32_t out_sz = ASUKA_GE_SIZE_REG(dw, dh);
    if (is_fill) {
        uint32_t argb = (op == ASUKA_GE_OP_FILL_ARGB) ? d->color : asuka_rgb565_to_argb8888((uint16_t)d->color);
        mmio[ASUKA_GE_REG_SRC_CTRL >> 2]   = ASUKA_GE_SRC_EN | ASUKA_GE_SRC_MODE_FILL | (ASUKA_GE_FMT_ARGB8888 << 8);
        mmio[ASUKA_GE_REG_SRC_SIZE >> 2]   = out_sz;
        mmio[ASUKA_GE_REG_SRC_STRIDE >> 2] = d->dst_stride;
        mmio[ASUKA_GE_REG_SRC_COLOR >> 2]  = argb;
        mmio[ASUKA_GE_REG_SRC_ADDR0 >> 2]  = dst_roi_phys;
    } else {
        uint32_t src_ctrl = ASUKA_GE_SRC_EN | ASUKA_GE_SRC_MODE_BUF | (src_fmt << 8);
        if (is_blend) {
            uint32_t premul = (d->alpha_mode == 0u && !(d->ck_en & 1u) && src_fmt == ASUKA_GE_FMT_ARGB8888) ? 1u : 0u;
            src_ctrl |= ASUKA_GE_SRC_G_ALPHA(d->global_alpha) |
                        ASUKA_GE_SRC_ALPHA_M(d->alpha_mode) |
                        ASUKA_GE_SRC_PREMUL(premul);
        }
        mmio[ASUKA_GE_REG_SRC_CTRL >> 2]   = src_ctrl;
        mmio[ASUKA_GE_REG_SRC_SIZE >> 2]   = ASUKA_GE_SIZE_REG(sw, sh);
        mmio[ASUKA_GE_REG_SRC_STRIDE >> 2] = d->src_stride;
        mmio[ASUKA_GE_REG_SRC_COLOR >> 2]  = 0u;
        mmio[ASUKA_GE_REG_SRC_ADDR0 >> 2]  = src_roi_phys;
    }
    mmio[ASUKA_GE_REG_SRC_ADDR1 >> 2] = 0u;
    mmio[ASUKA_GE_REG_SRC_ADDR2 >> 2] = 0u;

    if (is_blend) {
        /* Official hal_ge_normal.c: DST_SURFACE_EN + BLENDING_CTRL (GE_PD_NONE / SRC_OVER). */
        uint32_t src_coef = (d->alpha_mode == 0u && !(d->ck_en & 1u) && src_fmt == ASUKA_GE_FMT_ARGB8888) ? 1u : 2u;
        uint32_t blend_reg = ASUKA_GE_BLEND_SRC_COEF(src_coef) | ASUKA_GE_BLEND_DST_COEF(3u) | ASUKA_GE_BLEND_EN;
        if (d->ck_en & 1u) {
            blend_reg |= ASUKA_GE_BLEND_CK_EN;
            mmio[ASUKA_GE_REG_CK_COLOR >> 2] = d->color & 0x00FFFFFFu;
        }
        mmio[ASUKA_GE_REG_DST_CTRL >> 2]   = ASUKA_GE_DST_G_ALPHA(255u) | ASUKA_GE_DST_ALPHA_M(1u) |
                                             ASUKA_GE_DST_FMT(dst_fmt) | ASUKA_GE_DST_EN;
        mmio[ASUKA_GE_REG_DST_SIZE >> 2]   = out_sz;
        mmio[ASUKA_GE_REG_DST_STRIDE >> 2] = d->dst_stride;
        mmio[ASUKA_GE_REG_DST_ADDR0 >> 2]  = dst_roi_phys;
        mmio[ASUKA_GE_REG_DST_ADDR1 >> 2]  = 0u;
        mmio[ASUKA_GE_REG_DST_ADDR2 >> 2]  = 0u;
        mmio[ASUKA_GE_REG_BLEND_CTRL >> 2] = blend_reg;
    } else {
        mmio[ASUKA_GE_REG_DST_CTRL >> 2]   = 0u;
        mmio[ASUKA_GE_REG_BLEND_CTRL >> 2] = 0u;
    }

    if (is_scale && (sw != dw || sh != dh)) {
        /* Official hal_ge_normal.c RGB bilinear SCALER0 programming */
        uint32_t dx = ((uint32_t)sw << 16) / (uint32_t)dw;
        uint32_t dy = ((uint32_t)sh << 16) / (uint32_t)dh;
        mmio[ASUKA_GE_REG_SCALER0_IN_SZ >> 2]   = ASUKA_GE_SIZE_REG(sw, sh);
        mmio[ASUKA_GE_REG_SCALER0_OUT_SZ >> 2]  = out_sz;
        mmio[ASUKA_GE_REG_SCALER0_H_PHASE >> 2] = ASUKA_GE_INIT_PHASE(dx) & 0xFFFFFu;
        mmio[ASUKA_GE_REG_SCALER0_H_RATIO >> 2] = dx & 0x1FFFFFu;
        mmio[ASUKA_GE_REG_SCALER0_V_PHASE >> 2] = ASUKA_GE_INIT_PHASE(dy) & 0xFFFFFu;
        mmio[ASUKA_GE_REG_SCALER0_V_RATIO >> 2] = dy & 0x1FFFFFu;
        mmio[ASUKA_GE_REG_SCALER0_CTRL >> 2]    = ASUKA_GE_SCALER0_EN;
    } else {
        mmio[ASUKA_GE_REG_SCALER0_CTRL >> 2]    = 0u;
    }

    mmio[ASUKA_GE_REG_OUT_CTRL >> 2]   = (dst_fmt << 8);
    mmio[ASUKA_GE_REG_OUT_SIZE >> 2]   = out_sz;
    mmio[ASUKA_GE_REG_OUT_STRIDE >> 2] = d->dst_stride;
    mmio[ASUKA_GE_REG_OUT_ADDR0 >> 2]  = dst_roi_phys;
    mmio[ASUKA_GE_REG_OUT_ADDR1 >> 2]  = 0u;
    mmio[ASUKA_GE_REG_OUT_ADDR2 >> 2]  = 0u;

    asuka_ge2d_mem_barrier();
    g_ge2d.req_seq++;
    uint32_t t0 = asuka_ge2d_now_ms();
    mmio[ASUKA_GE_REG_START >> 2] = ASUKA_GE_START_NORMAL;
    asuka_ge2d_on_start_hook(mmio);

    uint8_t err = ASUKA_GE_ERR_TIMEOUT;
    uint32_t elapsed = 0u, last_st = 0u, acked = 0u;
    for (uint32_t polls = 0; polls < 1000000u; ++polls) {
        uint32_t st = mmio[ASUKA_GE_REG_STATUS >> 2];
        if (!polls) g_ge2d.start_status = st;
        else g_ge2d.status_edges |= st ^ last_st;
        g_ge2d.poll_count = polls + 1u;
        last_st = st;
        if ((st & ASUKA_GE_STATUS_FINISH) && g_ge2d.first_finish_ms == 0xffffffffu)
            g_ge2d.first_finish_ms = asuka_ge2d_now_ms() - t0;
        if (st & ASUKA_GE_STATUS_TIMEOUT) { g_ge2d.poll_exit = 2u; break; }
        if ((st & ASUKA_GE_STATUS_BUSY) && (st & ASUKA_GE_STATUS_HW_ERR)) { g_ge2d.poll_exit = 3u; break; }
        if (st & ASUKA_GE_STATUS_HW_ERR) {
            g_ge2d.poll_exit = 4u;
            mmio[ASUKA_GE_REG_STATUS >> 2] = st;
            err = ASUKA_GE_ERR_HW_ERR;
            break;
        }
        if (!acked && (st & ASUKA_GE_STATUS_FINISH) && (st & ASUKA_GE_STATUS_BUSY)) {
            acked = 1u;
#ifdef GE2D_HOST_TEST
#ifdef GE_TEST_ACK
            GE_TEST_ACK(mmio);
#endif
#else
            mmio[ASUKA_GE_REG_STATUS >> 2] = ASUKA_GE_STATUS_FINISH;
            asuka_ge2d_mem_barrier();
#endif
        }
        if ((acked || (st & ASUKA_GE_STATUS_FINISH)) && !(st & ASUKA_GE_STATUS_BUSY)) {
            if (st & ASUKA_GE_STATUS_FINISH) mmio[ASUKA_GE_REG_STATUS >> 2] = ASUKA_GE_STATUS_FINISH;
            g_ge2d.poll_exit = acked ? 7u : 1u;
            err = ASUKA_GE_ERR_NONE;
            break;
        }
        elapsed = asuka_ge2d_now_ms() - t0;
        if (elapsed >= ASUKA_GE_TIMEOUT_MS) {
            uint32_t st2 = mmio[ASUKA_GE_REG_STATUS >> 2];
            if ((acked || (st2 & ASUKA_GE_STATUS_FINISH)) && !(st2 & (ASUKA_GE_STATUS_HW_ERR | ASUKA_GE_STATUS_TIMEOUT))) {
                if (st2 & ASUKA_GE_STATUS_BUSY) {
#ifdef GE2D_HOST_TEST
#ifdef GE_TEST_ACK
                    GE_TEST_ACK(mmio);
#endif
#else
                    mmio[ASUKA_GE_REG_STATUS >> 2] = ASUKA_GE_STATUS_FINISH;
                    asuka_ge2d_mem_barrier();
#endif
                    st2 = mmio[ASUKA_GE_REG_STATUS >> 2];
                }
                if (!(st2 & ASUKA_GE_STATUS_BUSY)) {
                    if (st2 & ASUKA_GE_STATUS_FINISH) mmio[ASUKA_GE_REG_STATUS >> 2] = ASUKA_GE_STATUS_FINISH;
                    last_st = st2;
                    g_ge2d.poll_exit = 7u;
                    err = ASUKA_GE_ERR_NONE;
                    break;
                }
            }
            g_ge2d.poll_exit = 5u;
            err = ASUKA_GE_ERR_TIMEOUT;
            break;
        }
    }

    g_ge2d.last_hw_status = last_st;
    g_ge2d.poll_ms = asuka_ge2d_now_ms() - t0;
    if (err == ASUKA_GE_ERR_NONE) {
        if (!(d->ck_en & ASUKA_GE_FL_DST_NO_POST_INV))
            asuka_ge2d_dcache_span((uintptr_t)dst_roi_phys, dst_roi_bytes);
        elapsed = asuka_ge2d_now_ms() - t0;
        if (elapsed > 255u) elapsed = 255u;
        if ((uint8_t)elapsed > g_ge2d.peak_ms) g_ge2d.peak_ms = (uint8_t)elapsed;
        g_ge2d.consec_faults = 0u;
        g_ge2d.last_err = ASUKA_GE_ERR_NONE;
        g_ge2d.done_seq++;
        if (is_fill) g_ge2d.fill_ok++;
        else if (is_scale) g_ge2d.scale_ok++;
        else if (is_blend) g_ge2d.blend_ok++;
        else g_ge2d.blit_ok++;
    } else {
        if (err == ASUKA_GE_ERR_TIMEOUT) {
            g_ge2d.timeout_count++;
            g_ge2d.ownership_paused = 1u;
            asuka_ge2d_quarantine_add(dst_base_phys);
            if (!is_fill) asuka_ge2d_quarantine_add(src_base_phys);
        }
        if (g_ge2d.consec_faults < 255u) g_ge2d.consec_faults++;
        if (g_ge2d.consec_faults >= 2u) g_ge2d.disabled_by_fault = 1u;
        g_ge2d.last_err = err;
        asuka_ge2d_record_first_err(err, (uint8_t)(is_fill ? 30u : (is_scale ? 33u : (is_blend ? 32u : 31u))), asuka_ge2d_now_ms());
    }

    if (err != ASUKA_GE_ERR_TIMEOUT) {
        mmio[ASUKA_GE_REG_CTRL >> 2] = saved_ctrl;
        asuka_ge2d_mem_barrier();
    }

    (void)asuka_ge_mutex_give(ge->lock);
    return err;
}

static __attribute__((unused, noinline)) uint8_t asuka_ge2d_hw_exec_locked(
        uint32_t op, void *dst_ptr, uint32_t dst_stride,
        const void *src_ptr, uint32_t src_stride,
        uint16_t w, uint16_t h, uint32_t color) {
    AsukaGe2dOpDesc d;
    d.op = op;
    d.dst_ptr = dst_ptr; d.dst_stride = dst_stride;
    d.src_ptr = src_ptr; d.src_stride = src_stride;
    d.src_x = 0u; d.src_y = 0u; d.src_w = w; d.src_h = h;
    d.dst_x = 0u; d.dst_y = 0u; d.dst_w = w; d.dst_h = h;
    d.color = color;
    d.src_fmt = ASUKA_GE_FMT_RGB565;
    d.alpha_mode = 0u; d.global_alpha = 255u; d.ck_en = 0u;
    return asuka_ge2d_exec_desc(&d);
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
        g_ge2d.last_w = 480u; g_ge2d.last_h = h;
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
    uint32_t pixels = (uint32_t)w * h;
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

#include "ge2d_sched.h"

#endif /* ASUKA_OS3_GE2D_ACCEL_H */
