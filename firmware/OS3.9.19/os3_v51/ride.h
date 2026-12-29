#pragma once
#include <stdint.h>
static int ride_badge(int park,int reverse,int valid,int moving) {
    return reverse==1?7:valid && !moving && park==1?6:-1;
}
