#include <stdio.h>
#include <assert.h>
#include "motion_clock.h"
int main(void){
 for(unsigned load=0;load<=24;load++){
    unsigned t=0xfffffc00u, start=t,n=0,min=100,max=0;
    MotionClock c={0};
    motion_commit(&c,t,1);
    while(t-start<600000u){
        unsigned stay=motion_wait(&c,t);
        if(!stay){
            unsigned dt=t-c.last;
            if(dt<min)min=dt;
            if(dt>max)max=dt;
            motion_commit(&c,t,0);
            ++n;
            t+=load;
        }
        stay=motion_wait(&c,t);
        t+=stay==0?1:stay>4?4:stay;
    }
    printf("load %u ms, frames %u, intervals %u..%u ms\n",load,n,min,max);
    if(load>=16){assert(min==17 && max==load+1 && n==1+(599999-17)/(load+1)); continue;}
    assert(n>=35998 && n<=36001 && min>=16u && max<=17u);
 }
 MotionClock c={0};motion_commit(&c,8900,1);
 motion_commit(&c,9230,0);assert(motion_wait(&c,9230)==17);
 motion_commit(&c,9232,1);assert(motion_wait(&c,9233)==16);
}
