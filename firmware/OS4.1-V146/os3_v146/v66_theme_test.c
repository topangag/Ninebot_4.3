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
static unsigned allocated,low_sys,fail_alloc,corrupt,preempt,starts,lock_fail;
static uintptr_t test_allocate(unsigned n){
    assert(n<=261216 && !allocated);
    if(fail_alloc)return 0;
    allocated=1;
    return 0x40500004u;
}
static void release(uintptr_t p){assert(allocated && p==0x40500004u);allocated=0;}
#define PP_MALLOC(n) test_allocate(n)
#define PP_FREE(p) release(p)
static int fake_pp_query(int k, uint32_t *q) {
    (void)k;
    q[0] = 1572864u; q[1] = 0u; q[2]=low_sys?400000u:(allocated?600000u:900000u);q[3]=400000u;
    return 0;
}
#define PP_QUERY(k, q) fake_pp_query(k, q)

static uint32_t fake_mmio[0x240u >> 2];
static uint32_t fake_now_ms = 100u;
static int fake_hw_err = 0;
static int fake_timeout = 0;
static const void *fake_ge_ptr;
static void *phys_to_host(uint32_t p){return (void *)(uintptr_t)p;}
__declspec(dllimport) void * __stdcall VirtualAlloc(void *,size_t,unsigned long,unsigned long);
#define OS38_PIXELS(x) ((uint32_t *)phys_to_host((uint32_t)(x)))
#define CP_TICK() fake_now_ms
#define CP_TS() 0u
#define CP_DIRTY() 0u

static inline volatile uint32_t *asuka_ge2d_mmio_base(void) { return fake_mmio; }
static inline uint32_t asuka_ge2d_now_ms(void) {
    if (fake_timeout) fake_now_ms += 5u;
    return fake_now_ms;
}
static inline int32_t asuka_ge_mutex_take(void *m, uint32_t t) { (void)m; (void)t; return lock_fail; }
static inline int32_t asuka_ge_mutex_give(void *m) { (void)m; return 0; }
static inline void asuka_ge_dcache_clean_inv(void *a, int32_t sz) { (void)a; (void)sz; }
static inline int32_t asuka_ge_clk_is_enabled(uint32_t id) { (void)id; return 1; }
static inline const void *asuka_ge2d_stock_ge_raw(void) { return fake_ge_ptr; }
#define asuka_ge2d_stock_ge_ptr() ((const AsukaGeData *)asuka_ge2d_stock_ge_raw())

static void fake_ge_on_start(volatile uint32_t *mmio) {
    ++starts;fake_now_ms += 2u;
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
    if(corrupt==1)dst[0]^=1;
    if(corrupt==2)dst[h*dst_stride]^=1;
    if(preempt)preempt=2;
    mmio[0x004u >> 2] = 1u;
}
#define asuka_ge2d_on_start_hook(mmio) fake_ge_on_start(mmio)

#include "ge2d_accel.h"
#include "de_dual_layer.h"


