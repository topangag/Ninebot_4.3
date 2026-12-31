#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#define ASUKA_CGOV_HOST_TEST 1
#define MR_GOV 1
static int mr_adaptive(void){return 1;}
static int mr_trim_due(int busy){return 0;}
static void mr_trim_done(void){}
static int asuka_lv_mutex_lock(void*m){return 0;}
static int asuka_lv_mutex_unlock(void*m){return 0;}
static unsigned avail=81920,step,pin;
static int pp_info(int k,uint32_t*q){q[2]=q[3]=avail;return 1;}
#include "cma_cache_gov.h"
static AsukaLvCacheHead cache;
static AsukaLvCacheHead *asuka_cgov_cache_ptr(void){return &cache;}
static uint8_t asuka_lv_cache_evict_one(void*c,void*u){
    if(pin)return 0;
    cache.size-=32768;avail+=step;return 1;
}
int main(void){
    cache.size=524288;
    for(unsigned i=1;i<=3;i++)asuka_cache_tick_pressure(i*500,0);
    printf("unchanged CMA 80 KiB: 3 checks, evicted=%u remaining=%u\n",g_cgov.evict_cnt,cache.size);
#ifdef PREVIOUS
    assert(g_cgov.evict_cnt==14);
#else
    assert(g_cgov.evict_cnt==1);
    step=16384;
    asuka_cache_tick_pressure(2000,0);assert(g_cgov.evict_cnt==3);
    avail=155648;asuka_cache_tick_pressure(2500,0);assert(g_cgov.evict_cnt==4);
    avail=1024;asuka_cache_tick_pressure(3000,1);assert(g_cgov.evict_cnt==4);
    asuka_cache_tick_pressure(3500,0);assert(g_cgov.evict_cnt==8);
    pin=1;asuka_cache_tick_pressure(4000,0);assert(g_cgov.evict_cnt==8);
    puts("PASS moderate, recovered, busy, critical and pinned");
#endif
}
