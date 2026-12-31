#pragma once
/* Panorama is a snapshot of the completed RGB565 frame, never a DMA target.
 * Keep the full-screen layer behind the HUD and all safety overlays. */
/* pan_bg and pan_end live in HudRender (render->pan_bg / render->mus_chrome[3]). */
#define pan_meter (render->pan_meter)
static uint16_t *g_cov_lg_buf;
static uint32_t g_cov_lg_sig;
#ifndef ASUKA_RT_HEAP
static LvImgDsc g_cov_lg_dsc = {0x1219u,480,272,960,0,261120,NULL,NULL};
#endif
static __attribute__((noinline)) void free_lg_cover_buf(void){
    if(!g_cov_lg_buf)return;
    if(arena && layer(AMM_MUSIC)->held){
        if(detach(layer(AMM_MUSIC)))g_cov_lg_buf=NULL;
        return;
    }
    hud_hide(pan_bg);
    lv_image_set_src(pan_bg,NULL);
    if(lv_image_get_src(pan_bg)==&g_cov_lg_dsc)return;
    lv_image_cache_drop(&g_cov_lg_dsc);
    PP_FREE((uint32_t)(uintptr_t)g_cov_lg_buf);
    g_cov_lg_buf=NULL;
    g_cov_lg_dsc.data=NULL;
}
/* On a cache miss, use rows 270..271 as scratch. All note reads end
 * at row 160, before those two rows are painted. No extra heap or DMA. */
static int load_note(uint8_t *dst){
    return fx_read_romfs(FX_OFF+FX_M_BYTES+FX_Q_BYTES,dst,1444) && theme_crc32(dst,1444)==NOTE_CRC;
}
/* 8-bit channels until the final quantization. A deterministic noise sample
 * breaks RGB565 contour bands without a repeating row or tile pattern. */
