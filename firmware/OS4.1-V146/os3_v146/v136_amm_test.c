#define main prior_suite
#include "v132_decoder_test.c"
#undef main
#include <stdlib.h>
#define fx_zero(p,n) memset(p,0,n)
static unsigned g_rtp_running,now;
#define N3_RT_TICK_MS now
#include "amm/core.h"
typedef struct {unsigned fmt,w,h,stride,pad,len;void *data,*aux;} LvImgDsc;
typedef struct {const LvImgDsc *d;int x,y;} lv_obj_t;
static lv_obj_t objects[32];static int ix;
#define mk_b(...) (&objects[ix++])
#define mk_img_h(...) (&objects[ix++])
#define hide_obj(o) ((o)->x=500)
#define clear_img(o) ((o)->d=NULL)
#define lv_image_get_src(o) ((o)->d)
#define lv_image_set_src(o,p) ((o)->d=(p))
#define lv_image_cache_drop(p) ((void)0)
#define asuka_dcache_clean(a,n) ((void)0)
static void place(lv_obj_t *o,int x,int y){o->x=x;o->y=y;}
#include "amm/presenter.h"
static RuntimeAMM state;
static void check(void){
    unsigned sum=0;
    for(unsigned i=0;i<mr_count;i++){
        MrBlock b=mr_slots[i];
        assert(!(b.addr&31) && !(b.bytes&31));
        if(i)assert(mr_slots[i-1].addr+mr_slots[i-1].bytes<=b.addr);
        sum+=b.bytes;
    }
    assert(sum==mr_used+arena->used);
    amm_stats st;assert(!amm_get_stats(&st));
    assert(st.usable==st.free_bytes+sum);
    assert(mr_cache_bonus()+arena->used==st.usable);
}
static void paint(amm_handle h){
    unsigned off=0;
    while(off<261120){
        amm_span s,t;
        assert(!amm_map(h,off,AMM_WRITE_DISCARD,&s));
        assert(amm_map(h,off,AMM_READ,&t)==AMM_BUSY && !t.data);
        assert(amm_seal(h)==AMM_BUSY);
        for(unsigned i=0;i<s.length/2;i++)((uint16_t*)s.data)[i]=(uint16_t)(off/2+i);
        off+=s.length;
        assert(!amm_unmap(s.lease) && amm_unmap(s.lease)==AMM_STALE);
    }
}
int main(void){
    arena=&state.pool;mrp_mode=1;mr_enable();
    assert(make_group(0,objects) && make_group(1,objects));
    for(unsigned mask=0;mask<32;mask++){
        g_ext_inited=mask;
        unsigned rows=0;
        for(unsigned b=0;b<5;b++)if(mask>>b&1)rows+=mr_size[b]/960;
        amm_handle h=screen_new(0);
        assert(!!h==(rows>=272));
        if(!h)continue;
        paint(h);assert(publish_screen(0,h,50));
        LayerSet *v=layer(0);unsigned y=0;
        for(unsigned j=0;j<v->n;j++){
            const LvImgDsc *s=v->img[j]->d;
            assert(v->img[j]->y==y && s->stride==960);
            for(unsigned i=0;i<s->len/2;i++)assert(((uint16_t*)s->data)[i]==(uint16_t)(480*y+i));
            y+=s->h;
        }
        assert(y==272);check();assert(detach(v));assert(!mr_count);
    }
    g_ext_inited=31;
    for(unsigned i=0;i<100;i++){
        amm_handle h=screen_new(1);assert(h);paint(h);
        now=60;assert(!publish_screen(1,h,50));assert(!mr_count);
        h=screen_new(1);amm_span s;
        assert(!amm_map(h,0,AMM_WRITE_DISCARD,&s));
        assert(!amm_release(h) && amm_release(h)==AMM_STALE && arena->used==261120);
        g_mem_reclaim_on=0;assert(!screen_new(0) && !mr_cache_bonus());
        assert(!amm_unmap(s.lease) && !mr_count);mr_enable();
        amm_frame f;assert(!amm_begin(1,100,&f));amm_tick(100,1);assert(amm_abort(f)==AMM_STALE);
    }
    const amm_rect full={0,0,0,0,480,272},crop={0,0,0,0,480,271};
    for(int mode=0;mode<5;mode++){
        amm_handle h=screen_new(0);assert(h);paint(h);assert(!amm_seal(h));
        amm_frame f;assert(!amm_begin(0,now+40,&f));
        assert(amm_blit(f,h,&crop)==AMM_UNSUPPORTED);
        assert(!amm_blit(f,h,&full));
        assert(!amm_release(h));
        g_was_proj=mode==0;g_offchg_active=mode==1;g_ota_visible=mode==2;
        am_display_busy=mode==3;mrp_mode=mode!=4;
        assert(amm_commit(f)==AMM_BUSY);
        assert(!amm_abort(f) && amm_abort(f)==AMM_STALE && !mr_count);
        g_was_proj=g_offchg_active=g_ota_visible=am_display_busy=0;mrp_mode=1;
    }
    amm_handle old=screen_new(1);assert(old);paint(old);assert(!amm_seal(old));
    amm_span leases[A_LEASES+1];
    for(unsigned i=0;i<A_LEASES;i++)assert(!amm_map(old,i,AMM_READ,leases+i));
    assert(amm_map(old,0,AMM_READ,leases+A_LEASES)==AMM_LIMIT && !leases[A_LEASES].data);
    assert(!amm_release(old));
    for(int i=A_LEASES-1;i>=0;i--)assert(!amm_unmap(leases[i].lease));
    amm_handle fresh=screen_new(1);assert(fresh && fresh!=old && amm_release(old)==AMM_STALE);
    assert(!amm_release(fresh));assert(!mr_count);
    assert(!next_id(0xffffff01u,1));
    puts("PASS 5 scene cancellations, crop rejection, stale frame, 12 reverse-order leases, generation wrap");
    for(unsigned seed=1;seed<=3;seed++){
        unsigned x=seed,a[48]={0},hh[6]={0};
        for(unsigned i=0;i<100000;i++){
            x=x*1664525u+1013904223u;
            unsigned j=(x>>12)%48,k=(x>>8)%6;
            if(x&4){
                if(a[j])mr_release(a+j);
                else if(mr_used+arena->used<220000)a[j]=get(32+(x>>16)%4096);
            }else if(hh[k]){
                assert(!amm_release(hh[k]));hh[k]=0;
            }else{
                unsigned rows=1+(x>>16)%272;
                amm_request r={rows*960,960,480,rows,AMM_PAGE,AMM_RGB565,AMM_ROW_SPANS,8};
                amm_create(&r,hh+k);
            }
            check();
        }
        for(unsigned i=0;i<48;i++)mr_release(a+i);
        for(unsigned i=0;i<6;i++)if(hh[i])amm_release(hh[i]);
        assert(!mr_count && !mr_used && !arena->used);
    }
    for(unsigned i=0;i<MR_SLOTS;i++)get(32);
    assert(!screen_new(0));while(mr_count){unsigned a=mr_slots[0].addr;mr_release(&a);}
    reloc[0]=1;assert(!screen_new(1) && !mr_count && g_ext_inited==15);
    puts("PASS 32 masks, RGB565 all pixels, 100 timeout/drain cycles, 3x100000 mixed, full slots, dirty rollback");
}