#pragma once
#include <stdint.h>
/* ROMFS entries are aligned to 16 bytes within the 2 MiB theme cap.
 * Keep large static backgrounds on the full header-validation path. */
static inline uint32_t theme_index_pack(uint32_t off,uint32_t size,uint32_t limit,int icon){
    if(!off || (off&15u) || off>=2097152u || off>=limit || limit-off<32u) return 0;
    if(size>32767u || (icon && size>16384u) || size>limit-off-32u) size=0;
    return (size<<17)|(off>>4);
}
static inline uint32_t theme_index_off(uint32_t entry){return (entry&0x1ffffu)<<4;}
static inline uint32_t theme_index_bytes(uint32_t entry){return entry>>17;}