static inline unsigned pan_sat(int v){return v<0?0:v>256?256:v;}
static inline unsigned pan_unpack(unsigned v){
    return ((v&0xf800)<<8)|((v&0x7e0)<<5)|((v&31)<<3);
}
static __attribute__((noinline)) unsigned pan_rgb(unsigned a,unsigned b,unsigned f){
    unsigned m=0xff00ff;
    unsigned rb=((a&m)*(256-f)+(b&m)*f)&0xff00ff00;
    unsigned g=((a&0xff00)*(256-f)+(b&0xff00)*f)&0xff0000;
    return (rb|g)>>8;
}
static inline uint16_t pan_quant(unsigned c,unsigned n){
    unsigned r=(c>>16)+(n>>29),g=((c>>8)&255)+((n>>26)&3),b=(c&255)+((n>>23)&7);
    return (r>255?0xf800:(r&248)<<8)|(g>255?0x7e0:(g&252)<<3)|(b>255?31:b>>3);
}
static __attribute__((noinline)) int pan_paint(amm_handle h,uint16_t *dst,const uint16_t *src,unsigned sw,unsigned sh,unsigned sstride,int paused){
    uint32_t seed=123456789;
    amm_span span={0};
    unsigned end=0,pos=0;
    amm_handle data=0;
    uint8_t *note=NULL;
    if(h){
        if(amm_map(h,0,AMM_WRITE_DISCARD,&span))return 0;
        dst=span.data;end=span.length/960;
        if(!src){
            /* Borrow the first two unwritten rows only during ROMFS read.
             * The note has 106 rows, at most 11 RGB coverage runs each. */
            amm_request req={1444,0,0,0,AMM_MUSIC,AMM_BYTES,AMM_BYTE_SPANS,8};
            if(span.length<1444 || !load_note(span.data) || amm_create(&req,&data) ||
               amm_append(data,span.data,1444) || amm_seal(data))goto bad_note;
        }
    }else if(!src)note=(uint8_t*)(dst+480*270);
    int use_note=data || (note && load_note(note));
    unsigned u_scale=src?(sw-1u)*256u:0u;
    unsigned v_scale=src?(sh-1u)*256u:0u;
    unsigned max_ux=src?(sw-2u):0u;
    unsigned max_vy=src?(sh-2u):0u;
    for(int y=0;y<272;y++){
        if(h && (unsigned)y==end){
            if(span.lease)amm_unmap(span.lease);
            if(amm_map(h,y*960,AMM_WRITE_DISCARD,&span))goto bad_note;
            dst=span.data;end+=span.length/960;
        }
        unsigned v=0u;
        const uint16_t *srow=NULL;
        if(src){
            v=(unsigned)(y+40)*v_scale/333u;
            unsigned vy=v>>8;
            if(vy>max_vy)vy=max_vy;
            srow=src+vy*sstride;
        }
        unsigned left=pan_rgb(src?0x162752:0x101332,src?0x602d53:0x321f49,pan_sat(y*256/215));
        unsigned sky=pan_rgb(0x394483,0x98486a,pan_sat((y-22)*256/126));
        int shade=y<65?(65-y)*156/65:(y-119)*214/106;
        if(shade>225)shade=225;
        if(shade<0)shade=0;
        unsigned runs=0;
        if(use_note && y>=55 && y<161){
            if(data){
                note=arena->note_row;
                unsigned n=1444-pos;
                if(n>36)n=36;
                if(amm_read(data,pos,note,n) || 1+3u*note[0]>n)goto bad_note;
                pos+=1+3u*note[0];
            }
            runs=*note++;
        }
        for(int x=0;x<480;x++){
            unsigned c=left;
            if(srow && x>=147){
                unsigned u=(unsigned)(x-147)*u_scale/333u;
                unsigned ux=u>>8;
                if(ux>max_ux)ux=max_ux;
                const uint16_t *s=srow+ux;
                unsigned a=pan_rgb(pan_unpack(s[0]),pan_unpack(s[1]),u&255);
                unsigned b=pan_rgb(pan_unpack(s[sstride]),pan_unpack(s[sstride+1u]),u&255);
                unsigned photo=pan_rgb(a,b,v&255);
                if(paused)photo=pan_rgb(photo,0,56);
                unsigned f=pan_sat((x-147)*2);
                c=pan_rgb(left,photo,(f*f*(768-2*f))>>16);
            }else if(!src){
                int dx=x-405;
                c=pan_rgb(left,sky,pan_sat(256-(dx*dx)/640));
                if(runs && x>=326+note[0]){
                    c=pan_rgb(c,0xfffafe,note[2]*9);
                    if(x+1==326+note[1]){note+=3;--runs;}
                }
            }
            seed=1664525u*seed+1013904223u;
            *dst++=pan_quant(pan_rgb(c,0x10091e,shade),seed);
        }
    }
    if(h)amm_unmap(span.lease);
    if(data)amm_release(data);
    return 1;
bad_note:
    if(span.lease)amm_unmap(span.lease);
    if(data)amm_release(data);
    return 0;
}
/* V143: Decode bounded in-memory HD JPEG cover via hardware VE only on stable music page.
 * Caller MUST ve_close(&hd_dec) immediately after pan_paint so 0 B CMA is held in steady state. */
