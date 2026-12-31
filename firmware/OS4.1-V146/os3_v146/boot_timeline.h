#pragma once
#include <stdint.h>
/* A slow decode cannot consume the next frame. Bound total cover time if VE stalls. */
static inline int boot_next(uint32_t ms,uint32_t held,int shown,unsigned frames,unsigned fps){
    if(!frames || frames>60 || !fps) return -2;
    if(shown<0) return ms<500u?0:-2;
    unsigned duration=(frames*1000u+fps-1u)/fps+160u;
    if(ms>=duration+1200u) return -2;
    unsigned next=(unsigned)shown+1u;
    if(ms*frames<next*duration || held<16u) return -1;
    if(next>=frames) return held*frames>=duration?-2:-1;
    return (int)next;
}
