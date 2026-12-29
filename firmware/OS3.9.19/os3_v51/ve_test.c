#include <stdint.h>
#include <assert.h>
#include <stdio.h>
typedef int lv_obj_t;
typedef struct {
    uint32_t header0;
    uint16_t w,h,stride,reserved;
    uint32_t data_size;
    const void *data,*extra;
} LvImgDsc;
static unsigned tick,test_scanout=1,fail,null_dec,active,reject,null_closes;
static uint32_t test_cma[4]={1572864u,522240u,1050624u,655360u};
static const void *src;
#define VE_TEST
#define VE_TIME() tick
static void lv_image_set_src(int *obj,const void *d){assert(obj);if(!reject)src=d;}
#define lv_image_get_src(x) src
static int open_mock(void *,const char *,const uint32_t *);
static void close_mock(void *);
static int cma_mock(uint32_t out[4]){for(int i=0;i<4;i++)out[i]=test_cma[i];return 0;}
#define ve_open open_mock
#define ve_close close_mock
#define ve_cma_query(out) cma_mock(out)
#include "ve_surface.h"
static LvImgDsc frame={0x1219,480,272,1440,0,391680,(const void*)0x40700000,0};
static int open_mock(void *p,const char *name,const uint32_t *args){
    assert(name && args && *args==0x10001);
    if(fail)return 0;
    if(null_dec){((VeDecoder*)p)->decoded=NULL;return 1;}
    ((VeDecoder*)p)->decoded=&frame;
    assert(++active<=2);
    return 1;
}
static void close_mock(void *p){
    if(!((VeDecoder*)p)->decoded){null_closes++;return;}
    assert(active);--active;
}
int main(void){
    int a,b;
#define bind() ve_bind(&a,"U:bg/001.jpg",480,272,0)
    assert(ve_bind(NULL,"U:bg/001.jpg",480,272,0)==-1);
    assert(ve_bind(&a,NULL,480,272,0)==-1);
    fail=1;assert(bind()==-1&&!active);
    fail=0;null_dec=1;assert(bind()==-1&&!active&&null_closes==1);
    null_dec=0;frame.stride=959;assert(bind()==-1&&!active);
    frame.stride=1440;frame.data=(void*)0x407ffff0;assert(bind()==-1&&!active);
    frame.data=(void*)0x40700000;
    tick=0xfffffff0;assert(bind()==1&&active==1);
    const void *old=src;
    assert(ve_bind(&b,"boot",480,272,0)==-1);
    tick+=12;assert(!bind()&&src==old);
    tick+=12;fail=1;assert(!bind()&&src==old&&ve_metrics.deadline==1);
    fail=0;tick+=31;assert(!bind()&&src==old);
    ++tick;reject=1;assert(!bind()&&src==old&&active==1);
    reject=0;tick+=64;assert(bind()==1&&src!=old);
    /* Low CMA contiguous guard must hold previous frame without calling ve_open */
    old=src;test_scanout=3-test_scanout;test_cma[3]=200000u;tick+=17;
    assert(!bind()&&src==old&&ve_cma.low_skips==1&&ve_metrics.holds>=3);
    test_cma[3]=655360u;tick+=32;
    assert(bind()==1&&src!=old&&!ve_starving());
    /* Persistent low CMA must report starvation so callers can leave the VE path */
    old=src;test_cma[3]=200000u;
    for(int i=0;i<8&&!ve_starving();i++){test_scanout=3-test_scanout;tick+=600;assert(!bind()&&src==old);}
    assert(ve_starving()&&ve_cma.low_skips==1+VE_STARVE_FAILS);
    test_cma[3]=655360u;test_scanout=3-test_scanout;tick+=600;
    assert(bind()==1&&src!=old&&!ve_starving());
    /* ok==1 with decoded==NULL while active must close and hold previous frame */
    old=src;test_scanout=3-test_scanout;null_dec=1;tick+=17;
    assert(!bind()&&src==old&&null_closes==2&&active==1);
    null_dec=0;tick+=32;assert(bind()==1&&src!=old);
    for(int i=0;i<10000;i++){test_scanout=3-test_scanout;tick+=17;assert(bind()==1);}
    ve_detach(&b);assert(active==1);
    ve_detach(&a);ve_detach(&a);
    assert(!src&&!active&&ve_metrics.opens==ve_metrics.closes&&ve_metrics.peak_bytes==783360);
    assert(ve_cma.pool==1572864u&&ve_cma.contig_min==200000u);
    puts("PASS 10000 swaps, bounds, null-decoded close, low-CMA hold, starvation, decode failure, bind rejection, busy DE, wrap, backoff, detach");
}
