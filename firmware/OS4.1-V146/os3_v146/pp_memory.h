/* Stock 1945 only. GUI owns allocation. Callbacks never allocate or free. */
#pragma once
#if defined(ASUKA_OS3_HOST_TEST) && !defined(PP_MEM_TEST)
#define pp_frame(n,b) asuka_mpp_phy_alloc(n)
#define pp_free_frame(p) asuka_mpp_phy_free(p)
#else
#ifndef PP_MEM_TEST
static __attribute__((noinline)) int pp_query_raw(int k,uint32_t *q){return ((int (*)(int,uint32_t *))0x40154B1Cu)(k,q);}
#define PP_QUERY(k,q) pp_query_raw(k,q)
#include "amm/providers.h"
#endif
#define PP_TRACE 1
#ifdef ASUKA_RT_HEAP
#define pp_trace_p ((uint32_t (*)[8])g_rt[RT_pp_trace_buf])
#define pp_trace pp_trace_p
#else
static uint32_t pp_trace[6][8];
#endif
static uint32_t pp_sys_raw,pp_sys_frame,pp_reason;
static uint32_t pp_fb_idle,pp_fb_idle_ever;
static uint8_t pp_fb_idle_defer;
static unsigned pp_hold,pp_low_free,pp_low_max,pp_last_sample;
static uint32_t pp_fb_idle_probe(uint32_t first){
#ifdef V141_IRQ_WORD
    if(v141_pending()) return 0;
#endif
    if(pp_fb_idle) return 0;
#ifdef PP_FB_IDLE_MOCK
    uint32_t cur = PP_FB_IDLE_MOCK;
#elif defined(ASUKA_OS3_HOST_TEST)
    uint32_t cur = 0u;
#else
    void *de = ASUKA_G_AIC_DE;
    if(!de || *(volatile uint32_t *)de != ASUKA_DE_BASE_ADDR) return 0;
    uint32_t cur = *(volatile uint32_t *)(uintptr_t)(ASUKA_DE_BASE_ADDR + 0xCCu);
#endif
    if(cur != 0x40680020u && cur != 0x406bfc20u) return 0;
    uint32_t idle = (cur == 0x40680020u) ? 0x406bfc20u : 0x40680020u;
    if(idle == first) return 0;
#ifdef ASUKA_OS3_GE2D_ACCEL_H
    if(asuka_ge2d_is_quarantined(idle)) return 0;
#endif
    pp_fb_idle = idle;
    pp_fb_idle_ever = 1u;
    return idle;
}
static int pp_info(int kind,uint32_t *q){
    return PP_QUERY(kind,q)==0 && q[0]>=512u*1024u && q[0]<=8u*1024u*1024u &&
           q[2]<=q[0] && q[3]<=q[2];
}
static __attribute__((noinline)) int pp_ok(int kind,uint32_t min_free,uint32_t min_contig){
    uint32_t q[4];
    return pp_info(kind,q) && q[2]>=min_free && q[3]>=min_contig;
}
#define PP_OK(k,f,c) pp_ok((k),(f),(c))
static void pp_watch_start(unsigned now){
    pp_hold=pp_low_free=pp_low_max=0;
    pp_last_sample=now-1000u;
}
static int pp_watch(unsigned now){
    if(!pp_sys_raw || pp_hold || now-pp_last_sample<1000u)return 0;
    pp_last_sample=now;
    unsigned q[4]={0};
    if(!pp_info(0,q)){pp_hold=2;return 1;}
    if(!pp_low_free || q[2]<pp_low_free)pp_low_free=q[2];
    if(!pp_low_max || q[3]<pp_low_max)pp_low_max=q[3];
    if(q[2]<352u*1024u || q[3]<128u*1024u){pp_hold=1;return 1;}
    return 0;
}
static uint32_t pp_frame(uint32_t bytes,uint32_t first){
    uint32_t q[4]={0};
    pp_reason=0;
    if(bytes!=261120u) return 0;
    /* mpp_phy_alloc rounds to 32 and adds 1024. Avoid invoking its
     * cache eviction path and spending a table slot on a known miss. */
    int valid=pp_info(1,q);
#ifdef ASUKA_CMA_RECLAIM_FN
    if(valid && !(q[2]>bytes+1024u && q[3]>=bytes+1024u)) (void)ASUKA_CMA_RECLAIM_FN(bytes+1024u, q);
#endif
    if(!valid || (q[2]>bytes+1024u && q[3]>=bytes+1024u)){
        uint32_t p=asuka_mpp_phy_alloc(bytes);
        if(p) return p;
        pp_reason=3;
    }else pp_reason=q[2]<=bytes+1024u?1u:2u;
    if(first){
        if(pp_fb_idle_defer) return 0;
        uint32_t fb=pp_fb_idle_probe(first);
        if(fb) return fb;
    }
    /* Fragmented CMA: permit a guarded first snapshot on the system heap.
     * The existing pre/post reserves and pressure retirement still apply. */
    if(pp_sys_raw || pp_hold || (!first && !valid)) return 0;
    /* At most one alternate frame. CPU writes and cleans the aligned range
     * before DE scanout. Never used for GE DMA or as a decoder target. */
    const uint32_t reserve=416u*1024u, largest=256u*1024u;
    if(!pp_ok(0,reserve+bytes+64u,bytes+32u)){
        pp_reason|=4u;return 0;
    }
    uint32_t raw=PP_MALLOC(bytes+32u);
    if(!raw){pp_reason|=8u;return 0;}
    uint32_t frame=(raw+31u)&~31u;
    if(raw<0x404ac52cu || raw>0x40660000u-bytes-32u ||
       !(frame+bytes<=first || first+bytes<=frame) ||
       !pp_ok(0,reserve,largest)){
        PP_FREE(raw);pp_reason|=16u;return 0;
    }
    pp_sys_raw=raw;pp_sys_frame=frame;
    return frame;
}
static void pp_free_frame(uint32_t p){
    if(pp_fb_idle && p==pp_fb_idle){
        pp_fb_idle=0;
        return;
    }
    if(pp_sys_raw && p==pp_sys_frame){
        PP_FREE(pp_sys_raw);
        pp_sys_raw=pp_sys_frame=0;
    }else asuka_mpp_phy_free(p);
}
static void pp_sample(unsigned step,unsigned now,unsigned owner){
    uint32_t a[4]={0},b[4]={0};
    unsigned *r=pp_trace[step];
    unsigned flags=(g_de_dual.pp_mode&3u)|(pp_sys_raw?4u:0u)|(owner?8u:0u);
    if(pp_info(1,a))flags|=16u;
    if(pp_info(0,b))flags|=32u;
    unsigned used=0,empty=0,other=0;
#ifndef PP_MEM_TEST
    /* Read only sizes and occupancy. 32 records, 16 bytes each. */
    const volatile uint32_t *m=(const volatile uint32_t *)0x404a6f80u;
    for(unsigned i=0;i<32;++i,m+=4){
        if(!m[3])continue;
        ++used;
        uint32_t p=m[1],n=m[2];
        if(!p)++empty;
        else if(p!=g_de_dual.pp_buf[0] && p!=g_de_dual.pp_buf[1] && p!=g_de_dual.pp_buf[2] && n<=1572864u)other+=n;
    }
    if(g_ge2d.stage2.quarantined_count)flags|=64u;
#endif
    r[1]=now;r[2]=a[2];r[3]=a[3];
    r[4]=(b[2]>>10)|((b[3]>>10)<<16);
    r[5]=236u|(step<<8)|(flags<<16)|((step>=3?pp_reason:0u)<<24);
    r[6]=used|(empty<<8)|((other>>10)<<16);
}
#endif
