/* V12: Direct VE callback + DE VI hardware dual-layer by default (auto-fallback to LVGL on fault). */
#include "projection_guard.h"
#ifndef ASUKA_OS3_DE_DUAL_LAYER_H
#define ASUKA_OS3_DE_DUAL_LAYER_H

#include <stdint.h>
#include "cp_frame_dedup.h"

#define ASUKA_DE_BASE_ADDR       0x18A00000u
#define ASUKA_AICFB_WAIT_VSYNC   0x4620u
#define ASUKA_AICFB_UPD_CK_CFG   0x4629u
#define ASUKA_MPP_PHY_ADDR       1u
#define ASUKA_MPP_FMT_RGB565     14u
#define ASUKA_MPP_FMT_YUV420P    20u
#define ASUKA_MPP_FMT_NV12       21u
#define ASUKA_DE_UI_CK_RGB888    0x000000u

typedef struct {
    uint32_t enable;       /* 0x00 */
    uint32_t layer_id;     /* 0x04: 0 = VI, 1 = UI */
    uint32_t rect_id;      /* 0x08 */
    uint32_t scale_w;      /* 0x0C */
    uint32_t scale_h;      /* 0x10 */
    uint32_t pos_x;        /* 0x14 */
    uint32_t pos_y;        /* 0x18 */
    uint32_t buf_type;     /* 0x1C: 1 = MPP_PHY_ADDR */
    uint32_t phy_addr[3];  /* 0x20..0x28 */
    uint32_t stride[3];    /* 0x2C..0x34 */
    uint32_t size_w;       /* 0x38 */
    uint32_t size_h;       /* 0x3C */
    uint32_t crop_en;      /* 0x40 */
    uint32_t crop_x;       /* 0x44 */
    uint32_t crop_y;       /* 0x48 */
    uint32_t crop_w;       /* 0x4C */
    uint32_t crop_h;       /* 0x50 */
    uint32_t format;       /* 0x54 */
    uint32_t flags;        /* 0x58 */
} AsukaDeLayerData;

_Static_assert(sizeof(AsukaDeLayerData) == 0x5Cu, "AsukaDeLayerData must match stock 1945 0x5C ABI");

typedef struct {
    uint32_t layer_id;
    uint32_t enable;
    uint32_t value;
} AsukaDeCkConfig;

typedef struct {
    uint8_t  vi_active;
    uint8_t  ck_active;
    uint8_t  disabled_by_fault;
    uint8_t  opt_in;           /* V3: 1 = DE VI hardware offload enabled by default (auto-fallback on fault) */
    uint32_t present_ok;
    uint32_t teardown_count;
    uint32_t fallback_count;
    uint32_t last_phy_addr;
    uint16_t last_w;
    uint16_t last_h;
    uint32_t last_fmt;
    uint8_t  consec_faults;
    uint8_t  pp_front;         /* active ping-pong buffer index (0 or 1) */
    uint8_t  pp_ready;         /* 1 when at least one CMA buffer exists */
    uint8_t  pp_alloc_failed;  /* avoid retrying CMA alloc every frame if fragmented */
    uint32_t pp_buf[3];        /* up to 3 x RGB565: CMA + FB_IDLE/CMA + guarded PSRAM */
    uint32_t pp_flips;         /* count of tear-free ping-pong buffer flips */
    volatile uint8_t  direct_en;    /* 1 when direct VE callback writes directly to pp_buf */
    volatile uint8_t  direct_busy;  /* Dekker guard while callback is writing pp_buf */
    volatile uint8_t  direct_hooked;/* 1 when ctx->cb is hooked to asuka_navi_video_cb */
    uint8_t           vi_ui_hidden; /* 1 once LVGL UI has been set to ColorKey black */
    volatile uint32_t direct_seq;   /* incremented by direct VE callback on clean frame */
    uint32_t          direct_shown; /* last direct_seq presented to DE/LVGL */
    uint8_t           pp_free_mask; /* bit0..2: release pp_buf[0..2] via pp_free_frame */
    uint8_t           pp_mode;      /* 0=mailbox, 1=1xCMA, 2=2x ping-pong, 3=3x ring */
    uint32_t          saved_ui_addr;/* saved stock UI_RECT0_ADDR (0x18A000CC) */
} AsukaDeDualState;

__attribute__((used)) AsukaDeDualState g_de_dual = { .opt_in = 1u };

typedef void     (*asuka_de_upd_en_fn)(uint32_t base, int32_t enable);
typedef int32_t  (*asuka_de_vi_valid_fn)(void *de, AsukaDeLayerData *layer);
typedef int32_t  (*asuka_de_vi_cfg_fn)(void *de, AsukaDeLayerData *layer);
typedef void     (*asuka_de_vi_en_fn)(uint32_t base, int32_t enable);
typedef int32_t  (*asuka_aicfb_ioctl_fn)(uint32_t cmd, void *arg);
typedef void     (*asuka_dcache_range_fn)(uint32_t addr, uint32_t size);
typedef uint32_t (*asuka_mpp_phy_alloc_fn)(uint32_t size);
typedef void     (*asuka_mpp_phy_free_fn)(uint32_t phy_addr);
typedef void     (*asuka_navi_cb_fn)(void *unused, const void *src, uint32_t size);
typedef int32_t  (*asuka_reg_navi_cb_fn)(void *ctx, asuka_navi_cb_fn cb);
typedef void     (*asuka_post_ui_evt_fn)(uint32_t evt, int32_t val);

