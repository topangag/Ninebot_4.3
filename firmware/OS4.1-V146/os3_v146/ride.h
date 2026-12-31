#pragma once
#include <stdint.h>
/* Stock 1945 4003820c selects the separate ramp state.
 * Never derive hold from a feature switch, motor power or invalid speed. */
static inline unsigned mios_gear(unsigned g,int rev,int park,int stopped,int ramp){
    return rev?7:park?6:stopped && ramp==1?9:g==6?8:g;
}
static int ride_badge(int park,int reverse,int valid,int moving) {
    return reverse==1?7:valid && !moving && park==1?6:-1;
}
