#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#define N3_THEME_HOST_TEST 1
#define ASUKA_OS3_HOST_TEST 1
#include "router.h"
#include "theme_engine.h"
int main(void) {
    for(int dt=8;dt<=32;dt*=2){
        reset_all();
        mios_fx_reset();
        unsigned changes=0, moves=0, last=0;
        int x=24;
        for(unsigned t=0;t<1600;t+=dt){
            mios_fx_tick(t, dt, 0, 5, 0, t<800);
            for(int i=1;i<=4;i++){
                ThemeResolvedState st={0,255,0,i<=2?24:352, i%2?44:172,7,0};
                mios_fx_apply(i,&st,t,0);
                unsigned a=st.vis?st.opa:0;
                if(i==1){
                    changes+=a!=last;
                    moves+=a && x!=st.x;
                    x=st.x; last=a;
                }
                assert(a==last);
                if(t>=600 && t<800) assert(a==255);
                if(t>=1400) assert(!a);
            }
        }
        printf("dt=%d ms, opacity transitions=%u, visible moves=%u\n",dt,changes,moves);
#ifdef CHECK_V122
        assert(changes<=30 && !moves);
#endif
    }
}
