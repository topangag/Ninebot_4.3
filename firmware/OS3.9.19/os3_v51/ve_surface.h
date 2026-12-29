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
#define ve_open ((int (*)(VeDecoder *,const char *,const uint32_t *))0x401B7880u)
#define ve_close ((void (*)(VeDecoder *))0x401B794Au)
#define ve_cma_query(out) (((int (*)(int,uint32_t *))0x40154B1Cu)(1,(out)))
#define VE_TIME() N3_RT_TICK_MS
#endif
typedef struct {
    VeDecoder decoder;
    LvImgDsc image;
    char name[20];
} VeSurface;
static VeSurface surface[2];
static lv_obj_t *ve_owner;
static unsigned ve_front;
static volatile struct {
    uint32_t commits,errors,holds,legacy,peak_bytes,last_stride,last_header,opens,closes,peak_ms;
    uint32_t cached_binds,delayed,swaps,deadline,pressure;
} ve_metrics;
static volatile struct {
    uint32_t pool,avail_min,contig_min,low_skips;
} ve_cma;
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
static int ve_can_submit(unsigned now){
    if(ve_fail&&(int32_t)(now-ve_deadline)<0)return 0;
    if(!ve_pending)return 1;
    unsigned current=ve_scanout();
    if(current&&current==ve_wait_addr){
        if(now-ve_wait_ms<24){ve_metrics.delayed++;return 0;}
        ve_metrics.deadline++;
        if(ve_noflip<3)ve_noflip++;
    }else if(current){ve_metrics.swaps++;ve_noflip=0;}
    ve_pending=0;
    return 1;
}
static unsigned ve_elapsed;
/* OS3.9.19: consecutive pressure holds (~220 ms of backoff). The previous
 * surface is pinned and LVGL never evicts its LRU for us, so the caller must
 * detach and fall back to the cached path or the picture freezes forever. */
#define VE_STARVE_FAILS 4u
static int ve_starving(void){return ve_fail>=VE_STARVE_FAILS;}
static void ve_release(VeSurface *s){
    if(s->decoder.decoded){
        ve_close(&s->decoder);
        s->decoder.decoded=NULL;
        ve_metrics.closes++;
    }
}
static void ve_detach(lv_obj_t *obj){
    if(!obj||obj!=ve_owner)return;
    lv_image_set_src(obj,NULL);
    ve_release(&surface[ve_front]);
    ve_owner=NULL;
    ve_fail=ve_pending=ve_noflip=0;
}
static int ve_valid(const LvImgDsc *d,unsigned w,unsigned h){
    if(!d||!w||!h||w>480||h>272||(d->header0&65535)!=0x1219u||
       d->w!=w||d->h!=h||d->stride<w*2||d->stride>1920||(d->stride&1))return 0;
    unsigned bytes=d->stride*h;
    uintptr_t addr=(uintptr_t)d->data;
    return d->data_size>=bytes && d->data_size<=384u*1024 &&
        !(addr&3)&&addr>=0x406ff820u&&addr<=0x40800000u-d->data_size;
}
/* Return 1 when bound, 0 when previous image retained, -1 for stock path.
 * LRU-backed ROMFS sources and noncached MPP surfaces never share ownership. */
static int ve_bind(lv_obj_t *obj,const char *path,unsigned w,unsigned h,int cache){
    if(!obj||!path)return -1;
    if(ve_owner && obj!=ve_owner)return -1;
    if(!ve_can_submit(VE_TIME()))return 0;
    if(!cache){
        uint32_t cma[4]={0};
        if(ve_cma_query(cma)==0 && cma[0]>=512u*1024u && cma[3]<=cma[0]){
            ve_cma.pool=cma[0];
            if(!ve_cma.avail_min || cma[2]<ve_cma.avail_min)ve_cma.avail_min=cma[2];
            if(!ve_cma.contig_min || cma[3]<ve_cma.contig_min)ve_cma.contig_min=cma[3];
            uint32_t need=(uint32_t)w*(uint32_t)h*3u;
            if(ve_owner && cma[3]<need){
                ve_cma.low_skips++;
                if(ve_fail<5)ve_fail++;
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
