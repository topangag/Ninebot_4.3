#pragma once
#include "glow_lut.h"
/* Only the built-in 160x48 tile uses this path. No decoder or borrowed surfaces. */
static void glow_render(uint16_t *dst, unsigned phase){
    unsigned p=phase%24u;
    unsigned pulse=pulse_q8[p<=12u?p:24u-p];
    for(unsigned y=0;y<48;y++){
        unsigned cy=(y==30u||y==31u)?256u:core_y[y];
        unsigned sy=skirt_y[y]+67u;
        unsigned gain=(pulse*cy+128)>>8;
        for(unsigned x=0;x<80;x++){
            unsigned cx=(x>=78u)?256u:core_x[x];
            unsigned value=(skirt_x[x]*sy+cx*gain+128)>>8;
            /* Fixed spatial dither, shared by all phases. */
            unsigned noise=((x*73+y*157+x*y*19)&255)*6;
            unsigned r=(value*212+(noise<<8))>>19;
            unsigned g=(value*241+(noise<<7))>>18;
            unsigned b=(value*269+(noise<<8))>>19;
            dst[x]=dst[159-x]=(uint16_t)((r<<11)|(g<<5)|b);
        }
        dst+=160;
    }
}
#ifndef GLOW_RENDER_ONLY
#ifdef AMM_PORT
#define glow_raw (g_misc_p->glow_base)
#define glow_img (g_misc_p->glow_pair)
#else
static uintptr_t glow_raw;
static LvImgDsc glow_img[2];
#endif
#ifdef AMM_PORT
static int amm_pair_new(void);
static void amm_pair_drop(void);
static uintptr_t amm_pair_addr(unsigned i);
#else
#define amm_pair_new() 0
#define amm_pair_drop() ((void)0)
#define amm_pair_addr(i) 0
#endif
#define GLOW_SEGMENTED 1u /* heap addresses are aligned and never 1 */
static volatile unsigned glow_frames;
static void glow_release(lv_obj_t *obj){
    if(!glow_raw)return;
    const void *src=obj?lv_image_get_src(obj):NULL;
    if(src==&glow_img[0]||src==&glow_img[1])return;
    for(unsigned i=0;i<2;i++){
        lv_image_cache_drop(&glow_img[i]);
        glow_img[i].data=NULL;
    }
    if(glow_raw==GLOW_SEGMENTED)amm_pair_drop();
    else PP_FREE(glow_raw);
    glow_raw=0;
}
static int glow_bind(lv_obj_t *obj,unsigned phase){
    if(!glow_raw){
        glow_raw=amm_pair_new()?GLOW_SEGMENTED:(uintptr_t)PP_MALLOC(30720u+31u);
        if(!glow_raw)return 0;
    }
    unsigned i=lv_image_get_src(obj)==&glow_img[0];
    LvImgDsc *d=&glow_img[i];
    uintptr_t addr=glow_raw==GLOW_SEGMENTED?amm_pair_addr(i):((glow_raw+31u)&~(uintptr_t)31u)+i*15360u;
    lv_image_cache_drop(d);
    glow_render((uint16_t*)addr,phase);
    asuka_dcache_clean(addr,15360u);
    *d=(LvImgDsc){0x1219u,160,48,320,0,15360,(const void*)addr,NULL};
    lv_image_set_src(obj,d);
    if(lv_image_get_src(obj)!=d)return 0;
    glow_frames++;
    return 1;
}
#endif