#ifdef ASUKA_OS3_HOST_TEST
#define ASUKA_G_AIC_DE          ((void *)0)
#define ASUKA_G_AICFB_INFO      ((void *)0)
#ifndef ASUKA_G_NAVI_CTX
#define ASUKA_G_NAVI_CTX        ((void *)0)
#endif
#ifndef asuka_mpp_phy_alloc
#define asuka_mpp_phy_alloc(sz) ((void)(sz), 0u)
#define asuka_mpp_phy_free(p)   ((void)(p))
#endif
#define asuka_reg_navi_cb(c,f)  ((void)(c),(void)(f),0)
#define asuka_post_ui_evt(e,v)  ((void)(e),(void)(v))
#else
#define ASUKA_G_AIC_DE          (*(void *volatile *)0x403C9A50u)
#define ASUKA_G_AICFB_INFO      (*(void *volatile *)0x403C9A5Cu)
#define ASUKA_G_NAVI_CTX        (*(void *volatile *)0x404352ECu)
#define asuka_mpp_phy_alloc     ((asuka_mpp_phy_alloc_fn)0x401CFA28u)
#define asuka_mpp_phy_free      ((asuka_mpp_phy_free_fn)0x401CFAF4u)
#define asuka_reg_navi_cb       ((asuka_reg_navi_cb_fn)0x40198566u)
#define asuka_post_ui_evt       ((asuka_post_ui_evt_fn)0x4017302Eu)
#endif
#define ASUKA_STOCK_NAVI_CB     ((asuka_navi_cb_fn)0x4003651Cu)
#define asuka_de_upd_enable     ((asuka_de_upd_en_fn)0x400A9F6Cu)
#define asuka_de_vi_valid       ((asuka_de_vi_valid_fn)0x400A1B86u)
#define asuka_de_vi_config      ((asuka_de_vi_cfg_fn)0x400A1C50u)
#define asuka_de_vi_enable      ((asuka_de_vi_en_fn)0x400AA1A0u)
#define asuka_aicfb_ioctl       ((asuka_aicfb_ioctl_fn)0x400A2610u)
#define asuka_dcache_clean      ((asuka_dcache_range_fn)0x400AB1DAu)

static __attribute__((unused)) int asuka_de_set_ui_ck(int enable, uint32_t rgb888) {
    if (!ASUKA_G_AICFB_INFO) return -1;
    AsukaDeCkConfig ck;
    ck.layer_id = 1u;
    ck.enable   = enable ? 1u : 0u;
    ck.value    = rgb888 & 0x00FFFFFFu;
    int32_t rc = asuka_aicfb_ioctl(ASUKA_AICFB_UPD_CK_CFG, &ck);
    if (rc == 0) g_de_dual.ck_active = enable ? 1u : 0u;
    return (int)rc;
}

#include "pp_memory.h"
#ifdef ASUKA_OS3_GE2D_ACCEL_H
/* 1945 mailbox 0x403270BC is 28 mod 32 and owned by the decoder.
 * DMA only reads our aligned, immutable snapshot. */
static uint32_t *ge_cp_stage;
static uint8_t ge_cp_no_mem;
static unsigned ge_live_skip,ge_live_attempt,ge_live_base,ge_live_max;
static inline int ge_cp_gui_path(void) {
    return asuka_ge2d_stage3_ready() && g_ge2d.s3_en_cp_copy;
}
static uint32_t *ge_cp_acquire(void) {
    if (ge_cp_no_mem) return 0;
    if (!ge_cp_stage) {
#ifdef GE_CP_TEST_ALLOC
        ge_cp_stage = GE_CP_TEST_ALLOC();
#else
        ge_cp_stage = (uint32_t *)(uintptr_t)asuka_mpp_phy_alloc(480u*272u*2u);
#endif
    }
    if (((uintptr_t)ge_cp_stage & 31u) || !asuka_ge2d_buf_ok(ge_cp_stage,480u*272u*2u)
        || asuka_ge2d_is_quarantined((uint32_t)(uintptr_t)ge_cp_stage)) return 0;
    return ge_cp_stage;
}
#endif

static void asuka_de_pp_release(void) {
#ifdef ASUKA_OS3_GE2D_ACCEL_H
    if (ge_cp_stage && !asuka_ge2d_is_quarantined((uint32_t)(uintptr_t)ge_cp_stage))
        asuka_mpp_phy_free((uint32_t)(uintptr_t)ge_cp_stage);
    ge_cp_stage = 0;
    ge_cp_no_mem = 0;
#endif
    for (int i = 0; i < 3; i++) {
        if (g_de_dual.pp_buf[i] && (g_de_dual.pp_free_mask & (1u << i))) {
#ifdef ASUKA_OS3_GE2D_ACCEL_H
            if (!asuka_ge2d_is_quarantined(g_de_dual.pp_buf[i]))
#endif
            pp_free_frame(g_de_dual.pp_buf[i]);
        }
        g_de_dual.pp_buf[i] = 0u;
    }
#ifdef PP_TRACE
    pp_fb_idle_defer = 0u;
#endif
    g_de_dual.pp_free_mask = 0u;
    g_de_dual.pp_mode = 0u;
    g_de_dual.pp_ready = 0u;
    g_de_dual.pp_front = 0u;
    g_de_dual.pp_alloc_failed = 0u;
}

