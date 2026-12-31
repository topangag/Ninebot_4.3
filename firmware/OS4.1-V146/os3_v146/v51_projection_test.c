#include <stdint.h>
#include <stdio.h>
#include <assert.h>
static unsigned allocations, releases;
static uint32_t pool[]={0,0x40700000,0,0x40800000};
static uint32_t alloc(unsigned n){assert(n==261120);return allocations<4?pool[allocations++]:0;}
#define ASUKA_OS3_HOST_TEST 1
#define asuka_mpp_phy_alloc(n) alloc(n)
#define asuka_mpp_phy_free(p) (++releases)
#include "de_dual_layer.h"
int main(void){
    pp_retry_start(0xfffffff0u);
    assert(!asuka_de_pp_ensure(261120));
    cp_valid=1;
    assert(!pp_upgrade(233));
    assert(pp_upgrade(234) && g_de_dual.pp_mode==1 && !cp_valid);
    assert(asuka_de_vi_present_rgb565(pool[1],480,272,1)<0);
    cp_valid=1;
    de_set(DE_WRITING); assert(!pp_upgrade(734));
    de_set(DE_CLOSED); de_sync_pending=1; assert(!pp_upgrade(734));
    de_sync_pending=0;
    assert(pp_upgrade(734) && cp_valid && g_de_dual.pp_mode==2);
    assert(g_de_dual.pp_buf[0]==pool[1] && g_de_dual.pp_buf[1]==pool[3]);
    assert(asuka_de_retire() && releases==2);
    pp_retry_start(0);
    for(unsigned i=1;i<30;i++)assert(!pp_upgrade(i*9000));
    assert(pp_retries==6 && !cp_valid);
    puts("PASS CMA 0/1/2, wrap, DMA interlock, release, retry cap");
}