static __attribute__((noinline)) void pan_show(unsigned sig,int dx,int dy){
    Os39MetaState *m=&g_meta;
    int paused=sig && m->music.play_state==OS39_PLAY_PAUSED;
    unsigned hd_ok=(m->hd_ready && m->hd_buf && m->hd_total_len &&
                    m->hd_track_id==m->music.track_id &&
                    m->hd_failed_gen!=m->hd_gen);
    unsigned key=sig^(hd_ok?((m->hd_gen&0x3FFFu)<<16):0u)^(paused?0x40000000u:0u);
    if(!g_cov_lg_buf || g_cov_lg_sig!=key){
        VeDecoder hd_dec;
        const uint16_t *src=sig?(const uint16_t*)m->cover_rgb565:NULL;
        unsigned sw=51u,sh=51u,sstride=51u;
        int hd_open=0;
        if(hd_ok && !g_rtp_running && !g_was_proj){
            if(pp_ok(1,524288u,262144u)){
                static const uint32_t args[2]={0x00010001u,0u};
                fx_zero(&hd_dec,sizeof(hd_dec));
                theme_romfs_register_once();
                trfs_set_hd_mem(m->hd_buf,m->hd_total_len);
                int rc=ve_open(&hd_dec,"U:__hd.jpg",args);
                trfs_set_hd_mem(NULL,0u);
                const LvImgDsc *d=(rc==0)?hd_dec.decoded:NULL;
                if(d && d->data && (uint32_t)(d->w-64u)<=192u && (uint32_t)(d->h-64u)<=192u && ((d->header0>>8)&0xFFu)==0x12u){
                    src=(const uint16_t*)d->data;
                    sw=d->w; sh=d->h;
                    sstride=(d->stride>=d->w*2u)?(d->stride>>1):d->w;
                    hd_open=1;
                }else{
                    if(rc==0) ve_close(&hd_dec);
                    m->hd_failed_gen=m->hd_gen;
                }
            }
        }
        LayerSet *v=arena?layer(AMM_MUSIC):NULL;
        if(!g_cov_lg_buf && v && v->group){
            uint32_t until=N3_RT_TICK_MS+80;
            amm_handle h=screen_new(AMM_MUSIC);
            if(h){
                int ok=pan_paint(h,NULL,src,sw,sh,sstride,paused);
                if(hd_open){ve_close(&hd_dec);hd_open=0;}
                if(!ok)amm_release(h);
                else if(publish_screen(AMM_MUSIC,h,until)){
                    g_cov_lg_buf=(uint16_t*)v->desc[0].data; /* presence only */
                    g_cov_lg_sig=key;
                    place(v->group,dx,dy);return;
                }
            }
            if(g_mem_reclaim_on)arena->fallback++;
        }
        if(v && v->held){
            uint32_t next=PP_MALLOC(261120);
            if(!next){place(v->group,dx,dy);goto close_hd;}
            if(!detach(v)){PP_FREE(next);goto close_hd;}
            g_cov_lg_buf=(uint16_t*)(uintptr_t)next;
        }
        if(!g_cov_lg_buf)g_cov_lg_buf=(uint16_t*)(uintptr_t)PP_MALLOC(261120);
        if(!g_cov_lg_buf)goto close_hd;
        lv_image_cache_drop(&g_cov_lg_dsc);
        pan_paint(0,g_cov_lg_buf,src,sw,sh,sstride,paused);
        g_cov_lg_sig=key;
        g_cov_lg_dsc.data=(const uint8_t*)g_cov_lg_buf;
        lv_image_set_src(pan_bg,&g_cov_lg_dsc);
        lv_obj_invalidate(pan_bg);
close_hd:
        if(hd_open)ve_close(&hd_dec);
        if(!g_cov_lg_buf || g_cov_lg_sig!=key)return;
    }
    /* Do not set style on steady frames: LVGL would invalidate all 480x272 pixels. */
    LayerSet *mv=arena?layer(AMM_MUSIC):NULL;
    if(mv && mv->held)place(mv->group,dx,dy);
    else hud_position(pan_bg,dx,dy);
}
/* Stock 1945 MiSans handles, verified line heights in QEMU.
 * The normal HUD uses the existing 12/10 handles on exit. */
static void pan_font(lv_obj_t *l,unsigned slot,unsigned height,int title){
    if(!l)return;
    const uint32_t *f=slot?*(const uint32_t *volatile *)(uintptr_t)slot:NULL;
    if(!slot || (uintptr_t)f<0x40000000u || (uintptr_t)f>=0x41000000u ||
        f[0]!=0x401c2e58u || f[3]!=height){
        bind_cjk_font(l,NULL,title);
        return;
    }
    lv_obj_set_local_style_prop(l,LV_STYLE_TEXT_FONT,(uint32_t)(uintptr_t)f,LV_PART_MAIN);
}