/* RV32A word, shared between decoder and GUI. A READY frame stays pinned until
 * GUI has presented it and the DE has latched the new address. */
enum { DE_CLOSED, DE_IDLE, DE_WRITING, DE_READY };
static uint32_t de_owner;
#ifndef ASUKA_OS3_HOST_TEST
static uint32_t de_rate_word;
#endif
#ifndef OS38_PIXELS
#define OS38_PIXELS(x) ((uint32_t *)(uintptr_t)(x))
#endif
static uint8_t de_retiring, de_sync_pending;
static volatile uint32_t cp_cb_total, cp_cb_copy_max_ms, cp_ready_tick;
static uint32_t cp_wake_max_ms, cp_sync_max_ms, cp_fast_flips;
static volatile uint32_t cp_ge_ok, cp_ge_fb_count, cp_ge_fb_reason, cp_ge_src_addr, cp_ge_max_ms;
static uint32_t cp_backend_max_ms, cp_cockpit_max_ms, cp_sleep_max_ms;
static volatile uint8_t pp_disp_slot, pp_pending_slot;
static inline unsigned de_state(void){return __atomic_load_n(&de_owner,__ATOMIC_ACQUIRE);}
static inline void de_set(unsigned state){__atomic_store_n(&de_owner,state,__ATOMIC_RELEASE);}
static int asuka_de_sync(void){
    if(!de_sync_pending) return 1;
#ifdef ASUKA_OS3_HOST_TEST
#ifdef OS38_WAIT
    if(OS38_WAIT()!=0) return 0;
#endif
#else
    /* Stock 1945 wait: 100 tick timeout. Keep buffers pinned on failure. */
    if(!ASUKA_G_AIC_DE || ((int (*)(void))0x400A12B8u)()!=0) return 0;
#endif
    de_sync_pending=0;
    return 1;
}
static int asuka_de_stop_vi(void) {
    int had_de = g_de_dual.vi_active || g_de_dual.ck_active;
    if (had_de) {
        void *de = ASUKA_G_AIC_DE;
        if (!de || *(volatile uint32_t *)de!=ASUKA_DE_BASE_ADDR || !g_de_dual.saved_ui_addr) return 0;
        if (de) {
            uint32_t base = *(volatile uint32_t *)de;
            if (base == ASUKA_DE_BASE_ADDR) {
                asuka_de_upd_enable(base, 0);
                if (g_de_dual.saved_ui_addr >= 0x40000000u && g_de_dual.saved_ui_addr < 0x42000000u) {
                    *(volatile uint32_t *)(uintptr_t)(base + 0xCCu) = g_de_dual.saved_ui_addr;
                }
                asuka_de_upd_enable(base, 1);
            }
        }
        de_sync_pending=1;
        if(!asuka_de_sync()) return 0;
        g_de_dual.saved_ui_addr = 0u;
        g_de_dual.vi_active = 0u;
        g_de_dual.ck_active = 0u;
        g_de_dual.vi_ui_hidden = 0u;
        g_de_dual.last_phy_addr = 0u;
        g_de_dual.last_w = 0u;
        g_de_dual.last_h = 0u;
        g_de_dual.teardown_count++;
    }
    return 1;
}
static int asuka_de_pp_ensure(uint32_t bytes) {
    if (g_de_dual.pp_ready) return 1;
    if (g_de_dual.pp_alloc_failed) return 0;
#ifdef ASUKA_OS3_GE2D_SCHED_H
    asuka_ge2d_sched_preempt(ASUKA_GE_PREEMPT_CARPLAY);
#endif
    uint32_t b0 = pp_frame(bytes,0);
    int b0_ok = (b0 >= 0x40000000u && b0 <= 0x42000000u - bytes);
    if (!b0_ok) {
        if (b0) pp_free_frame(b0);
        g_de_dual.pp_mode = 0u;
        g_de_dual.pp_alloc_failed = 1u;
        return 0;
    }
    uint32_t b1 = pp_frame(bytes,b0);
    int b1_ok = (b1 != b0 && b1 >= 0x40000000u && b1 <= 0x42000000u - bytes);
    if (b1_ok) {
        /* Tier 1: 2x RGB565 ping-pong (CMA + FB_IDLE or CMA/PSRAM) */
        g_de_dual.pp_buf[0] = b0;
        g_de_dual.pp_buf[1] = b1;
        g_de_dual.pp_buf[2] = 0u;
        g_de_dual.pp_free_mask = 3u;
        g_de_dual.pp_mode = 2u;
        g_de_dual.pp_ready = 1u;
        g_de_dual.pp_front = 0u;
        pp_disp_slot = 0u;
        pp_pending_slot = 0u;
#if defined(PP_TRACE) && defined(ASUKA_OS3_GE2D_ACCEL_H)
        /* V62 Tier 0: When GE2D is requested and FB_IDLE saved 255 KiB system heap,
         * try allocating slot 2 in guarded PSRAM for a lock-free 3-slot ring buffer. */
        if (ge_requested && pp_fb_idle) {
            uint32_t b2 = pp_frame(bytes, b0);
            if (b2 && b2 != b0 && b2 != b1 && b2 >= 0x40000000u && b2 <= 0x42000000u - bytes) {
                g_de_dual.pp_buf[2] = b2;
                g_de_dual.pp_free_mask = 7u;
                g_de_dual.pp_mode = 3u;
            } else if (b2 && b2 != b0 && b2 != b1) {
                pp_free_frame(b2);
            }
        }
#endif
        return 1;
    }
    if (b1 && b1 != b0) pp_free_frame(b1);
    /* Tier 2: 1x CMA single-buffer fallback (261 KB) */
    g_de_dual.pp_buf[0] = b0;
    g_de_dual.pp_buf[1] = b0;
    g_de_dual.pp_free_mask = 1u;
    g_de_dual.pp_mode = 1u;
    g_de_dual.pp_ready = 1u;
    g_de_dual.pp_front = 0u;
    return 1;
}

