#pragma once
#include <stdint.h>
/* Target cadence in thousandths of a frame. Retain sub-ms phase only;
 * a stall must not queue a burst of full-screen work. */
typedef struct {uint32_t last,phase;} HomeClock;
static inline unsigned home_wait(const HomeClock *c,unsigned now,unsigned fps){
    unsigned dt=now-c->last;
    if(dt>=1000u)return 0;
    unsigned credit=c->phase+dt*fps;
    return credit>=1000u?0u:(1000u-credit+fps-1u)/fps;
}
static inline void home_commit(HomeClock *c,unsigned now,unsigned fps,int first){
    unsigned dt=now-c->last;
    unsigned credit=c->phase+dt*fps;
    c->phase=first || dt>=1000u || credit>=1000u+fps*2u ? fps-1u : credit%1000u;
    c->last=now;
}
static inline unsigned home_delay(unsigned due,unsigned spent){
    return due>spent?due-spent:1u;
}
