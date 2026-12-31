#include <assert.h>
#include <stdio.h>
#include "ride.h"
#include "cadence.h"
#include "home_rate.h"
static uint16_t pixels[480*272];
int main(void){
    for(unsigned fps=1;fps<=60;fps++){
        FrameClock c={0}; unsigned idx=0,n=0;
        for(unsigned t=1;t<=10000;t++){
            unsigned next=advance_wall(&c,t,fps,60,0,120,idx);
            n+=next!=idx;idx=next;
        }
        assert(n==10*fps);
    }
    FrameClock c={0};
    assert(advance_wall(&c,500,60,30,0,120,0)==30);
    assert(advance_wall(&c,501,60,30,0,120,30)==30);
    assert(advance_wall(&c,600,60,30,1,120,30)==30);
    assert(advance_wall(&c,700,60,30,0,120,30)==42);
    assert(ride_badge(1,0,1,0)==6);
    assert(ride_badge(1,1,1,0)==7);
    assert(ride_badge(0,1,1,1)==7);
    assert(ride_badge(0,0,1,1)==-1);
    assert(ride_badge(1,0,0,0)==-1);
    assert(ride_badge(1,0,1,1)==-1);
    for(unsigned fps=30;fps<=61;fps++){
        unsigned word=0x4e330001u|(fps<<8);
        for(unsigned i=0;i<32;i++)for(unsigned y=200;y<=248;y+=24)
            pixels[y*480+i*15+7]=word&(1u<<(31-i))?65535:0;
        assert(decode_rate_card(pixels)==((fps==30||fps==60)?word:0));
        assert(!rate_pair(word,1,0)); assert(!rate_pair(word,2,1)); assert(rate_pair(word,3,1));
    }
    puts("PASS fractional timing, late frames, hold, gear and rate card");
}
