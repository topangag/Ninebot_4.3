#pragma once
#include "contract.h"
/* GUI only. No callbacks or heap operations between planning and commit. */
enum { A_PARTS=8, A_OBJECTS=6, A_LEASES=12, A_KEEP=32 };
typedef struct { uint32_t addr,len; unsigned bank; } Extent;
typedef struct {
    uint32_t id,bytes,written;
    uint8_t refs,pins,sealed,count,screen;
    Extent part[A_PARTS];
} Surface;
typedef struct { uint32_t id,h; } Lease;
typedef struct {
    uint8_t note_row[36];
    Surface obj[A_OBJECTS];
    Lease leases[A_LEASES];
    Extent plan[A_PARTS];
    uint32_t used,peak,fail,stale,deferred,low,ok[2],fallback,reason,frame,active,src,deadline,epoch;
    uint32_t moved,glows,split,last_move;
    amm_handle glow[1];
    uint32_t glow_heap;
    amm_span back[2];
} Arena;
static Arena *arena;
static unsigned am_display_busy;
static uint32_t next_id(uint32_t old,unsigned i){
    return old>=0xffffff00u?0:((old+256u)&~255u)|i;
}
static Surface *lookup(uint32_t h){
    unsigned i=h&255;
    if(!arena || !h || i>=A_OBJECTS || arena->obj[i].id!=h)return NULL;
    return arena->obj+i;
}
static amm_status expired(void){if(arena)arena->stale++;return AMM_STALE;}
static void collect(Surface *s){
    if(s->refs || s->pins)return;
    for(unsigned k=0;k<s->count;k++){
        Extent e=s->part[k];
        for(unsigned i=0;i<mr_count;i++)if(mr_slots[i].addr==e.addr &&
           mr_slots[i].loan==e.bank+1 && mr_slots[i].bytes==e.len){
            volatile uint32_t *p=MR_WORDS(e.addr);
            for(unsigned n=e.len/4;n;n--)*p++=0;
            mr_erase(i);
            arena->used-=e.len;
            break;
        }
    }
    s->count=0;
}
amm_status amm_retain(amm_handle h){
    Surface *s=lookup(h);
    if(!s || !s->refs)return expired();
    if(s->refs==255)return AMM_LIMIT;
    if(!s->sealed)return AMM_BUSY;
    s->refs++;return AMM_OK;
}
amm_status amm_release(amm_handle h){
    Surface *s=lookup(h);
    if(!s || !s->refs)return expired();
    if(!--s->refs && s->pins)arena->deferred++;
    collect(s);return AMM_OK;
}
/* Keep the largest K integral-row holes. Choose smallest fitting single
 * hole first for linear assets. No visible reservations on failure. */
