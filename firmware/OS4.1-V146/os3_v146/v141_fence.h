#pragma once
#include <stdint.h>
/* Stock 1945 driver RAM, not MMIO. WAIT sets this word at 400a12d6;
 * DE IRQ bit 0 clears it at 400a103e before signalling the wait queue.
 * A late wake may leave a queued token for the NEXT WAIT. Check the word
 * even on a zero return. Never clear it, synthesize an IRQ or spin here. */
#ifndef V141_IRQ_WORD
#define V141_IRQ_WORD (*(volatile const uint32_t *)0x403c9a54u)
#endif
static __attribute__((noinline)) uint32_t v141_pending(void){return V141_IRQ_WORD;}
/* GUI context only. Counters are sampled in the existing bounded LOG2 group. */
static uint32_t vs_early, vs_defers, vs_peak_ms, vs_late;
static uint32_t vs_since;
static uint8_t vs_holding;
static inline int v141_defer(uint32_t now){
    if(v141_pending()){
        if(!vs_holding){vs_since=now;vs_holding=1;}
        ++vs_defers;
        return 1;
    }
    if(vs_holding){
        uint32_t elapsed=now-vs_since;
        if(elapsed>vs_peak_ms)vs_peak_ms=elapsed;
        ++vs_late;
        vs_holding=0;
    }
    return 0;
}
