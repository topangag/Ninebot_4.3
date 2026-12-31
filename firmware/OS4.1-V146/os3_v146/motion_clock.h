#pragma once
#include <stdint.h>
/* Bound idle latency and do not sleep through the stock poll deadline. */
static inline unsigned idle_cap(unsigned elapsed){
    return elapsed>=301u?1u:elapsed>289u?301u-elapsed:12u;
}
/* Time units are 1/60 ms. Use unsigned deltas for RT tick rollover.
   Discard missed intervals, never queue catch-up frames. */
typedef struct { uint32_t last, credit; } MotionClock;
static inline unsigned motion_wait(const MotionClock *c, unsigned now) {
    unsigned dt=now-c->last;
    if(dt>=17u)return 0;
    unsigned elapsed=dt*60u+c->credit;
    return elapsed>=1000u?0u:(1059u-elapsed)/60u;
}
static inline void motion_commit(MotionClock *c,unsigned now,int reset) {
    unsigned dt=now-c->last;
    unsigned a=c->credit+dt*60u;
    c->credit=(reset || dt>32u || a<1000u || a>=1240u)?0u:a-1000u;
    c->last=now;
}
