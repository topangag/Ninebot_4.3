/* V66: GUI-only, one temporary system-heap surface under CMA pressure.
 * V67 also seeds bounded ROI slots after a verified bind, never target a decoder or a DE plane.
 * Caller already checked ve_can_submit. Rendering remains LVGL-owned. */
#pragma once
#include "ge_theme_counts.h"
static unsigned char v66_window,v66_stopped;
static int theme_skip(ThemeStats *stats,unsigned why){
    ++stats->skips;stats->reason=why;
    return 0;
}
static int v66_idle(void){
    return v66_window && !v66_stopped && asuka_ge2d_stage3_ready() &&
        g_ge2d.s3_en_cp_copy && g_ge2d.stage2.psram_probe_status==1 &&
        !g_ge2d.stage2.quarantined_count && !de_retiring && !de_sync_pending &&
        de_state()==DE_CLOSED && !g_de_dual.direct_hooked && !g_de_dual.direct_busy &&
        !g_de_dual.vi_active && !g_de_dual.pp_ready && !pp_fb_idle && !pp_sys_raw &&
        ve_scanout()!=0;
}
static int theme_transfer(lv_obj_t *obj,unsigned w,unsigned h,const uint32_t cma[4],uintptr_t *slot){
    ThemeStats *stats=slot?&roi_stats:&v66;
    VeSurface *old=&surface[ve_front],*next=&surface[ve_front^1];
    const LvImgDsc *d=&old->image;
    if(!slot){
        ++stats->pressure;
        if(!stats->low_cma || cma[3]<stats->low_cma)stats->low_cma=cma[3];
    }
    if(!v66_idle())return theme_skip(stats,1);
    if(!old->private_decode || old->backing || old->pinned || next->pinned ||
       next->backing || next->decoder.decoded || !old->decoder.decoded ||
       old->decoder.decoded->data!=d->data || lv_image_get_src(obj)!=d ||
       obj!=ve_owner || !ve_valid(d,w,h))return theme_skip(stats,2);
    unsigned pixels=w*h,bytes=pixels*2u;
    unsigned src_bytes=d->stride*h;
    if(pixels<8192u || pixels<g_ge2d.s3_min_pixels ||
       ((uintptr_t)d->data&31u) || (d->stride&3u) || (w&1u) ||
       ((src_bytes+31u)&~31u)>d->data_size ||
       (!slot && (cma[0]>8u*1024u*1024u || cma[2]>cma[0] || cma[3]>cma[2] ||
       cma[2]+src_bytes<pixels*3u)))return theme_skip(stats,3);
    /* Require a measured advantage at the largest tested size <= this job. */
    unsigned tier=pixels==130560u?3u:pixels>=32768u?2u:1u;
    /* A tie is allowed only for repeat playback, which avoids a future decode. */
    if(g_ge2d.stage2.blit_ms[tier]>g_ge2d.stage2.cpu_blit_ms[tier] ||
       (!slot && g_ge2d.stage2.blit_ms[tier]==g_ge2d.stage2.cpu_blit_ms[tier]))return theme_skip(stats,4);
    const unsigned span=(bytes+31u)&~31u,reserve=512u*1024u;
#ifdef PP_OK
    if(!PP_OK(0,reserve+span+128u,span+96u))return theme_skip(stats,5);
#else
    uint32_t q[4]={0};
    if(!pp_info(0,q)||q[2]<reserve+span+128u||q[3]<span+96u)return theme_skip(stats,5);
#endif
    uintptr_t raw=PP_MALLOC(span+96u);
    if(!raw)return theme_skip(stats,5);
    uintptr_t addr=(raw+63u)&~(uintptr_t)31u;
#ifndef VE_TEST
    if(raw<0x404ac52cu || raw>0x40660000u-span-96u){PP_FREE(raw);return theme_skip(stats,5);}
#endif
    uint16_t *dst=(uint16_t *)addr;
#ifdef PP_OK
    if(!PP_OK(0,reserve,256u*1024u)||
#else
    if(!pp_info(0,q)||q[2]<reserve||q[3]<256u*1024u||
#endif
       !v66_idle() || lv_image_get_src(obj)!=d){PP_FREE(raw);return theme_skip(stats,6);}
    volatile uint16_t *guard=dst;
    for(int i=0;i<16;++i)guard[-1-i]=guard[pixels+i]=0xA536u;
    unsigned start=VE_TIME();
    unsigned rc=asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_BITBLT,dst,w*2u,d->data,d->stride,w,h,0);
    unsigned elapsed=VE_TIME()-start;
    if(elapsed>stats->peak_ms)stats->peak_ms=elapsed>65535u?65535u:elapsed;
    if(rc){
        stats->err=rc;
        if(rc==ASUKA_GE_ERR_TIMEOUT || rc==ASUKA_GE_ERR_QUARANTINE){
            /* A timed-out DMA may still read the decoder and write the allocation.
             * Leave both owned until reboot. Block all slot reuse, even after detach. */
            old->pinned=1;next->pinned=1;next->backing=raw;
            v66_stopped=1;stats->faults++;stats->reason=7;
            return 0;
        }
        if(rc==ASUKA_GE_ERR_HW_ERR){stats->faults++;v66_stopped=1;}
        PP_FREE(raw);return theme_skip(stats,8);
    }
    /* Validate every transferred pixel (32-bit word stride for 2x CPU throughput). */
    unsigned diff=0, w32=w>>1;
    for(int i=0;i<16;++i)diff+=guard[-1-i]!=0xA536u || guard[pixels+i]!=0xA536u;
    for(unsigned y=0;y<h && !diff;++y){
        const uint32_t *row=(const uint32_t *)((const uint8_t *)d->data+y*d->stride);
        const uint32_t *drow=(const uint32_t *)(dst+y*w);
        for(unsigned x=0;x<w32;++x)if(drow[x]!=row[x]){diff=1;break;}
    }
    if(diff){
        stats->diff++;stats->faults++;v66_stopped=1;stats->reason=9;
        PP_FREE(raw);return 0;
    }
    if(!v66_idle() || lv_image_get_src(obj)!=d){PP_FREE(raw);return theme_skip(stats,10);}
    if(slot){
        *slot=raw;roi_used+=span+96u;
        if(roi_used>stats->max_bytes)stats->max_bytes=roi_used;
        ++stats->roi;stats->reason=0;
        return 1;
    }
    next->image.header0=0x1219u;next->image.w=w;next->image.h=h;
    next->image.stride=w*2u;next->image.data_size=bytes;
    next->image.data=dst;next->image.extra=NULL;
    lv_image_set_src(obj,&next->image);
    if(lv_image_get_src(obj)!=&next->image){
        lv_image_set_src(obj,d);lv_image_cache_drop(&next->image);
        PP_FREE(raw);next->image.data=NULL;return theme_skip(stats,11);
    }
    next->backing=raw;
    ve_front^=1;
    ve_release(old);
    if(bytes>stats->max_bytes)stats->max_bytes=bytes;
    if(pixels==130560u)++stats->full;else ++stats->roi;
    stats->reason=0;
    return 1;
}
