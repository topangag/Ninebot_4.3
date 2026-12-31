#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#define ASUKA_OS3_HOST_TEST 1
#define PP_MEM_TEST 1
static unsigned cma,contig,sys,post,mallocs,frees,allocs,releases,blocked,bad;
static int info(int k,uint32_t *q){
    q[0]=1572864;q[2]=k?cma:sys;
    q[3]=k?contig:(mallocs>frees?post:(contig==166264?348*1024:sys));
    return 0;
}
static unsigned allocate(unsigned n){
    assert(n==261120 && cma>262144 && contig>=262144);
    cma-=262168;contig=cma;return 0x40700000u+(allocs++%2)*0x40000u;
}
static unsigned fallback(unsigned n){
    assert(n==261152);mallocs++;sys-=n+24;return bad?0x4065fff0u:0x40501234u;
}
static void release(unsigned p){assert(p==(bad?0x4065fff0u:0x40501234u));++frees;sys+=261176;}
#define PP_QUERY(k,q) info(k,q)
#define PP_MALLOC(n) fallback(n)
#define PP_FREE(p) release(p)
#define asuka_mpp_phy_alloc(n) allocate(n)
#define asuka_mpp_phy_free(p) (++releases)
#define OS38_WAIT() blocked
#include "de_dual_layer.h"
int main(void){
    cma=contig=1026392;sys=986092;post=620000;
    assert(asuka_de_pp_ensure(261120) && g_de_dual.pp_mode==2 && !mallocs);
    assert(asuka_de_retire() && releases==2);
    for(int i=0;i<1000;i++){
        cma=contig=410944;
        assert(asuka_de_pp_ensure(261120) && g_de_dual.pp_mode==2 && pp_sys_frame==0x40501240);
        pp_sample(3,1000,0);assert((pp_trace[3][5]>>16&7)==6);
        de_set(DE_WRITING);assert(!asuka_de_retire() && mallocs==frees+1);
        de_set(DE_READY);de_sync_pending=blocked=1;
        assert(!asuka_de_retire() && pp_sys_raw);
        blocked=0;assert(asuka_de_retire() && !pp_sys_raw && frees==mallocs);
    }
    cma=contig=410944;sys=680000;
    assert(asuka_de_pp_ensure(261120) && g_de_dual.pp_mode==1 && !pp_sys_frame);
    pp_retry_start(0);sys=986092;post=100000;
    assert(!pp_upgrade(250) && mallocs==frees);
    post=620000;bad=1;assert(!pp_upgrade(750) && mallocs==frees);
    bad=0;assert(pp_upgrade(1750) && g_de_dual.pp_mode==2);
    assert(asuka_de_retire() && mallocs==frees && releases==allocs);
    /* V73 cleanup: CMA fragmented, system free 710 KiB, largest 348 KiB.
     * Post-allocation contiguity is unknown in the log. Exercise both outcomes. */
    cma=311468;contig=166264;sys=710*1024;post=300*1024;
    pp_fb_idle_defer=1;
    assert(asuka_de_pp_ensure(261120) && g_de_dual.pp_mode==1 && pp_sys_frame==g_de_dual.pp_buf[0]);
    assert(asuka_de_retire() && sys==710*1024 && mallocs==frees);
    post=110*1024;
    assert(!asuka_de_pp_ensure(261120) && !pp_sys_raw && mallocs==frees);
    assert(asuka_de_retire());
    sys=610*1024;cma=400000;contig=200000;
    assert(!asuka_de_pp_ensure(261120) && pp_reason==6 && releases==allocs && mallocs==frees);
    assert(asuka_de_retire());
    for(unsigned i=0;i<2;i++){
        pp_watch_start(0xffffff00u);
        cma=contig=311492;sys=(691+2*i)*1024;post=300*1024;
        assert(asuka_de_pp_ensure(261120) && g_de_dual.pp_mode==2 && pp_sys_raw);
        assert(!pp_watch(0xffffff00u));
        assert(pp_low_free==sys && pp_low_max==post);
        if(i)post=110*1024;else sys=350*1024;
        assert(!pp_watch(300) && pp_watch(744) && pp_hold==1);
        assert(asuka_de_retire() && !pp_sys_raw);
        sys=986092;post=300*1024;cma=contig=311492;
        assert(asuka_de_pp_ensure(261120) && g_de_dual.pp_mode==1);
        assert(asuka_de_retire());
    }
    pp_hold=0;pp_fb_idle_defer=1;
    sys=678624; cma=311468;contig=181924;
    pp_retry_start(345400);
    assert(!asuka_de_pp_ensure(261120) && pp_reason==6);
    assert(!pp_upgrade(345500) && pp_retries==0);
    assert(!pp_upgrade(345650) && pp_retries==1);
    contig=311468;
    de_set(DE_WRITING);assert(!pp_upgrade(345800));
    de_set(DE_CLOSED);assert(pp_upgrade(345800) && g_de_dual.pp_mode==1);
    assert(asuka_de_retire() && releases==allocs);
    puts("PASS 1000 mixed frame cycles, ownership, low heap, fragmented CMA and rollback");
}