/* GUI only. Upgrade in place without freeing the current LVGL image.
 * Retry at bounded intervals after decoder and image-cache turnover. */
static __attribute__((unused)) int asuka_de_pp_upgrade_fb_idle(void){
    if(g_de_dual.pp_mode!=1u || de_retiring || de_state()!=DE_CLOSED ||
       g_de_dual.vi_active || de_sync_pending || g_de_dual.direct_hooked) return 0;
    const uint32_t bytes=480u*272u*2u;
    uint32_t b0=g_de_dual.pp_buf[0];
    uint32_t b1=pp_frame(bytes,b0);
    if(!b1 || b1==b0) return 0;
    if(b1<0x40000000u || b1>0x42000000u-bytes){ pp_free_frame(b1); return 0; }
    g_de_dual.pp_buf[1]=b1;
    g_de_dual.pp_free_mask=3u;
    g_de_dual.pp_mode=2u;
    pp_disp_slot=0u;
    pp_pending_slot=0u;
#if defined(PP_TRACE) && defined(ASUKA_OS3_GE2D_ACCEL_H)
    if(ge_requested && pp_fb_idle){
        uint32_t b2=pp_frame(bytes,b0);
        if(b2 && b2!=b0 && b2!=b1 && b2>=0x40000000u && b2<=0x42000000u-bytes){
            g_de_dual.pp_buf[2]=b2;
            g_de_dual.pp_free_mask=7u;
            g_de_dual.pp_mode=3u;
        }else if(b2 && b2!=b0 && b2!=b1){
            pp_free_frame(b2);
        }
    }
#endif
    return 1;
}
static uint32_t pp_retry_ms;
static unsigned pp_retries;
#ifdef PP_TRACE
static uint32_t pp_probe_ms;
#endif
static void pp_retry_start(uint32_t now){pp_retry_ms=now;pp_retries=0;
#ifdef PP_TRACE
    pp_probe_ms=now;
#endif
}
static int pp_upgrade(uint32_t now){
    if(g_de_dual.pp_mode>=2 || de_retiring || de_state()!=DE_CLOSED ||
       g_de_dual.vi_active || de_sync_pending || g_de_dual.direct_hooked ||
       pp_retries>=6) return 0;
    if(now-pp_retry_ms < (250u << pp_retries)){
#ifdef PP_TRACE
        /* Page 236 showed 311468 free but only 181924 contiguous. Check
           for coalescing without touching either allocator on a known miss. */
        if(g_de_dual.pp_ready || now-pp_probe_ms<100u) return 0;
        pp_probe_ms=now;
        unsigned q[4]={0};
        if(!pp_info(1,q) || q[2]<=262144u || q[3]<262144u) return 0;
#else
        return 0;
#endif
    }
    ++pp_retries;
    pp_retry_ms=now;
    const uint32_t bytes=480u*272u*2u;
    if(!g_de_dual.pp_ready){
        g_de_dual.pp_alloc_failed=0;
        if(!asuka_de_pp_ensure(bytes)) return 0;
        cp_reset(); /* old frame still belongs to the mailbox */
    }else{
        uint32_t p=pp_frame(bytes,g_de_dual.pp_buf[0]);
        if(!p || p==g_de_dual.pp_buf[0]) return 0;
        if(p<0x40000000u || p>0x42000000u-bytes){pp_free_frame(p);return 0;}
        g_de_dual.pp_buf[1]=p;
        g_de_dual.pp_free_mask=3;
        g_de_dual.pp_mode=2;
    }
    return 1;
}