static unsigned holes(unsigned stride,unsigned limit,unsigned need,amm_stats *st){
    unsigned n=0;
    Extent *a=arena->plan;
    for(unsigned b=0;b<MR_BANK_COUNT;b++){
        if(!(g_ext_inited&(1u<<b)) || !g_mem_reclaim_on)continue;
        uint32_t pos=mr_base[b],end=pos+mr_size[b];
        st->usable+=mr_size[b];
        for(unsigned i=0;i<=mr_count;i++){
            uint32_t next=i<mr_count?mr_slots[i].addr:end;
            if(next<pos)continue;
            unsigned gap=(next>end?end:next)-pos;
            st->free_bytes+=gap;
            if(gap>st->largest)st->largest=gap;
            gap-=gap%stride;
            if(gap && limit){
                unsigned j=0;
                while(j<n && (a[j].len>=need ? (gap<need || a[j].len<=gap) :
                      (gap<need && a[j].len>=gap)))j++;
                if(j<limit){
                    if(n<limit)n++;
                    for(unsigned t=n-1;t>j;t--)a[t]=a[t-1];
                    a[j]=(Extent){pos,gap,b};
                }
            }
            if(next>=end)break;
            pos=next+mr_slots[i].bytes;
        }
    }
    return n;
}
amm_status amm_get_stats(amm_stats *st){
    if(!st)return AMM_INVALID;
    fx_zero(st,sizeof(*st));
    if(!arena)return AMM_AGAIN;
    holes(32,0,0,st);
    for(unsigned i=0;i<A_OBJECTS;i++){
        Surface *s=arena->obj+i;
        if(s->pins)st->pinned+=s->bytes;
        if(s->count && !s->refs)st->retiring+=s->bytes;
    }
    for(unsigned b=0;b<5;b++)if(mr_probed && !(g_ext_inited&(1u<<b)))st->quarantined+=mr_size[b];
    st->loan=mr_borrow;st->low_water=arena->low;st->alloc_fail=arena->fail;
    st->stale=arena->stale;st->deferred=arena->deferred;st->fallback=arena->fallback;
    return AMM_OK;
}
static amm_status reject_plan(amm_status rc){arena->fail++;arena->reason=rc;return rc;}
amm_status amm_create(const amm_request *r,amm_handle *out){
    if(!out)return AMM_INVALID;
    *out=0;
    if(!arena || !mrp_mode || !g_mem_reclaim_on || g_was_proj || g_ota_visible ||
       g_offchg_active || am_display_busy)return AMM_AGAIN;
    if(!r || !r->bytes || r->bytes>356000 || !r->max_parts || r->layout>AMM_BYTE_SPANS ||
       r->owner>AMM_DECODER || r->format>AMM_ARGB8888)return AMM_INVALID;
    unsigned step=32;
    if(r->format!=AMM_BYTES){
        if(r->layout==AMM_BYTE_SPANS || !r->width || !r->height || r->stride<r->width*(r->format==AMM_RGB565?2u:4u) ||
           (r->stride&31) || (uint64_t)r->height*r->stride!=r->bytes)return AMM_INVALID;
        step=r->stride;
    }else if(r->layout==AMM_ROW_SPANS)return AMM_UNSUPPORTED;
    unsigned slot=0,id=0;
    for(;slot<A_OBJECTS;slot++)if(!arena->obj[slot].count &&
       (id=next_id(arena->obj[slot].id,slot)))break;
    if(!id || mr_count>=MR_SLOTS-A_KEEP)return reject_plan(AMM_LIMIT);
    unsigned limit=r->layout==AMM_LINEAR?1:r->max_parts;
    if(limit>A_PARTS)limit=A_PARTS;
    if(limit>MR_SLOTS-A_KEEP-mr_count)limit=MR_SLOTS-A_KEEP-mr_count;
    amm_stats st;fx_zero(&st,sizeof(st));
    unsigned left=(r->bytes+31)&~31u,n=holes(step,limit,left,&st),k=0;
    if(st.free_bytes<left)return reject_plan(AMM_PRESSURE);
    /* Omit the largest gap if the remaining descriptors still suffice. */
    unsigned first=0,total=0;
    if(n && arena->plan[0].len<left){
        for(unsigned i=0;i<n;i++)total+=arena->plan[i].len;
        while(first<n && total-arena->plan[first].len>=left)
            total-=arena->plan[first++].len;
        n-=first;
        for(unsigned i=0;i<n;i++)arena->plan[i]=arena->plan[i+first];
    }
    for(;k<n && left;k++){
        Extent *e=arena->plan+k;
        if(e->len>left)e->len=left;
        left-=e->len;
    }
    if(left)return reject_plan(AMM_FRAGMENTED);
    for(unsigned i=0;i<k;i++){
        Extent e=arena->plan[i];
        if(!mr_zero(e.bank,e.addr,e.len)){
            g_ext_inited&=~(1u<<e.bank);
            return reject_plan(AMM_FAULT);
        }
    }
    Surface *s=arena->obj+slot;
    s->screen=r->format==AMM_RGB565 && r->width==480 && r->height==272 && r->stride==960;
    s->id=id;s->refs=1;s->written=s->sealed=0;s->bytes=r->bytes;s->count=k;
    for(unsigned i=0;i<k;i++){
        Extent e=s->part[i]=arena->plan[i];
        mr_insert(e.addr,e.len,1+e.bank);
        arena->used+=e.len;st.free_bytes-=e.len;
    }
    if(!arena->peak || st.free_bytes<arena->low)arena->low=st.free_bytes;
    if(arena->used>arena->peak)arena->peak=arena->used;
    if(k>1)arena->split++;
    *out=id;return AMM_OK;
}
amm_status amm_map(amm_handle h,uint32_t off,amm_access access,amm_span *out){
    if(!out)return AMM_INVALID;
    *out=(amm_span){0};
    Surface *s=lookup(h);
    if(!s || !s->refs)return expired();
    if(off>=s->bytes || (unsigned)access>AMM_WRITE_DISCARD)return AMM_INVALID;
    if(access==AMM_READ?!s->sealed:(s->sealed || s->pins || s->refs!=1 || off!=s->written))return AMM_BUSY;
    for(unsigned i=0;i<A_LEASES;i++){
        Lease *l=arena->leases+i;
        unsigned id=next_id(l->id,i);
        if(l->h || !id)continue;
        unsigned x=off;
        for(unsigned j=0;j<s->count;j++){
            Extent e=s->part[j];
            if(x>=e.len){x-=e.len;continue;}
            unsigned len=e.len-x;
            if(len>s->bytes-off)len=s->bytes-off;
            *out=(amm_span){(uint8_t*)MR_WORDS(e.addr)+x,off,len,id};
            l->id=id;l->h=h;s->pins++;
            if(access==AMM_WRITE_DISCARD)s->written+=len;
            return AMM_OK;
        }
        return AMM_FAULT;
    }
    return AMM_LIMIT;
}
amm_status amm_unmap(amm_token t){
    unsigned i=t&255;
    if(!arena || !t || i>=A_LEASES)return expired();
    Lease *l=arena->leases+i;
    Surface *s=lookup(l->h);
    if(!s || !s->pins || l->id!=t)return expired();
    l->h=0;s->pins--;collect(s);return AMM_OK;
}
amm_status amm_seal(amm_handle h){
    Surface *s=lookup(h);
    if(!s || !s->refs)return expired();
    if(s->pins || s->sealed || s->written!=s->bytes)return AMM_BUSY;
    s->sealed=1;return AMM_OK;
}
#include "stream.h"
