/* Pure synthetic frame tests. No radio data or device interaction. */
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>
enum { N=240*272 };
static uint32_t src[N],back[N],front[N],ts,dirty,inject;
static void after_copy(void){
    if(inject==1) ++ts;
    if(inject==2) dirty=1;
    if(inject==3) src[N-1]^=1;
    if(inject==4) src[1920+120]^=1;
}
#define ASUKA_OS3_HOST_TEST 1
#define CP_TICK() 1u
#define CP_TS() ts
#define CP_DIRTY() dirty
#define CP_TEST_AFTER_COPY() after_copy()
#include "projection_guard.h"
static int attempt(void){return cp_copy(back,src,front,N,ts);}
int main(void){
    cp_reset();
    memset(src,0x55,sizeof src);
    assert(cp_copy(front,src,NULL,N,0));
    memset(back,0x11,sizeof back);
    assert(!attempt() && cp_stats.duplicate==1 && back[0]==0x11111111u);
    for(inject=1;inject<=4;inject++){
        dirty=0;
        memset(src,0x77,sizeof src);
        assert(!attempt() && cp_stats.races==inject && front[0]==0x55555555u);
    }
    inject=dirty=0;
    for(int y=248;y<272;y++)memset(src+y*240,0,960);
    assert(!attempt() && cp_confirm && cp_stats.stripes==1);
    assert(attempt() && !cp_confirm && !memcmp(back,src,sizeof back));
    memset(src,0x55,sizeof src);
    for(int y=168;y<184;y++)memset(src+y*240+60,0,400);
    assert(!attempt() && cp_stats.stripes==2);
    memset(src,0x55,sizeof src);
    assert(!attempt() && !cp_confirm);
    memset(src,0,sizeof src);
    assert(!attempt() && attempt() && !memcmp(back,src,sizeof src));
    assert(!cp_copy(back,src,front,N-1,ts));
    for(int i=0;i<500;i++)cp_count(&cp_stats.shown);
    assert(cp_stats.shown==255);
    /* Direct VE callback copy path: zero-race, duplicate skip, black-band guard */
    cp_reset();
    cp_stats=(ProjectionStats){0};
    memset(src,0x33,sizeof src);
    assert(cp_copy_direct(front,src,NULL,N)==1 && front[0]==0x33333333u);
    assert(cp_copy_direct(back,src,front,N)==0 && cp_stats.duplicate==1);
    for(int y=248;y<272;y++)memset(src+y*240,0,960);
    assert(cp_copy_direct(back,src,front,N)==0 && cp_confirm && cp_stats.stripes==1);
    assert(cp_copy_direct(back,src,front,N)==1 && !cp_confirm && !memcmp(back,src,sizeof back));
    puts("PASS timestamp/dirty/tail/interior races, direct VE copy, duplicate, band, local block, persistent black, bounds and counter saturation");
    return 0;
}