static __attribute__((used, noinline)) void asuka_navi_video_cb(void *unused, const void *src, uint32_t size) {
    (void)unused;
    if(!src || size!=0x3FC00u) return;
    __atomic_fetch_add(&cp_cb_total,1u,__ATOMIC_RELAXED);
    uint32_t expected=DE_IDLE;
    if(!__atomic_compare_exchange_n(&de_owner,&expected,DE_WRITING,0,__ATOMIC_ACQUIRE,__ATOMIC_RELAXED)){cp_event(&cp_busy_n);return;}
    g_de_dual.direct_busy=1;
    uint32_t cb_t0=CP_TICK();
    uint8_t back;
    if(g_de_dual.pp_mode==3u){
        uint8_t disp=__atomic_load_n(&pp_disp_slot,__ATOMIC_ACQUIRE);
        uint8_t pend=__atomic_load_n(&pp_pending_slot,__ATOMIC_ACQUIRE);
        back=0xFFu;
        for(uint8_t i=0u;i<3u;i++){
            if(i==disp || i==pend) continue;
#ifdef ASUKA_OS3_GE2D_ACCEL_H
            if(asuka_ge2d_is_quarantined(g_de_dual.pp_buf[i])) continue;
#endif
            back=i;
#if defined(PP_TRACE) && defined(ASUKA_OS3_GE2D_ACCEL_H)
            /* Prefer owned slot 2 over the borrowed display buffer. */
            if(i==1u && pp_fb_idle && disp==0u && pend==0u && asuka_ge2d_stage3_ready()
               && !asuka_ge2d_is_quarantined(g_de_dual.pp_buf[2])) back=2u;
#endif
            break;
        }
        if(back==0xFFu){
            cp_event(&cp_busy_n);
            g_de_dual.direct_busy=0;
            de_set(DE_IDLE);
            return;
        }
    }else{
        back=g_de_dual.pp_front^1u;
    }
    uint32_t dst=g_de_dual.pp_buf[back];
    const uint32_t *old=cp_valid?OS38_PIXELS(g_de_dual.pp_buf[g_de_dual.pp_front]):0;
    if(!cp_ge_src_addr) cp_ge_src_addr=(uint32_t)(uintptr_t)src;
    int ok=0, used_ge=0, skip_cpu=0;
#ifdef ASUKA_OS3_GE2D_ACCEL_H
    if(asuka_ge2d_stage3_ready() && g_ge2d.s3_en_cp_copy){
        uint32_t fb_reason=0u;
#ifdef PP_TRACE
        if(pp_fb_idle && dst==pp_fb_idle) fb_reason=8u;
        else if(pp_sys_raw && g_ge2d.stage2.psram_probe_status!=1u) fb_reason=4u;
        else
#endif
        if(((uintptr_t)src & 31u)!=0u) fb_reason=2u;
        else if((dst & 31u)!=0u) fb_reason=3u;
        else if(!asuka_ge2d_buf_ok(src,size) || !asuka_ge2d_buf_ok((void *)(uintptr_t)dst,size)) fb_reason=7u;
        else if(asuka_ge2d_is_quarantined(dst) || asuka_ge2d_is_quarantined((uint32_t)(uintptr_t)src)) fb_reason=5u;

        if(!fb_reason){
            const uint32_t *s32=(const uint32_t *)src;
            uint32_t words=size>>2;
            int is_dup = cp_frame_is_dup_fast(s32, old, words);
            if(old && !cp_confirm && cp_band(s32,old)){
                /* Hold one new black band, like the CPU path. No DMA on rejection. */
                cp_confirm=1u; cp_count(&cp_stats.stripes); cp_lat_record_drop(&g_cp_lat, CP_DROP_BAND); skip_cpu=1;
            }else if(is_dup){
                cp_confirm=0u; cp_count(&cp_stats.duplicate); cp_lat_record_drop(&g_cp_lat, CP_DROP_DUP);
                skip_cpu=1;
            }else{
                uint32_t ge_t0=CP_TICK();
                g_ge2d.last_op=ASUKA_GE_OP_BITBLT;
                g_ge2d.last_dst=dst;
                g_ge2d.last_w=480u; g_ge2d.last_h=272u;
                uint8_t rc=asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_BITBLT,(void *)(uintptr_t)dst,960u,src,960u,480u,272u,0u);
                uint32_t ge_dt=CP_TICK()-ge_t0;
                if(rc==ASUKA_GE_ERR_NONE){
                    if(ge_dt>cp_ge_max_ms) cp_ge_max_ms=ge_dt>65535u?65535u:ge_dt;
                    cp_max(&cp_stats.copy_ms,ge_dt);
                    cp_confirm=0u;
                    __atomic_fetch_add(&cp_ge_ok,1u,__ATOMIC_RELAXED);
                    g_ge2d.s3_carplay_blits++;
                    ok=1; used_ge=1; skip_cpu=1;
                }else if(rc==ASUKA_GE_ERR_TIMEOUT || (rc==ASUKA_GE_ERR_QUARANTINE && asuka_ge2d_is_quarantined(dst))){
                    fb_reason=5u;
                    g_ge2d.disabled_by_fault=1u;
                    g_ge2d.fallback_count++;
                    skip_cpu=1;
                }else{
                    fb_reason=6u;
                    g_ge2d.fallback_count++;
                }
            }
        }
        if(fb_reason){
            __atomic_fetch_add(&cp_ge_fb_count,1u,__ATOMIC_RELAXED);
            if(!cp_ge_fb_reason) cp_ge_fb_reason=fb_reason;
        }
    }else if(ge_requested){
        __atomic_fetch_add(&cp_ge_fb_count,1u,__ATOMIC_RELAXED);
        if(!cp_ge_fb_reason) cp_ge_fb_reason=1u;
    }
    if(!skip_cpu && !asuka_ge2d_is_quarantined(dst))
#else
    if(!skip_cpu)
