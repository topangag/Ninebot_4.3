#pragma once
#include <stdint.h>
#define ASUKA_SHIFT_MS 224u
/* Use a measured interval, snap on start/stop and after long gaps. */
static int speed_step_x16(int old,int kmh,uint32_t dt,int reset) {
    int target=kmh*16;
    if (reset || old<=0 || !kmh || dt>=100u) return target;
    int diff=target-old;
    if (!dt || !diff) return old;
    int delta=diff*(int)dt/(int)(32u+dt);
    return old+(delta?delta:(diff>0?1:-1));
}
static int rim_index(uint32_t age) {
    return age<ASUKA_SHIFT_MS ? (int)(age/16u) : -1;
}
