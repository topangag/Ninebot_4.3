#include <assert.h>
#include <stdio.h>
#include "poll_policy.h"
int main(void){
    for(unsigned age=0;age<5000;age++){
        assert(cp_poll_delay(age+1,1,0,0)==1);
        assert(cp_poll_delay(age+1,1,1,1)==1);
        assert(cp_poll_delay(age+1,0,1,0)==1);
    }
    assert(cp_poll_delay(2,0xfffffffeu,1,0)==3);
    for(unsigned gap=16;gap<=1000;gap=gap==16?33:gap==33?1000:1001){
        unsigned n=0,t=0,late=0,last=1;
        while(t<10000){
            if(t+1-last>=gap){unsigned d=t+1-last-gap; if(d>late)late=d;last+=gap;}
            t+=cp_poll_delay(t+1,last,1,0);++n;
        }
        assert(n<=5000 && late<=3);
        if(gap==16)assert(late==0);
        printf("gap=%u polls=%u/10000 max_extra_ms=%u\n",gap,n,late);
    }
    return 0;
}
