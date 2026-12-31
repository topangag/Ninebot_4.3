/* GUI only. The GE copy engine transports pairs of bytes without color
 * conversion. Alpha and packed I4 indices remain intact. Never DMA into
 * LVGL's draw buffer, the phone receive buffer or a scanout surface. */
#include "fx_layout.h"
enum { COVER, VINYL, EQ, WAVE, SWITCH, QUICK, SPEED_BARS, FX_COUNT };
typedef struct { lv_obj_t *o; LvImgDsc d; uint32_t gen; uint8_t frame; } Fx;
typedef struct {
    Fx slot[FX_COUNT];
    uint32_t generation,scene;
    uint8_t data[] __attribute__((aligned(32)));
} FxPool;
/* Only one scene can draw at a time. Keep atlas and destinations disjoint.
 * The first destination doubles as read scratch before any image is bound. */
typedef struct { uint8_t atlas[63872]; uint32_t live[72*52],cover[64*52],disc[112*68],eq[24*14]; } FxMusic;
typedef struct { uint8_t atlas[40896]; uint32_t plate[16+152*36/4],knob[24*12]; } FxMenu;
typedef struct { uint32_t bars[112*40],speed[112*24]; } FxTrip;
_Static_assert(FX_M_BYTES<=sizeof(((FxMusic*)0)->live) && FX_Q_BYTES<=sizeof(((FxMenu*)0)->plate),"FX scratch");
_Static_assert(FX_M_BYTES%6==0 && FX_Q_BYTES%6==0,"complete FX runs");
_Static_assert(__builtin_offsetof(FxPool,data)%32==0,"aligned FX data");
enum { FX_MUSIC, FX_MENU, FX_TRIP };
static FxPool *fx;
static uintptr_t fx_raw;
#ifndef ASUKA_RT_HEAP
static lv_obj_t *fx_obj[FX_COUNT];
#endif
static __attribute__((noinline)) void fx_zero(void *p,unsigned n){
    for(unsigned i=0;i<n;i++)((volatile uint8_t*)p)[i]=0;
}
static __attribute__((noinline)) void fx_hide(unsigned id){
    if(fx_obj[id])place(fx_obj[id],500,0);
}
static __attribute__((noinline)) void fx_release(void){
    if(!fx)return;
    for(unsigned i=0;i<FX_COUNT;i++){
        Fx *s=&fx->slot[i];
        if(s->o){
            fx_hide(i);
            lv_image_set_src(s->o,NULL);
            if(lv_image_get_src(s->o)==&s->d)return;
            lv_image_cache_drop(&s->d);
            s->o=NULL;
        }
    }
    if(fx_err!=ASUKA_GE_ERR_TIMEOUT && fx_err!=ASUKA_GE_ERR_QUARANTINE)PP_FREE(fx_raw);
    fx=NULL;
}
static __attribute__((noinline)) int fx_read_romfs(int off, void *dst, unsigned sz) {
    int fd = n3_posix_open(ASUKA_ROMFS_FILE, N3_O_RDONLY, 0);
    if (fd < 0) return 0;
    int ok = n3_posix_lseek(fd, off, 0) == off && n3_posix_read(fd, dst, sz) == (int)sz;
    n3_posix_close(fd);
    return ok;
}
static int fx_unpack(uint8_t *data,unsigned scene){
    int menu=scene==FX_MENU;
    int off=FX_OFF+(menu?FX_M_BYTES:0);
    unsigned size=menu?FX_Q_BYTES:FX_M_BYTES;
    unsigned bytes=menu?sizeof(((FxMenu*)0)->atlas):sizeof(((FxMusic*)0)->atlas);
    uint8_t *src=data+bytes;
    if(!fx_read_romfs(off,src,size))return 0;
    uint32_t *dst=(uint32_t*)data;
    unsigned remaining=bytes/4;
    for(unsigned i=0;i<size;i+=6){
        const uint8_t *p=src+i;
        unsigned run=p[0]+256u*p[1];
        if(!run || run>remaining)return 0;
        uint32_t word;
        __builtin_memcpy(&word,p+2,4);
        remaining-=run;
        while(run--)*dst++=word;
    }
    if(remaining || theme_crc32(data,bytes)!=(menu?FX_Q_CRC:FX_M_CRC))return 0;
    fx_zero(src,menu?64:sizeof(((FxMusic*)0)->live));
    asuka_ge2d_dcache_span((uintptr_t)data,bytes);
    return 1;
}
static __attribute__((noinline)) int fx_init(unsigned scene){
    if(fx && fx->scene==scene)return 1;
    if(fx){fx_release();if(fx)return 0;}
    unsigned n=sizeof(FxPool)+32+(scene==FX_MUSIC?sizeof(FxMusic):
        scene==FX_MENU?sizeof(FxMenu):sizeof(FxTrip));
#ifdef PP_OK
    if(!PP_OK(0,n+524288u,n+262144u))return 0;
#else
    uint32_t q[4]={0};
    if(!pp_info(0,q)||q[2]<n+524288||q[3]<n+262144)return 0;
#endif
    uintptr_t raw=PP_MALLOC(n);
    if(!raw)return 0;
#ifndef FX_TEST
    if(raw<0x404ac52cu||raw>0x40660000u-n){PP_FREE(raw);return 0;}
#endif
    FxPool *p=(FxPool *)((raw+31)&~(uintptr_t)31);
    if(scene!=FX_TRIP && !fx_unpack(p->data,scene)){
        PP_FREE(raw);fx_err=32;return 0;
    }
    fx_zero(p,sizeof(FxPool));
    p->scene=scene;
    fx_raw=raw;fx=p;
    return 1;
}
/* Budget the small bar fills as a group. A short bar or late frame
 * stays on CPU. The counter reflects bar interiors, never canvas clears. */