typedef int lv_obj_t;
typedef struct {uint32_t header0;uint16_t w,h,stride,reserved;uint32_t data_size;const void *data,*extra;} LvImgDsc;
static LvImgDsc frame;
static const void *bound;
static unsigned live,reject,low,decode_fail;
#define VE_TEST 1
#define V66_THEME_GE 1
#define VE_TIME() fake_now_ms
#define test_scanout (preempt==2?0u:1u)
static void lv_image_set_src(int *obj,const void *p){assert(obj);if(!reject)bound=p;}
#define lv_image_get_src(obj) bound
#define lv_image_cache_drop(p) ((void)0)
static int open_mock(void *,const char *,const uint32_t *);
static void close_mock(void *);
#define ve_open open_mock
#define ve_close close_mock
static int query(uint32_t *q){q[0]=1572864u;q[2]=800000;q[3]=low?4000:650000;return 0;}
#define ve_cma_query(q) query(q)
#include "ve_surface.h"
static int open_mock(void *p,const char *n,const uint32_t *args){
    if(decode_fail)return 0;
    assert(n && !live);live=1;((VeDecoder*)p)->decoded=&frame;return 1;
}
static void close_mock(void *p){assert(live && bound!=&((VeSurface*)p)->image);live=0;}
static int obj;
static int step(int pressure,int cached){
    fake_now_ms+=1000;low=pressure;
    return ve_bind(&obj,"U:bg/001.jpg",frame.w,frame.h,cached);
}
static void init(unsigned w,unsigned h,unsigned stride){
    assert(!allocated && !live && !ve_owner);
    frame=(LvImgDsc){0x1219,w,h,stride,0,stride*h,(void *)0x40700000u,0};
    for(unsigned i=0;i<stride*h;i++)((uint8_t*)frame.data)[i]=(uint8_t)(i*17u+i/241u);
    assert(step(0,0)==1 && live);
}
int main(void) {
    assert(VirtualAlloc((void*)0x40700000u,0x60000,0x3000,4)==(void*)0x40700000u);
    assert(VirtualAlloc((void*)0x40500000u,0x50000,0x3000,4)==(void*)0x40500000u);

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

    de_set(DE_CLOSED);v66_window=1;
    for(unsigned i=1;i<4;i++)g_ge2d.stage2.cpu_blit_ms[i]=4;
    init(480,272,1440);
#define BLOCK(x,y) do{x;assert(!step(1,0) && !allocated && live && !starts);y;}while(0)
    BLOCK(ge_requested=0,ge_requested=1);
    BLOCK(v66_window=0,v66_window=1);
    BLOCK(g_ge2d.ota_paused=1,g_ge2d.ota_paused=0);
    BLOCK(g_ge2d.ownership_paused=1,g_ge2d.ownership_paused=0);
    BLOCK(g_ge2d.stage2.psram_probe_status=0,g_ge2d.stage2.psram_probe_status=1);
    BLOCK(g_ge2d.stage2.blit_ms[3]=4,g_ge2d.stage2.blit_ms[3]=2);
    BLOCK(g_de_dual.direct_hooked=1,g_de_dual.direct_hooked=0);
    BLOCK(de_retiring=1,de_retiring=0);
    BLOCK(de_set(DE_WRITING),de_set(DE_CLOSED));
    BLOCK(low_sys=1,low_sys=0);
    BLOCK(fail_alloc=1,fail_alloc=0);
    BLOCK(surface[ve_front].private_decode=0,surface[ve_front].private_decode=1);
    BLOCK(surface[ve_front].image.data_size=5,surface[ve_front].image.data_size=391680);
    assert(!step(1,0) && allocated && !live && v66.full==1 && starts==1);
    assert(!step(1,0) && starts==1);
    decode_fail=1;assert(!step(0,0) && allocated && !live);decode_fail=0;
    assert(step(0,0)==1 && !allocated && live && v66.recovered==1);
    ve_detach(&obj);assert(!live && !allocated);
    init(64,32,128);assert(!step(1,0) && starts==1);ve_detach(&obj);
    for(int n=0;n<1000;n++){
        init(128,64,320);
        assert(!step(1,0) && allocated && !live);
        const LvImgDsc *im=bound;
        assert(im->stride==256 && im->data_size==16384);
        for(int y=0;y<64;y++)assert(!memcmp((char*)im->data+256*y,(char*)frame.data+320*y,256));
        if(n&1)assert(step(0,0)==1);
        ve_detach(&obj);assert(!live && !allocated && !bound);
    }
    assert(v66.roi==1000 && v66.recovered==501);
    init(128,64,320);
    reject=1;ve_detach(&obj);assert(live && ve_owner==&obj && bound);assert(!step(1,0) && !allocated && live && v66.reason==11);reject=0;
    preempt=1;assert(!step(1,0) && !allocated && live && v66.reason==10);preempt=0;
    lock_fail=1;assert(!step(1,0) && live && !allocated && g_ge2d.ownership_paused);
    lock_fail=0;g_ge2d.ownership_paused=0;
    for(corrupt=1;corrupt<=2;++corrupt){
        assert(!step(1,0) && live && !allocated && v66_stopped && v66.reason==9);
        v66_stopped=0;
    }
    corrupt=0;fake_timeout=1;
    assert(!step(1,0) && live && allocated && g_ge2d.ownership_paused);
    assert(g_ge2d.stage2.quarantined_count==2 && v66_stopped && v66.reason==7);
    ve_detach(&obj);
    assert(!bound && live && allocated && step(0,0)==-1);
    puts("PASS V66 1000 padded ROI cycles, full frame, 13 guards, preemption, decode and bind failures, lock, corruption, DMA quarantine");
    return 0;
}

