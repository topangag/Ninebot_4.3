/* OS3.3. Stock 1945 lv_image_decoder_open/close, registered lv_mpp_dec.
 * Only caller is the GUI loop. Never program a raw GE queue or replace
 * the DE scanout surface with a decoder-owned, possibly padded buffer.
 * Firmware ABI: 0x3c-byte decoder dsc, decoded at +0x1c, args.no_cache +2.
 */
#pragma once
typedef struct {
    uint32_t prefix[7];
    const LvImgDsc *decoded;
    uint32_t tail[7];
} VeDecoder;
#ifndef VE_TEST
_Static_assert(sizeof(VeDecoder)==60,"1945 image decoder");
static __attribute__((noinline)) int ve_open_fn(VeDecoder *d,const char *p,const uint32_t *a){return ((int (*)(VeDecoder *,const char *,const uint32_t *))0x401B7880u)(d,p,a);}
static __attribute__((noinline)) void ve_close_fn(VeDecoder *d){((void (*)(VeDecoder *))0x401B794Au)(d);}
#define ve_open ve_open_fn
#define ve_close ve_close_fn
#define ve_cma_query(out) pp_query_raw(1,(out))
#define VE_TIME() N3_RT_TICK_MS
#endif
typedef struct {
    VeDecoder decoder;
    LvImgDsc image;
    char name[20];
#ifdef V66_THEME_GE
    uintptr_t backing;
    uint8_t private_decode, pinned, borrowed;
#endif
} VeSurface;
#ifdef ASUKA_RT_HEAP
#define surface ((VeSurface *)g_rt[RT_ve_surf])
#else
static VeSurface surface[2];
#endif
static lv_obj_t *ve_owner;
static unsigned ve_front;
typedef struct {
    uint32_t commits,errors,holds,legacy,peak_bytes,last_stride,last_header,opens,closes,peak_ms;
    uint32_t cached_binds,delayed,swaps,deadline,pressure;
} VeMetrics;
typedef struct {
    uint32_t pool,avail_min,contig_min,low_skips;
} VeCmaStats;
#ifdef ASUKA_RT_HEAP
static volatile VeMetrics *ve_metrics_p;
static volatile VeCmaStats *ve_cma_p;
#define ve_metrics (*ve_metrics_p)
#define ve_cma     (*ve_cma_p)
#else
static volatile VeMetrics ve_metrics;
static volatile VeCmaStats ve_cma;
#endif
static uint32_t ve_deadline,ve_wait_addr,ve_wait_ms;
static uint8_t ve_pending,ve_fail,ve_noflip;
static uint32_t ve_scanout(void){
#ifdef VE_TEST
    return test_scanout;
#else
    void *de=ASUKA_G_AIC_DE;
    if(!de||g_de_dual.vi_active||g_de_dual.direct_hooked||
       *(volatile uint32_t*)de!=ASUKA_DE_BASE_ADDR)return 0;
    volatile uint32_t *r=(volatile uint32_t*)(uintptr_t)(ASUKA_DE_BASE_ADDR+0xa0u);
    if((r[0]&0x7f01u)!=0xe01u||!(r[4]&1)||(r[10]&32767)!=960)return 0;
    uint32_t a=r[11];
    return (a==0x40680020u||a==0x406bfc20u)?a:0;
#endif
}
/* Non-blocking DE feedback. Wait at most one frame period for the previous
 * address to change. A single-buffer display must never stall theme logic. */
static inline void ve_clear_backoff(void){ve_fail=0;ve_pending=0;}
static int ve_can_submit(unsigned now){
    if(ve_fail&&(int32_t)(now-ve_deadline)<0)return 0;
    if(!ve_pending)return 1;
    unsigned current=ve_scanout();
    if(current&&current==ve_wait_addr){
        if(now-ve_wait_ms<16){ve_metrics.delayed++;return 0;}
        ve_metrics.deadline++;
        if(ve_noflip<3)ve_noflip++;
    }else if(current){ve_metrics.swaps++;ve_noflip=0;}
    ve_pending=0;
    return 1;
}
static unsigned ve_elapsed;
static void ve_release(VeSurface *s){
#ifdef V66_THEME_GE
    if(s->pinned)return;
    if(s->backing){
        lv_image_cache_drop(&s->image);
        if(!s->borrowed)PP_FREE(s->backing);
        s->borrowed=0;
        s->backing=0;
        s->image.data=NULL;
    }
    s->private_decode=0;
#endif
    if(s->decoder.decoded){
        ve_close(&s->decoder);
        s->decoder.decoded=NULL;
        ve_metrics.closes++;
    }
}
static void ve_detach(lv_obj_t *obj){
    if(!obj||obj!=ve_owner)return;
    lv_image_set_src(obj,NULL);
#ifdef V66_THEME_GE
    if(lv_image_get_src(obj)==&surface[ve_front].image)return;
#endif
    ve_release(&surface[ve_front]);
    ve_owner=NULL;
    ve_fail=ve_pending=ve_noflip=0;
}
static int ve_valid(const LvImgDsc *d,unsigned w,unsigned h){
    if(!d||!w||!h||w>480||h>272||(d->header0&65535)!=0x1219u||
       d->w!=w||d->h!=h||d->stride<w*2||d->stride>1920||(d->stride&1))return 0;
    unsigned bytes=d->stride*h;
    uintptr_t addr=(uintptr_t)d->data;
    int in_cma=(addr>=0x406ff820u&&addr<=0x40800000u-d->data_size);
#ifdef MR_SLOTS
    if(!in_cma)in_cma=mr_contains(addr,d->data_size);
#endif
    return d->data_size>=bytes && d->data_size<=384u*1024 && !(addr&3) && in_cma;
}
#ifdef V66_THEME_GE
#include "ge_theme.h"
#endif
/* Return 1 when bound, 0 when previous image retained, -1 for stock path.
 * LRU-backed ROMFS sources and noncached MPP surfaces never share ownership. */
