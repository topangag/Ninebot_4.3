#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
#define AMM_MOCK
#define fx_zero(p,n) memset(p,0,n)
static unsigned next=1000,returns[3],down;
static unsigned native_get(unsigned k,unsigned n){assert(n && k<3);return down?0:++next;}
static void native_put(unsigned k,unsigned p){assert(p && k<3);returns[k]++;}
#include "amm/providers.h"
int main(void){
    static AmControl c;
    down=1;am_start(900,8656);assert(!amc && !am_take(1));
    down=0;unsigned p=PP_MALLOC(40);PP_FREE(p);assert(returns[0]==1);
    amc=&c;
    assert(am_take(1) && am_take(2) && !am_take(1) && am_take(4));
    am_done(4);am_done(2);am_done(1);
    assert(!c.work_busy && c.collisions==1);
    p=PP_MALLOC(40);
    assert(c.live[0]==40 && c.count==1 && c.rec[0].site>=100);
    asuka_mpp_phy_free(p);assert(c.invalid==1 && c.count==1 && !returns[1]);
    PP_FREE(p);PP_FREE(p);assert(c.invalid==2 && returns[0]==2 && !c.count);
    am_put(DEC_HEAP,88);assert(returns[2]==1 && c.foreign==1);
    down=1;assert(!asuka_mpp_phy_alloc(32) && c.failed==1);down=0;
    for(unsigned i=0;i<100;i++){
        unsigned a[TRACK_N];
        for(unsigned j=0;j<TRACK_N;j++)a[j]=am_get(j%2,128,j);
        assert(c.max_count==TRACK_N && c.live[0]+c.live[1]==128*TRACK_N);
        for(unsigned j=0;j<TRACK_N;j++)am_put(j%2,a[j]);
        assert(!c.count && !c.live[0] && !c.live[1]);
    }
    unsigned a[TRACK_N+1];
    for(unsigned j=0;j<=TRACK_N;j++)a[j]=am_get(DEC_HEAP,128,j);
    assert(c.overflow==33 && c.count==TRACK_N-32);
    for(unsigned j=0;j<=TRACK_N;j++)am_put(DEC_HEAP,a[j]);
    assert(!c.count && !c.live[2] && returns[2]==TRACK_N+2);
    puts("PASS provider routing, bootstrap OOM, independent scratch locks, wrong/duplicate free, imported decoder, overflow, 100 cycles");
}