static unsigned fx_bar_left,fx_bar_start;
static int fx_bar(uint32_t *p,unsigned x,unsigned y,unsigned h,uint32_t c){
    if(h<4 || !fx_bar_left || fx_err || asuka_ge2d_now_ms()-fx_bar_start>=2)return 0;
    --fx_bar_left;
    AsukaGe2dOpDesc d;
    fx_zero(&d,sizeof d);
    d.op=ASUKA_GE_OP_FILL_ARGB;d.dst_ptr=p;d.dst_stride=448;
    d.dst_x=x;d.dst_y=y;d.dst_w=5;d.dst_h=h;d.color=c;
    unsigned rc=asuka_ge2d_sched_submit(ASUKA_GE_CLIENT_FX,&d);
    if(rc){if(rc!=ASUKA_GE_ERR_BUSY)fx_err=rc;return -1;}
    ++fx_ok[WAVE];
    p+=y*112+x;
    p[0]=p[4]=p[(h-1)*112]=p[(h-1)*112+4]=0;
    return 1;
}
static __attribute__((noinline)) int fx_draw(unsigned id,unsigned frame,int x,int y,unsigned color){
    /* Width is in LVGL pixels. The engine only sees even byte counts. */
    static const struct {uint16_t w,h,offset32,src32,stride,scene;} spec[]={
#define F(T,G,a,w,h,b,s) {w,h,__builtin_offsetof(T,a)/32,b/32,s,G}
        F(FxMusic,FX_MUSIC,cover,64,52,0,288),F(FxMusic,FX_MUSIC,disc,112,68,14976,640),
        F(FxMusic,FX_MUSIC,eq,24,14,58496,96),F(FxTrip,FX_TRIP,bars,112,40,0,0),
        F(FxMenu,FX_MENU,knob,24,12,0,96),F(FxMenu,FX_MENU,plate,304,36,8064,152),
        F(FxTrip,FX_TRIP,speed,112,24,0,0)
#undef F
    };
    lv_obj_t *o=fx_obj[id];
    if(!o||fx_err||g_was_proj||g_ota_visible||critical_hot||de_state()!=DE_CLOSED||
       !asuka_ge2d_sched_can_run(ASUKA_GE_CLIENT_FX,31)||!fx_init(spec[id].scene))goto fail;
    const typeof(*spec) *t=&spec[id];
    Fx *s=&fx->slot[id];
    uint32_t *dst=(uint32_t *)(fx->data+t->offset32*32);
    int plate=id==QUICK;
    if(t->stride && s->o && s->frame==(uint8_t)frame && (plate || s->gen==color)){
        if(plate && s->gen!=color){dst[2]=0xff000000u|color;s->gen=color;lv_obj_invalidate(o);}
        goto show;
    }
    unsigned stride=plate?152:t->w*4;
    AsukaGe2dOpDesc d;
    fx_zero(&d,sizeof d);
    d.dst_ptr=dst+(plate?16:0);d.dst_stride=stride;d.dst_h=t->h;
    d.dst_w=t->stride?stride/2:t->w;
    d.op=t->stride?ASUKA_GE_OP_BITBLT:ASUKA_GE_OP_FILL_ARGB;
    if(t->stride){
        d.src_ptr=fx->data+t->src32*32;d.src_stride=t->stride;
        d.src_fmt=ASUKA_GE_FMT_RGB565;
        d.ck_en=ASUKA_GE_FL_SRC_CLEAN;
        if(id==COVER){
            if(color){
                if(fx->generation!=color){
                    const uint16_t *c=(const uint16_t*)g_meta.cover_rgb565;
                    for(int j=0;j<51;j++)for(int i=0;i<51;i++)
                        ((FxMusic*)fx->data)->live[j*72+8+i]=asuka_rgb565_to_argb8888(*c++);
                    fx->generation=color;
                }
                d.src_ptr=((FxMusic*)fx->data)->live;
                d.ck_en=0u;
            }
            d.src_x=(8-frame)*2;
        }else if(id==VINYL)d.src_x=(44-frame)*2;
        else d.src_y=frame*t->h;
    }
    unsigned rc=asuka_ge2d_sched_submit(ASUKA_GE_CLIENT_FX,&d);
    if(rc){
        if(rc!=ASUKA_GE_ERR_BUSY)fx_err=rc;
        goto fail;
    }
    if(plate){dst[1]=0xff1c2e43u;dst[2]=0xff000000u|color;}
    s->frame=(uint8_t)frame;s->gen=color;
    if(!s->o){
        s->d=(LvImgDsc){plate?0x919u:0x1019u,t->w,t->h,stride,0,stride*t->h+(plate?64:0),dst,NULL};
        lv_image_set_src(o,&s->d);
        if(lv_image_get_src(o)!=&s->d)goto fail;
        s->o=o;
    }
    lv_obj_invalidate(o);
    if(t->stride)++fx_ok[id];
show:
    place(o,x,y);
    return 1;
fail:
    fx_hide(id);++fx_skip;return 0;
}