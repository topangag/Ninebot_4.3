#pragma once
/* One synchronous builder, two independent LVGL source lifetimes. Only
 * full-screen RGB565 sources are accepted. Stock LVGL owns scanout. */
typedef struct {
    lv_obj_t *group,*img[A_PARTS];
    LvImgDsc desc[A_PARTS];
    amm_token pin[A_PARTS];
    amm_handle held;
    unsigned n;
} LayerSet;
typedef struct { Arena pool; LayerSet set[2]; } RuntimeAMM;
_Static_assert(sizeof(RuntimeAMM)<=6144,"AMM metadata budget");
#ifdef AMM_PORT
_Static_assert(sizeof(AmControl)+sizeof(RuntimeAMM)<=6144,"AMM total budget");
_Static_assert(__builtin_offsetof(Arena,used)==924,"QEMU audit offset");
#endif
static LayerSet *layer(unsigned i){return ((RuntimeAMM*)arena)->set+i;}
static void init_amm(void){
    RuntimeAMM *m=(RuntimeAMM*)(uintptr_t)PP_MALLOC(sizeof(*m));
    if(m){fx_zero(m,sizeof(*m));arena=&m->pool;}
}
static int make_group(unsigned i,lv_obj_t *parent){
    LayerSet *v=layer(i);
    if(!v->group && parent)v->group=mk_b(parent,500,0,480,272,0,0,0);
    return v->group!=NULL;
}
static int detach(LayerSet *v){
    if(!v->n)return 1;
    hide_obj(v->group);
    for(unsigned i=0;i<v->n;i++){
        clear_img(v->img[i]);
        if(lv_image_get_src(v->img[i])==v->desc+i)return 0;
        lv_image_cache_drop(v->desc+i);
    }
    while(v->n)amm_unmap(v->pin[--v->n]);
    if(v->held){amm_release(v->held);v->held=0;}
    return 1;
}
amm_status amm_begin(uint32_t scene,uint32_t deadline,amm_frame *out){
    if(!out)return AMM_INVALID;
    *out=0;
    if(!arena || scene>1)return AMM_UNSUPPORTED;
    if(arena->active || layer(scene)->n)return AMM_BUSY;
    if(arena->frame==0xffffffffu)return AMM_LIMIT;
    arena->epoch=scene;arena->deadline=deadline;
    *out=arena->active=++arena->frame;return AMM_OK;
}
amm_status amm_blit(amm_frame f,amm_handle h,const amm_rect *r){
    if(!arena || !f || f!=arena->active)return expired();
    Surface *s=lookup(h);
    if(!s || !s->refs)return expired();
    if(arena->src || !r || r->src_x || r->src_y || r->dst_x || r->dst_y ||
       r->width!=480 || r->height!=272 || !s->screen)return AMM_UNSUPPORTED;
    amm_status rc=amm_retain(h);
    if(!rc)arena->src=h;
    return rc;
}
amm_status amm_abort(amm_frame f){
    if(!arena || !f || f!=arena->active)return expired();
    if(arena->src)amm_release(arena->src);
    arena->src=arena->active=0;return AMM_OK;
}
void amm_tick(uint32_t now,uint32_t budget){
    if(arena && arena->active && (int32_t)(now-arena->deadline)>=0)amm_abort(arena->active);
    (void)budget;
}
amm_status amm_commit(amm_frame f){
    if(!arena || !f || arena->active!=f)return expired();
    LayerSet *v=layer(arena->epoch);
    if(!arena->src || !v->group || v->n)return AMM_INVALID;
    if(!mrp_mode || !g_mem_reclaim_on || g_ota_visible || g_offchg_active ||
       g_was_proj || am_display_busy)return AMM_BUSY;
    unsigned off=0;
    while(off<261120){
        unsigned i=v->n;
        if(!v->img[i])v->img[i]=mk_img_h(v->group);
        amm_span span;
        if(!v->img[i] || amm_map(arena->src,off,AMM_READ,&span))goto bad;
        v->pin[v->n++]=span.lease;
        asuka_dcache_clean((uintptr_t)span.data,span.length);
        v->desc[i]=(LvImgDsc){0x1219u,480,span.length/960,960,0,span.length,span.data,NULL};
        lv_image_set_src(v->img[i],v->desc+i);
        if(lv_image_get_src(v->img[i])!=v->desc+i)goto bad;
        place(v->img[i],0,off/960);
        off+=span.length;
    }
    if((int32_t)(N3_RT_TICK_MS-arena->deadline)>=0){
        detach(v);return AMM_TIMEOUT;
    }
    v->held=arena->src;
    arena->src=arena->active=0;
    arena->ok[arena->epoch]++;
    return AMM_OK;
bad:
    detach(v);return AMM_FAULT;
}
static amm_handle screen_new(unsigned owner){
    amm_request req={261120,960,480,272,owner,AMM_RGB565,AMM_ROW_SPANS,A_PARTS};
    amm_handle h;
    if(amm_create(&req,&h))return 0;
    return h;
}
static int publish_screen(unsigned owner,amm_handle h,uint32_t until){
    amm_frame f=0;
    const amm_rect rect={0,0,0,0,480,272};
    int ok=!amm_seal(h) && !amm_begin(owner,until,&f) &&
           !amm_blit(f,h,&rect) && !amm_commit(f);
    if(!ok && f)amm_abort(f);
    amm_release(h);
    return ok;
}