#endif
    ok=cp_copy_direct(OS38_PIXELS(dst),(const uint32_t *)src,old,size>>2);
    if(ok){
#ifndef ASUKA_OS3_HOST_TEST
        if(!used_ge) asuka_dcache_clean(dst,size);
#endif
        cp_valid=1;
        g_de_dual.pp_front=back;
        g_de_dual.pp_flips++;
        g_de_dual.direct_seq++;
    }
    uint32_t cb_dt=CP_TICK()-cb_t0;
    if(cb_dt>cp_cb_copy_max_ms) cp_cb_copy_max_ms=cb_dt>65535u?65535u:cb_dt;
#ifndef ASUKA_OS3_HOST_TEST
    /* DIRTY remains a link heartbeat. Only DE_READY permits a direct present. */
    __atomic_store_n(&de_rate_word,decode_rate_card((const uint16_t *)src),__ATOMIC_RELEASE);
    N3_NAVI_FRAME_TS_MS=N3_RT_TICK_MS;
    N3_NAVI_FRAME_DIRTY=1;
#endif
    if(ok) cp_ready_tick=CP_TICK();
    g_de_dual.direct_busy=0;
    de_set(ok?DE_READY:DE_IDLE);
    asuka_post_ui_evt(0x01883101u,1);
}

static __attribute__((unused)) void asuka_de_direct_arm(void){
#ifdef ASUKA_OS3_GE2D_ACCEL_H
    /* Keep the stock producer while manually enabled. Direct CPU callbacks
     * would bypass the GUI executor from the second frame onward. */
#ifndef V59_CP_ONLY
    if (ge_cp_gui_path()) return;
#else
    /* Prefer the decoder callback once DE can present. No stage needed there. */
    if(ge_cp_stage && !asuka_ge2d_is_quarantined((uint32_t)(uintptr_t)ge_cp_stage)){
        asuka_mpp_phy_free((uint32_t)(uintptr_t)ge_cp_stage);
        ge_cp_stage=0;
    }
#endif
#endif
    void *ctx=ASUKA_G_NAVI_CTX;
    if(!ctx || de_retiring || g_de_dual.direct_hooked || !g_de_dual.pp_ready || g_de_dual.pp_mode < 2u) return;
    if(asuka_reg_navi_cb(ctx,asuka_navi_video_cb)==0){
        pp_disp_slot=g_de_dual.pp_front;
        pp_pending_slot=g_de_dual.pp_front;
        g_de_dual.direct_hooked=g_de_dual.direct_en=1;
        de_set(DE_IDLE);
    }
}

static int asuka_de_retire(void){
    de_retiring=1;
    if(g_de_dual.direct_hooked){
        void *ctx=ASUKA_G_NAVI_CTX;
        if(ctx && asuka_reg_navi_cb(ctx,ASUKA_STOCK_NAVI_CB)!=0) return 0;
        g_de_dual.direct_hooked=0;
    }
    /* Never spin on a preempted decoder. A later GUI tick retries reclamation. */
    uint32_t state=de_state();
    if(state==DE_WRITING || !__atomic_compare_exchange_n(&de_owner,&state,DE_CLOSED,0,__ATOMIC_ACQ_REL,__ATOMIC_RELAXED)) return 0;
    if(!asuka_de_stop_vi() || !asuka_de_sync()) return 0;
#ifndef ASUKA_OS3_HOST_TEST
    __atomic_store_n(&de_rate_word,0,__ATOMIC_RELEASE);
#endif
    g_de_dual.direct_en=0;
    g_de_dual.direct_seq=g_de_dual.direct_shown=0;
    /* GUI only, after producer and scanout fences, before ANY slot is freed. */
#ifdef N3_NAVI_FRAME_BUF
    if (g_carwithin_dsc.data != (const void *)N3_NAVI_FRAME_BUF) {
        g_carwithin_dsc.data = (const void *)N3_NAVI_FRAME_BUF;
        lv_image_cache_drop(&g_carwithin_dsc);
    }
#endif
    asuka_de_pp_release();
    cp_reset();
    de_retiring=0;
    return 1;
}
static __attribute__((used,noinline)) void asuka_de_dual_teardown(void){
    (void)asuka_de_retire();
}

