#pragma once
#include <stdint.h>
typedef struct { uint32_t last, phase, budget; } FrameClock;
/* Source time and presentation budget are independent. No catch-up queue. */
static unsigned advance_wall(FrameClock *c, uint32_t now, unsigned source,
                             unsigned cap, int paused, unsigned count, unsigned current) {
    uint32_t dt=now-c->last;
    c->last=now;
    if (dt>1000u) {c->phase=c->budget=0; return current;}
    c->phase+=dt*source;
    c->budget+=dt*(cap && cap<source?cap:source);
    if(paused || c->budget<1000u) return current;
    c->budget%=1000u;
    unsigned steps=c->phase/1000u;
    c->phase%=1000u;
    return (current+steps)%count;
}
