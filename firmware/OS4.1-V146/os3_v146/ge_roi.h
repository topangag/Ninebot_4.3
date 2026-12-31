/* Fixed admission, no eviction churn. Cache lives only within a theme generation.
 * A bound descriptor borrows its allocation until release or cache teardown.
 * V105: Up to 12 ROI slots with dynamic PSRAM budget (up to 320 KiB while keeping >=512 KiB reserve). */
#pragma once
#define ROI_MAX_SLOTS 12u
#define ROI_MAX_BUDGET 327680u
typedef struct {
    uintptr_t raw;
    unsigned index;
} RoiSlot;
#ifdef ASUKA_RT_HEAP
#define roi_slot ((RoiSlot *)g_rt[RT_roi_slots])
#else
static RoiSlot roi_slot[ROI_MAX_SLOTS];
#endif
static unsigned roi_generation,roi_w,roi_h,roi_count;
static void roi_clear(void){
    VeSurface *front=&surface[ve_front];
    for(unsigned i=0;i<roi_count;i++){
        uintptr_t raw=roi_slot[i].raw;
        if(front->backing==raw)front->borrowed=0; /* front becomes sole owner */
        else PP_FREE(raw);
        roi_slot[i].raw=0;
    }
    roi_used=roi_count=0;
}
static int roi_bind(lv_obj_t *obj,const char *path,unsigned w,unsigned h,unsigned gen,unsigned index){
    uint32_t q[4]={0};
    unsigned bytes=w*h*2u,need=((bytes+31u)&~31u)+96u;
    if(roi_generation!=gen || roi_w!=w || roi_h!=h){
        roi_clear();roi_generation=gen;roi_w=w;roi_h=h;
    }
    unsigned skip=(!w || !h || w>480 || h>272 || bytes<16384 || need>163840)?3:
        (!pp_info(0,q) || q[2]<524288u || q[3]<262144u)?5:!v66_idle()?1:0;
    if(skip){
        if(v66_window)theme_skip(&roi_stats,skip);
        /* A busy GE engine does not invalidate generation-owned tiles.
           Drop on real memory pressure, invalid geometry or teardown. */
        if(skip!=1 || !v66_window || v66_stopped)roi_clear();
        return ve_bind(obj,path,w,h,0);
    }
    VeSurface *old=&surface[ve_front],*s=&surface[ve_front^1];
    for(unsigned i=0;i<roi_count;i++){
        if(roi_slot[i].index!=index)continue;
        if(!obj || ve_owner!=obj || old->pinned || s->pinned || s->decoder.decoded ||
           s->backing || lv_image_get_src(obj)!=&old->image)break;
        if(!ve_can_submit(VE_TIME()))return 0;
        uintptr_t raw=roi_slot[i].raw;
        s->image.header0=0x1219u;s->image.w=w;s->image.h=h;
        s->image.stride=w*2u;s->image.data_size=bytes;
        s->image.data=(const void *)((raw+63u)&~(uintptr_t)31u);s->image.extra=NULL;
        lv_image_set_src(obj,&s->image);
        if(lv_image_get_src(obj)!=&s->image){
            lv_image_set_src(obj,&old->image);lv_image_cache_drop(&s->image);
            s->image.data=NULL;roi_clear();theme_skip(&roi_stats,11);
            return ve_bind(obj,path,w,h,0);
        }
        s->backing=raw;s->borrowed=1;
        ve_release(old);ve_front^=1;ve_fail=0;
        ve_wait_addr=ve_noflip>=3?0:ve_scanout();
        ve_pending=!!ve_wait_addr;ve_wait_ms=VE_TIME();
        ++ve_metrics.commits;++roi_stats.recovered;
        return 1;
    }
    int ok=ve_bind(obj,path,w,h,0);
    unsigned budget = q[2] > 524288u ? q[2] - 524288u : 0u;
    if (budget > ROI_MAX_BUDGET) budget = ROI_MAX_BUDGET;
    if(ok==1 && roi_count<ROI_MAX_SLOTS && roi_used+need<=budget &&
       theme_transfer(obj,w,h,NULL,&roi_slot[roi_count].raw)){
        roi_slot[roi_count++].index=index;
    }
    return ok;
}
