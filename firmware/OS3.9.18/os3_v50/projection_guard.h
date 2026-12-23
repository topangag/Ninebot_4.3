/* Display-only guard for the stock RGB565 mailbox. No control or OTA hooks. */
#pragma once
#include <stdint.h>
typedef struct {
    uint8_t seen, shown, races, stripes, duplicate, no_mem;
    uint16_t copy_ms, gui_ms, span_ms;
} ProjectionStats;
static ProjectionStats cp_stats;
static uint32_t cp_last_commit;
static uint8_t cp_valid, cp_confirm;
static inline void cp_count(uint8_t *n){ if(*n<255u) ++*n; }
static inline void cp_max(uint16_t *n,uint32_t dt){ if(dt>*n) *n=dt>65535u?65535u:(uint16_t)dt; }
static inline void cp_reset(void){
    cp_valid=cp_confirm=0;
    cp_last_commit=0;
}
#ifndef ASUKA_OS3_HOST_TEST
#define CP_TICK() N3_RT_TICK_MS
#define CP_TS() N3_NAVI_FRAME_TS_MS
#define CP_DIRTY() N3_NAVI_FRAME_DIRTY
#else
#ifndef CP_TICK
#define CP_TICK() 0u
#define CP_TS() 0u
#define CP_DIRTY() 0u
#endif
#endif
/* Only newly black areas qualify. A row of taps every four lines,
   with four neighboring columns changing on both samples. Allow a
   sustained transition on the next clean frame to avoid freezing video. */
static int cp_band(const uint32_t *frame,const uint32_t *old){
    unsigned prev=0;
    for(unsigned row=0;row<272;row+=4){
        unsigned mask=0;
        for(unsigned x=10;x<240;x+=20){
            unsigned i=row*240+x;
            mask=(mask<<1) | (!frame[i] && old[i]!=0);
        }
        unsigned same=prev & mask;
        same &= same>>1;
        if(same & (same>>2)) return 1;
        prev=mask;
    }
    return 0;
}
static int cp_copy(uint32_t *dst,const volatile uint32_t *src,const uint32_t *old,
                   uint32_t count,uint32_t stamp){
    if(count!=480u*272u/2u) return 0;
    uint32_t start=CP_TICK();
    /* Skip identical frames without writing the back buffer. */
    unsigned i=0;
    if(old && src[count-1]==old[count-1] && src[count/2]==old[count/2])
        while(i<count && src[i]==old[i]) ++i;
    if(i==count){ cp_confirm=0; cp_count(&cp_stats.duplicate); return 0; }
    for(i=0;i<count;i+=4){
        uint32_t a=src[i],b=src[i+1],c=src[i+2],d=src[i+3];
        dst[i]=a;dst[i+1]=b;dst[i+2]=c;dst[i+3]=d;
    }
    cp_max(&cp_stats.copy_ms,CP_TICK()-start);
#ifdef CP_TEST_AFTER_COPY
    CP_TEST_AFTER_COPY();
#endif
    int suspect=old && !cp_confirm && cp_band(dst,old);
    /* The producer only timestamps completed writes. Also compare sparse
       source taps, including the last row, for in-progress overwrites. */
    for(i=0;i<count;i+=1920u) if(src[i]!=dst[i] || src[i+120]!=dst[i+120]) goto race;
    if(src[count-1]!=dst[count-1] || CP_TS()!=stamp || CP_DIRTY()) goto race;
    if(suspect){ cp_confirm=1; cp_count(&cp_stats.stripes); return 0; }
    cp_confirm=0;
    return 1;
race:
    cp_count(&cp_stats.races);
    return 0;
}
/* Synchronous copy from VE decoder callback (no mailbox overwrite race). */
static int cp_copy_direct(uint32_t *dst,const uint32_t *src,const uint32_t *old,
                          uint32_t count){
    if(count!=480u*272u/2u) return 0;
    uint32_t start=CP_TICK();
    unsigned i=0;
    if(old && src[count-1]==old[count-1] && src[count/2]==old[count/2])
        while(i<count && src[i]==old[i]) ++i;
    if(i==count){ cp_confirm=0; cp_count(&cp_stats.duplicate); return 0; }
    for(i=0;i<count;i+=4){
        uint32_t a=src[i],b=src[i+1],c=src[i+2],d=src[i+3];
        dst[i]=a;dst[i+1]=b;dst[i+2]=c;dst[i+3]=d;
    }
    cp_max(&cp_stats.copy_ms,CP_TICK()-start);
    if(old && !cp_confirm && cp_band(dst,old)){
        cp_confirm=1;
        cp_count(&cp_stats.stripes);
        return 0;
    }
    cp_confirm=0;
    return 1;
}
