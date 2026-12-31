#pragma once
/* The old frame is an immutable LVGL source, never a DE destination.
 * Hold no memory in steady state. Do not copy a projection or safety screen. */
#define pg (g_misc_p->snapshot)
static void page_free(uintptr_t p){
    if(pg.provider==1)asuka_mpp_phy_free(p);
    else PP_FREE(p);
}
static void page_drop(void){
    __typeof__(&pg) s=&pg;
    if(!s->raw)return;
    if(s->provider==2){
        if(detach(layer(AMM_PAGE)))s->raw=0;
        return;
    }
    hide_obj(s->obj);
    lv_image_set_src(s->obj,NULL);
    if(lv_image_get_src(s->obj)==&s->image)return;
    lv_image_cache_drop(&s->image);
    s->image.data=NULL;
    page_free(s->raw);
    s->raw=0;
}
static __attribute__((noinline)) int page_capture(uint32_t now){
    __typeof__(&pg) s=&pg;
    uintptr_t src=ve_scanout();
    if(v141_pending() || !src || s->raw)return 0;
    s->provider=0;
    /* Menu transitions need up to 325 KiB of decoder space. Do not
     * displace persistent cache entries for a short-lived screenshot. */
    if(arena && g_mem_reclaim_on && !mr_borrow){
        unsigned flip=g_lv_vsync_flushes;
        amm_handle h=screen_new(AMM_PAGE);
        if(h){
            if(amm_append(h,(const volatile void*)src,261120) || ve_scanout()!=src || flip!=g_lv_vsync_flushes ||
               !make_group(AMM_PAGE,lv_display_get_layer_top(NULL)))amm_release(h);
            else if(publish_screen(AMM_PAGE,h,now+48)){
                s->raw=h;s->provider=2;
                s->start=s->last=now;s->elapsed=0;s->flip=flip;
                place(layer(AMM_PAGE)->group,0,0);
                return 1;
            }
        }
        arena->fallback++;
        if(ve_scanout()!=src || flip!=g_lv_vsync_flushes)return 0;
    }
    if(!s->obj)s->obj=mk_img_h(lv_display_get_layer_top(NULL));
    if(!s->obj)return 0;
    uint32_t q[4]={0};
    uintptr_t raw=0;
    uint8_t reason=0u;
    /* Music already owns its panorama. Prefer spare CMA only outside RTP,
     * preserving two full frames and a contiguous frame after allocation. */
    if(!page && ring_sub==2 && !g_rtp_running && pp_ok(1,790528u,263168u)){
        raw=asuka_mpp_phy_alloc(261184u);
        if(raw && asuka_ge2d_is_quarantined(raw))return 0;
        if(raw && (raw<0x406ff820u || raw>0x40800000u-261184u ||
           !pp_ok(1,524288u,262144u))){
            asuka_mpp_phy_free(raw);raw=0;
        }
    }
    uint32_t need=261184u;
    if(raw)s->provider=1;
    if(!raw){
        /* V144: Real-vehicle heap_sys free is ~610-624 KiB (largest ~272-357 KiB).
         * Reserve 320 KiB total + 64 KiB largest post-alloc for the <=254 ms slide
         * snapshot so both normal and music transitions animate reliably on hardware. */
        const unsigned reserve=320u*1024u;
        if(!pp_info(0,q)){reason=1u;goto fail;}
        if(q[3]<261184u && mr_borrow){
            asuka_cache_prepare_fullframe(261184u, 0, &mr_borrow, MR_LARGEST);
            if(!pp_info(0,q)){reason=1u;goto fail;}
        }
        need=(q[3]>=261184u)?261184u:261120u;
        if(q[2]<reserve+need||q[3]<261120u){reason=2u;goto fail;}
        raw=PP_MALLOC(need);
        if(!raw){reason=3u;goto fail;}
        if(raw<0x404ac52cu||raw>0x40660000u-need||
           !pp_ok(0,reserve,65536u)){
            PP_FREE(raw);reason=4u;goto fail;
        }
    }
    uintptr_t dst=(need==261184u)?((raw+31u)&~(uintptr_t)31u):raw;
    for(unsigned i=0;i<65280u;i++)((uint32_t*)dst)[i]=((const volatile uint32_t*)src)[i];
    if(v141_pending() || ve_scanout()!=src){page_free(raw);reason=5u;goto fail;}
    uintptr_t c0=dst&~(uintptr_t)31u;
    asuka_dcache_clean(c0,(uint32_t)(((dst+261120u+31u)&~(uintptr_t)31u)-c0));
    s->raw=raw;
    s->image=(LvImgDsc){0x1219u,480,272,960,0,261120,(const void*)dst,NULL};
    lv_image_set_src(s->obj,&s->image);
    if(lv_image_get_src(s->obj)!=&s->image){page_drop();reason=6u;goto fail;}
    s->start=s->last=now;s->elapsed=0;s->flip=g_lv_vsync_flushes;
    place(s->obj,0,0);
    return 1;
fail:
    g_cgov.menu.slide_reason=reason;
    return 0;
}
static __attribute__((noinline)) int page_slide(uint32_t now,int allowed){
    __typeof__(&pg) s=&pg;
    int id=page? page:8+ring_sub;
    int change=s->valid && id!=s->prev;
    int ok=allowed && s->safe && !g_was_proj && !g_de_dual.direct_hooked &&
        !g_de_dual.vi_active && !pp_fb_idle && !critical_hot && !g_toast_active &&
        !g_boot_active && !intro_visible && !g_chg_view.visible && !g_offchg_active &&
        !g_ota_visible && profile.opt[OPT_ANIM_FAST]!=2;
    s->valid=ok;
    int from=s->prev;
    s->prev=id;
    if(!ok || change || now-s->start>480u)page_drop();
    if(!ok || (s->raw && now-s->start>480u))return 0;
    if(change){
        s->dir=id==8?1:from==8?-1:page_dir<0?1:-1;
        g_cgov.menu.slide_reason=0u;
        g_cgov.menu.slide_steps=0u;
        if(!page_capture(N3_RT_TICK_MS))return 0;
        request_refresh();
    }else if(s->raw){
        unsigned dt=now-s->last;
        if(v141_pending() || s->flip==g_lv_vsync_flushes || dt<15u)return 1;
        if(!s->elapsed)s->start=now; /* bounded preparation, then bounded playback */
        if(!s->provider && !page && ring_sub==2 && !pp_ok(0,320u*1024u,65536u)){
            g_cgov.menu.slide_reason=7u;
            page_drop();request_refresh();return 0;
        }
        s->last=now;s->flip=g_lv_vsync_flushes;
        s->elapsed+=dt>48u?48u:dt;
        unsigned dur=profile.opt[OPT_ANIM_FAST]?144u:198u;
        if(s->elapsed>=dur)page_drop();
        else{
            unsigned u=s->elapsed*256u/dur;
            unsigned smooth=(u*u*(768u-2u*u)+32768u)>>16;
            if(g_cgov.menu.slide_steps<255u)g_cgov.menu.slide_steps++;
            place(s->provider==2?layer(AMM_PAGE)->group:s->obj,s->dir*(int)((480u*smooth+128u)>>8),0);
        }
        request_refresh();
    }
    return s->raw!=0;
}