static int asuka_de_vi_present_rgb565_ex(uint32_t phy_addr, uint16_t w, uint16_t h, int enable_ui_ck, int skip_cache_clean) {
    if (de_retiring || g_de_dual.pp_mode<2u || g_de_dual.pp_mode>3u || !g_de_dual.opt_in) {
        g_de_dual.fallback_count++;
        return -1;
    }
    void *de = ASUKA_G_AIC_DE;
    uint32_t base;
    uint16_t stride = (uint16_t)(w * 2u);
    if (g_de_dual.disabled_by_fault || !de ||
        phy_addr < 0x40000000u || phy_addr >= 0x42000000u ||
        w == 0u || h == 0u || w > 480u || h > 272u ||
        (base = *(volatile uint32_t *)de) != ASUKA_DE_BASE_ADDR) {
        g_de_dual.fallback_count++;
        return -1;
    }

    if (!skip_cache_clean) {
        asuka_dcache_clean(phy_addr, (uint32_t)stride * (uint32_t)h);
    }

    /* Fast path: same buffer already scanned out by DE UI_RECT0_ADDR (0x18A000CC) */
    if (g_de_dual.vi_active &&
        g_de_dual.last_phy_addr == phy_addr &&
        g_de_dual.last_w == w &&
        g_de_dual.last_h == h &&
        g_de_dual.last_fmt == ASUKA_MPP_FMT_RGB565 &&
        *(volatile uint32_t *)(uintptr_t)(base + 0xCCu) == phy_addr) {
        g_de_dual.present_ok++;
        return 0;
    }

    /* Direct UI-plane flip on the 100%-proven 480x272 RGB565 UI layer (0x18A000CC):
       ZERO VI layer dependency, ZERO ColorKey dependency, ZERO LVGL 40ms redraw! */
    if (g_de_dual.saved_ui_addr == 0u) {
        uint32_t cur = *(volatile uint32_t *)(uintptr_t)(base + 0xCCu);
        if (cur >= 0x40000000u && cur < 0x42000000u && cur!=g_de_dual.pp_buf[0] && cur!=g_de_dual.pp_buf[1] && cur!=g_de_dual.pp_buf[2]) {
            g_de_dual.saved_ui_addr = cur;
        }
    }

    if(!g_de_dual.saved_ui_addr) { g_de_dual.fallback_count++; return -1; }
    asuka_de_upd_enable(base, 0);
    *(volatile uint32_t *)(uintptr_t)(base + 0xCCu) = phy_addr;
    asuka_de_upd_enable(base, 1);

    de_sync_pending=1;
    g_de_dual.vi_active = 1u;
    if (enable_ui_ck) g_de_dual.ck_active = 1u;
    g_de_dual.consec_faults = 0u;
    g_de_dual.present_ok++;
    g_de_dual.last_phy_addr = phy_addr;
    g_de_dual.last_w        = w;
    g_de_dual.last_h        = h;
    g_de_dual.last_fmt      = ASUKA_MPP_FMT_RGB565;
    return 0;
}

static int asuka_de_vi_present_rgb565(uint32_t phy_addr, uint16_t w, uint16_t h, int enable_ui_ck) {
    return asuka_de_vi_present_rgb565_ex(phy_addr, w, h, enable_ui_ck, 0);
}

#ifdef ASUKA_OS3_GE2D_ACCEL_H
/* Stage 3: GE2D-accelerated CarPlay 480x272 RGB565 snapshot copy.
 * Preserves projection_guard.h verbatim (duplicate skip, stripe/band guard, source-tap & TS race).
 * Never flips or overwrites a quarantined dst buffer on timeout; falls back to CPU cp_copy otherwise. */
static __attribute__((unused, noinline)) int asuka_de_cp_copy_ge2d(
        uint32_t *dst, const volatile uint32_t *src, const uint32_t *old,
        uint32_t count, uint32_t stamp) {
    if (count != 480u * 272u / 2u) return 0;
    if (asuka_ge2d_is_quarantined((uint32_t)(uintptr_t)dst)) return 0;
    if (!asuka_ge2d_stage3_ready() || !g_ge2d.s3_en_cp_copy) {
        return cp_copy(dst, src, old, count, stamp);
    }
    uint32_t start = CP_TICK();
    unsigned i = 0u;
    if (old && src[count - 1u] == old[count - 1u] && src[count / 2u] == old[count / 2u]) {
        while (i < count && src[i] == old[i]) ++i;
    }
    if (i == count) { cp_confirm = 0u; cp_count(&cp_stats.duplicate); return 0; }

    const void *dma_src = (const void *)(uintptr_t)src;
    if ((uintptr_t)src & 31u) {
        uint32_t *stage = ge_cp_acquire();
        if (!stage || stage == dst || stage == old) {
            g_ge2d.fallback_count++;
            ge_cp_no_mem = 1u;
            g_ge2d.last_err = ge_cp_stage ? ASUKA_GE_ERR_ALIGN : ASUKA_GE_ERR_BUSY;
            asuka_ge2d_record_first_err(g_ge2d.last_err,32u,CP_TICK());
            return cp_copy(dst,src,old,count,stamp);
        }
        for (i=0; i<count; ++i) stage[i]=src[i];
        if (CP_TS()!=stamp || CP_DIRTY()) goto ge_race;
        dma_src = stage;
    }
    g_ge2d.last_op=ASUKA_GE_OP_BITBLT;
    g_ge2d.last_dst=(uint32_t)(uintptr_t)dst;
    g_ge2d.last_w=480u; g_ge2d.last_h=272u;
    uint8_t rc = asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_BITBLT, dst, 960u,
                                           dma_src, 960u, 480u, 272u, 0u);
    if (rc == ASUKA_GE_ERR_TIMEOUT ||
        (rc == ASUKA_GE_ERR_QUARANTINE && asuka_ge2d_is_quarantined((uint32_t)(uintptr_t)dst))) {
        /* In-flight dst buffer quarantined: keep previous front frame untouched. */
        return 0;
    }
    if (rc != ASUKA_GE_ERR_NONE) {
        g_ge2d.fallback_count++;
        /* Safe CPU fallback (including when only src mailbox was quarantined for GE2D). */
        return cp_copy(dst, src, old, count, stamp);
    }
    cp_max(&cp_stats.copy_ms, CP_TICK() - start);
#ifdef CP_TEST_AFTER_COPY
    CP_TEST_AFTER_COPY();
