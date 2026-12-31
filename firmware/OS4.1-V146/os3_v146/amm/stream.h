#pragma once
/* Synchronous, GUI-only. No callbacks, allocations or blocking inside a copy. */
static __attribute__((noinline)) amm_status transfer_spans(amm_handle h,unsigned off,void *external,unsigned n,int write){
    Surface *s=lookup(h);
    if(!s || !s->refs)return expired();
    if(write)off=s->written;
    if(!external || !n || off>s->bytes || n>s->bytes-off)return AMM_INVALID;
    if(write?(s->sealed || s->pins || s->refs!=1):!s->sealed)return AMM_BUSY;
    uint8_t *buf=external;
    unsigned left=n;
    for(unsigned i=0;i<s->count && left;i++){
        Extent e=s->part[i];
        if(off>=e.len){off-=e.len;continue;}
        unsigned len=e.len-off;
        if(len>left)len=left;
        uint8_t *p=(uint8_t*)MR_WORDS(e.addr)+off;
        volatile uint8_t *src=write?buf:p;
        uint8_t *dst=write?p:buf;
        if(!(((uintptr_t)src|(uintptr_t)dst|len)&3)){
            for(unsigned j=0;j<len/4;j++)((uint32_t*)dst)[j]=((const volatile uint32_t*)src)[j];
        }else for(unsigned j=0;j<len;j++)dst[j]=src[j];
        buf+=len;left-=len;off=0;
    }
    if(left)return AMM_FAULT;
    if(write)s->written+=n;
    return AMM_OK;
}
amm_status amm_append(amm_handle h,const volatile void *src,uint32_t n){
    return transfer_spans(h,0,(void*)src,n,1);
}
amm_status amm_read(amm_handle h,uint32_t off,void *dst,uint32_t n){
    return transfer_spans(h,off,dst,n,0);
}

/* Repack a small cold extent only when the global maximum strictly grows.
 * No active lease, raw decoder pointer or scanout is ever relocated. */
static __attribute__((noinline)) int amm_compact(unsigned now){
    if(!arena || !mrp_mode || !g_mem_reclaim_on || am_display_busy || g_was_proj ||
       g_ota_visible || g_offchg_active || arena->active || now-arena->last_move<1000)return 0;
    arena->last_move=now;
    for(unsigned i=0;i<A_OBJECTS;i++){
        Surface *s=arena->obj+i;
        if(!s->sealed || !s->refs || s->pins)continue;
        for(unsigned j=0;j<s->count;j++){
            Extent *e=s->part+j;
            if(e->len>4096 || !(g_ext_inited&(1u<<e->bank)))continue;
            unsigned k=0;
            while(k<mr_count && mr_slots[k].addr!=e->addr)k++;
            if(k==mr_count || mr_slots[k].loan!=e->bank+1 || mr_slots[k].bytes!=e->len)return 0;
            unsigned lo=mr_base[e->bank],hi=lo+mr_size[e->bank];
            if(k && mr_slots[k-1].addr>=lo)lo=mr_slots[k-1].addr+mr_slots[k-1].bytes;
            if(k+1<mr_count && mr_slots[k+1].addr<hi)hi=mr_slots[k+1].addr;
            amm_stats st;fx_zero(&st,sizeof(st));
            unsigned n=holes(32,3,e->len,&st);
            if(hi-lo<=st.largest)continue;
            for(unsigned m=0;m<n;m++){
                Extent a=arena->plan[m];
                if(a.len<e->len || (a.addr>=lo && a.addr<hi))continue;
                if(!mr_zero(a.bank,a.addr,e->len)){
                    g_ext_inited&=~(1u<<a.bank);return 0;
                }
                volatile uint32_t *dst=MR_WORDS(a.addr),*src=MR_WORDS(e->addr);
                for(unsigned t=0;t<e->len/4;t++)dst[t]=src[t];
                mr_erase(k);
                mr_insert(a.addr,e->len,a.bank+1);
                e->addr=a.addr;e->bank=a.bank;
                for(unsigned t=0;t<e->len/4;t++)src[t]=0;
                arena->moved++;return 1;
            }
        }
    }
    return 0;
}

/* Keep one frame outside the decoder pool: two static frames displaced
 * decoder allocations during menu exit. Both pointers live until detach. */
static void amm_pair_drop(void){
    if(!arena)return;
    if(arena->glow_heap){
        PP_FREE(arena->glow_heap);
        arena->glow_heap=0;
    }
    unsigned i=0;
    if(arena->glow[i]){
        if(arena->back[i].lease)amm_unmap(arena->back[i].lease);
        amm_release(arena->glow[i]);
        arena->glow[i]=arena->back[i].lease=0;
    }
}
static int amm_pair_new(void){
    if(!arena || arena->glow[0] || mr_borrow || arena->used)return 0;
#ifdef AMM_PORT
    /* Page IDs are 8 + ring_sub. Returning from music (10) needs a
     * full-screen snapshot before the decoder cache settles. */
    if(g_misc_p->snapshot.prev==10)return 0;
#endif
    amm_request req={15360,320,160,48,AMM_THEME,AMM_RGB565,AMM_LINEAR,1};
    if(amm_create(&req,arena->glow))return 0;
    if(amm_map(arena->glow[0],0,AMM_WRITE_DISCARD,arena->back) ||
       !(arena->glow_heap=PP_MALLOC(15360+31))){
        amm_pair_drop();return 0;
    }
    arena->back[1]=(amm_span){(void*)(uintptr_t)((arena->glow_heap+31u)&~31u),0,15360,0};
    arena->glows++;return 1;
}
static uintptr_t amm_pair_addr(unsigned i){return (uintptr_t)arena->back[i].data;}
