#define main prior_decoder
#include "v132_decoder_test.c"
#undef main
#define fx_zero(p,n) memset(p,0,n)
#include "amm/core.h"
#include "amm/device_model.h"
static Arena state;
static unsigned char srcbuf[356000],dstbuf[356000];
int main(void){
    arena=&state;mrp_mode=1;mr_enable();
    for(unsigned i=0;i<sizeof(srcbuf);i++)srcbuf[i]=(i*11)^(i>>8);
    amm_handle h;
    amm_request req={355999,0,0,0,AMM_THEME,AMM_BYTES,AMM_BYTE_SPANS,8};
    assert(!amm_create(&req,&h) && lookup(h)->count==5);
    assert(amm_read(h,0,dstbuf,1)==AMM_BUSY);
    for(unsigned i=0,n;i<req.bytes;i+=n){
        n=(i*7+23)%7919+1;if(n>req.bytes-i)n=req.bytes-i;
        assert(!amm_append(h,srcbuf+i,n));
    }
    assert(amm_append(h,srcbuf,1)==AMM_INVALID);
    assert(!amm_seal(h));
    assert(amm_read(h,~0u,dstbuf,5)==AMM_INVALID);
    assert(amm_read(h,1,dstbuf,~0u)==AMM_INVALID);
    assert(!amm_read(h,0,dstbuf,req.bytes) && !memcmp(dstbuf,srcbuf,req.bytes));
    for(unsigned i=1;i<req.bytes-5001;i+=211){
        assert(!amm_read(h,i,dstbuf+3,5001) && !memcmp(dstbuf+3,srcbuf+i,5001));
    }
    assert(!amm_release(h) && !mr_count);
    assert(amm_read(h,0,dstbuf,1)==AMM_STALE);
    puts("PASS 355999 bytes across 5 banks, arbitrary append/read, stale and overflow");
    req.bytes=140000;assert(!amm_create(&req,&h));
    for(unsigned i=0;i<lookup(h)->count;i++)assert(lookup(h)->part[i].bank!=4);
    assert(!amm_release(h));
    g_ext_inited=16;req.bytes=4093;
    assert(!amm_create(&req,&h) && !amm_append(h,srcbuf,4093) && !amm_seal(h));
    g_ext_inited=31;
    amm_span pin;
    assert(!amm_map(h,0,AMM_READ,&pin));
    assert(!amm_compact(1000) && !amm_unmap(pin.lease));
    g_ota_visible=1;assert(!amm_compact(2000));g_ota_visible=0;
    assert(amm_compact(2000) && !amm_compact(2001));
    assert(!amm_read(h,0,dstbuf,4093) && !memcmp(srcbuf,dstbuf,4093));
    assert(mr_zero(4,MR_RELOC,130816) && !amm_release(h) && !mr_count);
    puts("PASS preserve largest, compact 126720 -> 130816, pin, OTA, throttle, data intact");
    oom=1;assert(!amm_pair_new() && !mr_count);oom=0;
    g_ext_inited=31;assert(amm_pair_new() && mr_count==1 && loans==1);
    assert(amm_pair_addr(0)!=(uintptr_t)amm_pair_addr(1));
    assert(amm_pair_addr(1)==0x40500020 && arena->back[0].lease && !arena->back[1].lease);
    amm_pair_drop();assert(!mr_count && !arena->used && !loans);
    puts("PASS split glow static/heap and partial failure cleanup");
    req=(amm_request){261120,960,480,272,AMM_PAGE,AMM_RGB565,AMM_ROW_SPANS,8};
    for(int fragmented=0;fragmented<=1;fragmented++){
        if(fragmented){
            for(unsigned i=0;i<5;i++)if(mr_size[i]>60000)mr_insert(mr_base[i]+mr_size[i]/64*32,32,0);
        }
        assert(!amm_create(&req,&h) && !amm_append(h,srcbuf,261120) && !amm_seal(h));
        Geometry g;
        assert(model_screen(h,DE_UI,31,&g)==AMM_BUSY);
        assert(!amm_map(h,0,AMM_READ,&pin));
        assert(model_screen(h,GE_COPY,0,&g)==AMM_UNSUPPORTED && !g.n);
        assert(model_screen(h,VE_OUT,31,&g)==AMM_UNSUPPORTED && !g.n);
        assert(model_screen(h,RAW_POINTER,31,&g)==AMM_UNSUPPORTED && !g.n);
        for(int dev=0;dev<3;dev++){
            int rc=model_screen(h,dev,31,&g);
            if(!dev && fragmented){assert(rc==AMM_UNSUPPORTED && !g.n);continue;}
            assert(!rc);
            memset(dstbuf,0,sizeof(dstbuf));
            for(unsigned i=0;i<g.n;i++){
                Slice x=g.v[i];assert(x.y*x.stride==x.offset && x.bytes==x.rows*960);
                memcpy(dstbuf+x.offset,(void*)MR_WORDS(x.source),x.bytes);
            }
            assert(!memcmp(dstbuf,srcbuf,261120));
        }
        printf("PASS offline only: %u slices, DE %s, GE/DMA byte parity, VE/raw denied\n",g.n,fragmented?"denied":"geometry");
        assert(!amm_unmap(pin.lease) && !amm_release(h));
        while(mr_count)mr_erase(0);
    }
}
