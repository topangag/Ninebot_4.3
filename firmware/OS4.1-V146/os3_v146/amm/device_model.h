#pragma once
/* Host-only geometry. Never pass these records to an actual controller.
 * A device port still requires verified reachability and asynchronous fences. */
#ifndef MR_TEST
#error Offline geometry only
#endif
enum engine { DE_UI, GE_COPY, DMA_CHAIN, VE_OUT, RAW_POINTER };
typedef struct { unsigned source,offset,bytes,y,rows,stride; } Slice;
typedef struct { unsigned n; Slice v[A_PARTS]; } Geometry;
static amm_status model_screen(amm_handle h,enum engine dev,unsigned allowed,Geometry *out){
    if(!out)return AMM_INVALID;
    out->n=0;
    Surface *s=lookup(h);
    if(!s || !s->refs)return AMM_STALE;
    if(!s->sealed || !s->pins)return AMM_BUSY;
    if(!s->screen || (unsigned)dev>DMA_CHAIN || (dev==DE_UI && s->count>4))return AMM_UNSUPPORTED;
    Geometry g={0};
    unsigned off=0;
    for(unsigned i=0;i<s->count;i++){
        Extent e=s->part[i];
        if(e.bank>=MR_BANK_COUNT || !(allowed&g_ext_inited&(1u<<e.bank)) ||
           e.addr<mr_base[e.bank] || e.len>mr_size[e.bank] ||
           e.addr-mr_base[e.bank]>mr_size[e.bank]-e.len ||
           !e.len || e.len%960 || e.addr%8 || e.len>261120-off ||
           (dev==DE_UI && e.len<1920))return AMM_UNSUPPORTED;
        g.v[g.n++]=(Slice){e.addr,off,e.len,off/960,e.len/960,960};
        off+=e.len;
    }
    if(off!=261120)return AMM_INVALID;
    *out=g;return AMM_OK;
}
