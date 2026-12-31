#pragma once
#include <stdint.h>
/* OS3.9.1: Re-arm intro when transitioning from standby, BT proximity/welcome,
 * password, or off-charging into normal ride power_mode==1. */
static inline int intro_should_rearm(int prev_pmode, int cur_pmode,
                                     int prev_pwd, int cur_pwd,
                                     int prev_offchg, int cur_offchg) {
    if (cur_pmode != 1 || cur_pwd || cur_offchg) return 0;
    return (prev_pmode != 1) || prev_pwd || prev_offchg;
}

/* OS3.9.1: Ignore residual AUTO/wake key during first 450ms before intro starts;
 * once visibly playing, any key interrupts immediately. */
static inline int intro_key_unsafe(uint32_t now, uint32_t power_on_ms,
                                   int is_visible, int key_active) {
    if (!key_active) return 0;
    if (is_visible) return 1;
    return ((now - power_on_ms) >= 450u) ? 1 : 0;
}


enum { INTRO_WAIT, INTRO_RUN, INTRO_CANCEL, INTRO_EXPIRED, INTRO_INTERRUPTED };
static inline int intro_decide(uint32_t age,int visible,int ready,int cancel,int blocked){
    if(cancel) return INTRO_CANCEL;
    if(visible) return ready && !blocked ? INTRO_RUN : INTRO_INTERRUPTED;
    if(age>=5000u) return INTRO_EXPIRED;
    return ready && !blocked ? INTRO_RUN : INTRO_WAIT;
}

/* Model the stock 0x10 page locally, without writing shared VCU properties.
 * Password and off-charge exit are separate, explicit wake boundaries. */
static inline int boot_ride_edge(int prev,int cur,int was_pwd,int pwd,int was_chg,int chg,int consumed){
    return intro_should_rearm(prev,cur,was_pwd,pwd,was_chg,chg) &&
        (!consumed || was_pwd || was_chg);
}