#endif
    int suspect = old && !cp_confirm && cp_band(dst, old);
    for (i = 0u; i < count; i += 1920u) {
        if (src[i] != dst[i] || src[i + 120u] != dst[i + 120u]) goto ge_race;
    }
    if (src[count - 1u] != dst[count - 1u] || CP_TS() != stamp || CP_DIRTY()) goto ge_race;
    if (suspect) { cp_confirm = 1u; cp_count(&cp_stats.stripes); return 0; }
    cp_confirm = 0u;
    g_ge2d.s3_carplay_blits++;
    return 1;
ge_race:
    cp_count(&cp_stats.races);
    return 0;
}
#endif

static __attribute__((used, noinline)) uint32_t asuka_de_pp_snapshot(uint32_t src_phy, uint16_t w, uint16_t h) {
    if(w!=480u || h!=272u || de_retiring || de_state()!=DE_CLOSED || !asuka_de_sync()) return 0;
    uint32_t stamp=CP_TS();
    uint32_t bytes = (uint32_t)w * (uint32_t)h * 2u;
    if (asuka_de_pp_ensure(bytes)) {
        int single = (g_de_dual.pp_mode == 1u);
        uint8_t back = single ? 0u : (uint8_t)(g_de_dual.pp_front ^ 1u);
        uint32_t dst_phy = g_de_dual.pp_buf[back];
#ifdef ASUKA_OS3_GE2D_ACCEL_H
        if (asuka_ge2d_is_quarantined(dst_phy)) {
            /* Replace quarantined back slot with a fresh CMA buffer without freeing the quarantined address. */
            uint32_t fresh = asuka_mpp_phy_alloc(bytes);
            if (fresh && fresh != src_phy && fresh != g_de_dual.pp_buf[g_de_dual.pp_front] &&
                fresh != g_de_dual.last_phy_addr && fresh >= 0x40000000u && fresh <= 0x42000000u - bytes &&
                !asuka_ge2d_is_quarantined(fresh)) {
                g_de_dual.pp_buf[back] = fresh;
                g_de_dual.pp_free_mask |= (uint8_t)(1u << back);
                dst_phy = fresh;
            } else {
                if (fresh && !asuka_ge2d_is_quarantined(fresh)) asuka_mpp_phy_free(fresh);
                cp_count(&cp_stats.no_mem);
                return 0;
            }
        }
#endif
        if(dst_phy==src_phy || dst_phy==g_de_dual.last_phy_addr) return 0;
        const uint32_t *old=(cp_valid && !single)?OS38_PIXELS(g_de_dual.pp_buf[g_de_dual.pp_front]):0;
#ifdef ASUKA_OS3_GE2D_ACCEL_H
#ifdef V59_CP_ONLY
        /* One bounded GUI trial per session after a valid front exists.
         * No DMA on system heap, stock mailbox, displayed or single buffers. */
        int use_ge=0;
        if(ge_cp_gui_path() && !ge_live_attempt && old && !single){
            unsigned q[4]={0};
            if(pp_sys_raw || dst_phy==pp_fb_idle) ge_live_skip=1;
            else if(src_phy!=0x403270bcu || (dst_phy&31u)) ge_live_skip=2;
            else if(!pp_info(1,q) || q[3]<262144u || q[2]<393280u)ge_live_skip=3;
            else use_ge=1;
            ge_live_attempt=1;
        }
        if(!use_ge){
            if(!cp_copy(OS38_PIXELS(dst_phy),(const volatile uint32_t *)OS38_PIXELS(src_phy),old,bytes>>2,stamp))return 0;
        }else{
            unsigned t=CP_TICK();
            int ok=asuka_de_cp_copy_ge2d(OS38_PIXELS(dst_phy),(const volatile uint32_t *)OS38_PIXELS(src_phy),old,bytes>>2,stamp);
            ge_live_max=CP_TICK()-t;
            if(ge_cp_stage && !asuka_ge2d_is_quarantined((uint32_t)(uintptr_t)ge_cp_stage)){
                asuka_mpp_phy_free((uint32_t)(uintptr_t)ge_cp_stage);ge_cp_stage=0;
            }
            if(!ok)return 0;
        }
#else
        if(!asuka_de_cp_copy_ge2d((uint32_t *)(uintptr_t)dst_phy,(const volatile uint32_t *)(uintptr_t)src_phy,old,bytes>>2,stamp)) return 0;
#endif
#else
        if(!cp_copy((uint32_t *)(uintptr_t)dst_phy,(const volatile uint32_t *)(uintptr_t)src_phy,old,bytes>>2,stamp)) return 0;
#endif
        cp_valid=1;
        cp_last_commit=CP_TICK();
        g_de_dual.pp_front = back;
        g_de_dual.pp_flips++;
        return dst_phy;
    }
    cp_count(&cp_stats.no_mem);
    return 0;
}

/* Opt-in DE VI hardware present using the same 2xCMA ping-pong snapshot. */
static __attribute__((unused,noinline)) int asuka_de_vi_present_pingpong(uint32_t src_phy, uint16_t w, uint16_t h) {
    if (!g_de_dual.opt_in || g_de_dual.disabled_by_fault) {
        g_de_dual.fallback_count++;
        return -1;
    }
    uint32_t snap = asuka_de_pp_snapshot(src_phy, w, h);
    if(!snap) return -2;
    return asuka_de_vi_present_rgb565(snap, w, h, 1);
}

#endif /* ASUKA_OS3_DE_DUAL_LAYER_H */