static int ve_bind(lv_obj_t *obj,const char *path,unsigned w,unsigned h,int cache){
    if(!obj||!path)return -1;
    if(ve_owner && obj!=ve_owner)return -1;
#ifdef V66_THEME_GE
    if(surface[0].pinned || surface[1].pinned)return ve_owner?0:-1;
#endif
    if(!ve_can_submit(VE_TIME()))return 0;
    if(!cache){
        uint32_t cma[4]={0};
        if(ve_cma_query(cma)==0 && cma[0]>=512u*1024u && cma[3]<=cma[0]){
            int first=!ve_cma.pool;
            ve_cma.pool=cma[0];
            if(first || cma[2]<ve_cma.avail_min)ve_cma.avail_min=cma[2];
            if(first || cma[3]<ve_cma.contig_min)ve_cma.contig_min=cma[3];
            uint32_t need=(uint32_t)w*(uint32_t)h*3u;
#ifdef ASUKA_OS3_CMA_CACHE_GOV_H
            if(ve_owner && cma[3]<need) (void)asuka_cache_reclaim_cma(need, cma);
#endif
            if(ve_owner && cma[3]<need){
                ve_cma.low_skips++;
#ifdef V66_THEME_GE
                if(v66_window && theme_transfer(obj,w,h,cma,NULL)){
                    /* Same visible frame. Retry decoding on the next GUI pass only. */
                    ve_metrics.holds++;
                    ve_fail=0;
                    return 0;
                }
#endif
                /* Recheck contiguous capacity within 128ms. Actual decoder
                   failures retain the longer 512ms backoff below. */
                ve_fail=ve_fail<3?ve_fail+1:3;
                ve_deadline=VE_TIME()+(16u<<ve_fail);
                ve_metrics.pressure++;ve_metrics.holds++;
                return 0;
            }
        }
    }
    VeSurface *s=&surface[ve_front^1],*old=&surface[ve_front];
    unsigned i=0;
    do{if(i>=sizeof s->name)return -1;s->name[i]=path[i];}while(path[i++]);
    static const uint32_t args=0x00010001u;
    uint32_t begin=VE_TIME();
    int ok=ve_open(&s->decoder,s->name,cache?NULL:&args);
    unsigned cost=VE_TIME()-begin;
    ve_elapsed+=cost;
    if(cost>ve_metrics.peak_ms)ve_metrics.peak_ms=cost;
    if(ok){
        if(s->decoder.decoded){
            const LvImgDsc *d=s->decoder.decoded;
            ve_metrics.opens++;
            ve_metrics.last_stride=d->stride;ve_metrics.last_header=d->header0;
            if(ve_valid(d,w,h)){
                s->image.header0=0x1219;
                s->image.w=d->w;s->image.h=d->h;s->image.stride=d->stride;
                s->image.data_size=d->data_size;s->image.data=d->data;
                unsigned peak=d->data_size+(ve_owner?old->image.data_size:0);
                if(peak>ve_metrics.peak_bytes)ve_metrics.peak_bytes=peak;
                lv_image_set_src(obj,&s->image);
                if(lv_image_get_src(obj)==&s->image){
#ifdef V66_THEME_GE
                    s->private_decode=!cache;
                    if(old->backing && !old->borrowed)v66.recovered++;
#endif
                    ve_release(old);
                    ve_owner=obj;
                    ve_front^=1;
                    ve_fail=0;
                    ve_wait_addr=ve_noflip>=3?0:ve_scanout();
                    ve_pending=!!ve_wait_addr;ve_wait_ms=VE_TIME();
                    if(cache)ve_metrics.cached_binds++;
                    ve_metrics.commits++;
                    return 1;
                }
                if(ve_owner)lv_image_set_src(obj,&old->image);
            }
            ve_release(s);
        }else{
            ve_close(&s->decoder);
            s->decoder.decoded=NULL;
        }
    }else s->decoder.decoded=NULL;
    ve_metrics.errors++;
    if(ve_owner){
        if(ve_fail<5)ve_fail++;
        ve_deadline=VE_TIME()+(16u<<ve_fail);
        ve_metrics.pressure++;ve_metrics.holds++;
        return 0;
    }
    ve_metrics.legacy++;
    return -1;
}

#ifdef V66_THEME_GE
#include "ge_roi.h"
#endif
