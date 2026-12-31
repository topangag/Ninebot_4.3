#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>
#define MR_TEST 1
#define MR_SKIN  0x40462d60u
#define MR_ANIM  0x40429a20u
#define MR_TFTPL 0x40480920u
#define MR_UIBSS 0x403b0000u
#define MR_RELOC 0x40660000u
static uint32_t skin[24576/4],anim[47072/4],tftpl[71616/4],uibss[81920/4],reloc[130816/4];
static uint32_t loans,freed,stockfree;
static volatile uint32_t *mr_test_words(uint32_t a){
    if(a>=MR_RELOC && a<MR_RELOC+130816u) return reloc+((a-MR_RELOC)/4u);
    if(a>=MR_TFTPL && a<MR_TFTPL+71616u)  return tftpl+((a-MR_TFTPL)/4u);
    if(a>=MR_SKIN  && a<MR_SKIN +24576u)  return skin +((a-MR_SKIN )/4u);
    if(a>=MR_ANIM  && a<MR_ANIM +47072u)  return anim +((a-MR_ANIM )/4u);
    if(a>=MR_UIBSS && a<MR_UIBSS+81920u)  return uibss+((a-MR_UIBSS)/4u);
    assert(0 && "unexpected bank address");
    return NULL;
}
#define MR_WORDS(a) mr_test_words(a)
static uint8_t mrp_mode,g_ota_visible,g_offchg_active,g_was_proj;
static int low,frag,post,oom,no_query,no_stock;
static int pp_info(int kind,uint32_t *q){
    (void)kind;
    q[2]=low||(post&&loans)?500000:900000;q[3]=frag?200000:410000;return !no_query;
}
static uint32_t getmem(uint32_t n){(void)n;if(oom)return 0;assert(!loans);loans++;return 0x40500004;}
#define PP_MALLOC(n) getmem(n)
#define PP_FREE(a) do{assert((a)==0x40500004 && loans);loans--;freed++;}while(0)
#define MR_STOCK(n) (no_stock?0u:0x40700000u)
#define MR_STOCK_FREE(a) do{assert((a)==0x40700000u);stockfree++;}while(0)
#include "decoder_pool.h"
#define MR_GOV 1
#define ASUKA_CGOV_HOST_TEST 1
static int asuka_lv_mutex_lock(void *m){(void)m;return 0;}
static int asuka_lv_mutex_unlock(void *m){(void)m;return 0;}
#include "cma_cache_gov.h"
static AsukaLvCacheHead cache;
static uint32_t cached;
static int pinned;
static AsukaLvCacheHead *asuka_cgov_cache_ptr(void){return &cache;}
static uint8_t asuka_lv_cache_evict_one(void *c, void *ud){
    (void)ud;
    assert(c==&cache);
    if(pinned)return 0;
    assert(cached);mr_release(&cached);cache.size=0;return 1;
}
static uint32_t get(uint32_t n){uint64_t r=mr_alloc(n);assert((r>>32)==n+31);return (uint32_t)r;}
static void fallback(uint32_t n){uint32_t a=get(n);assert(a==0x40700000);mr_release(&a);assert(!a);}
static void reset_banks(void){
    memset(skin,0,sizeof(skin));memset(anim,0,sizeof(anim));
    memset(tftpl,0,sizeof(tftpl));memset(uibss,0,sizeof(uibss));
    memset(reloc,0,sizeof(reloc));
    g_ext_inited=g_mem_reclaim_on=mr_probed=mr_reloc_cleared=0;mr_bad=0;
}
int main(void){
    /* Cold boot default OFF: cache bonus is 0, always stock */
    assert(MR_SLOTS == 128u);
    assert(mr_cache_bonus() == 0u);
    fallback(128);

    /* 1. MR_RELOC dirty DRAM on cold boot -> cleared once on first enable, protected thereafter */
    memset(reloc, 0xA5, sizeof(reloc));
    skin[12]=1;anim[3]=1;tftpl[20]=1;uibss[40]=1;
    mrp_mode=1;mr_enable();
    assert(mrp_mode && g_mem_reclaim_on && mr_reloc_cleared==1 && g_ext_inited==0x10u);
    assert(mr_cache_bonus() == 130816u);
    assert(mr_bad == (uint16_t)((4u<<13)|(160u>>4)));
    uint32_t big=get(120u*1024u);
    assert(big==MR_RELOC && mr_used==120u*1024u && mr_borrow==0 && md[RELOC_OK]==1);
    mr_release(&big);assert(!mr_used);
    reloc[0x100/4]=0xDEADBEEFu;
    uint32_t loan=get(512);
    assert(loan==0x40500020 && mr_borrow==512 && g_ext_inited==0 && mr_cache_bonus()==0u);
    assert(mr_bad == (uint16_t)((5u<<13)|(0x100u>>4)));
    assert(reloc[0x100/4]==0xDEADBEEFu);
    mrp_mode=0;g_mem_reclaim_on=0;mrp_mode=1;mr_enable();
    assert(g_ext_inited==0 && reloc[0x100/4]==0xDEADBEEFu);

    /* Pressure trim cadence & gates */
    assert(!mr_trim_due(0));low=1;
    assert(!mr_trim_due(1));g_ota_visible=1;assert(!mr_trim_due(0));g_ota_visible=0;
    g_offchg_active=1;assert(!mr_trim_due(0));g_offchg_active=0;
    g_was_proj=1;assert(!mr_trim_due(0));g_was_proj=0;
    for(int i=0;i<8;i++)assert(mr_trim_due(0));
    assert(!mr_trim_due(0)&&mr_borrow==512);
    low=0;assert(!mr_trim_due(0));frag=1;assert(mr_trim_due(0));
    frag=0;assert(!mr_trim_due(0));mrp_mode=0;assert(mr_trim_due(0));
    mr_release(&loan);assert(!mr_trim_due(0)&&!mr_used&&!mr_borrow);
    assert(skin[12]==1&&anim[3]==1&&tftpl[20]==1&&uibss[40]==1);freed=0;

    /* 2. Fresh boot per-bank dirty isolation & mr_cache_bonus scaling */
    for(unsigned bad_bank=0;bad_bank<4;bad_bank++){
        reset_banks();
        uint32_t *arrs[4]={skin,anim,tftpl,uibss};
        arrs[bad_bank][0]=0x12345678u;
        mrp_mode=1;mr_enable();
        assert(g_ext_inited == (uint8_t)(0x1Fu & ~(1u<<bad_bank)));
        assert(mr_cache_bonus() == 356000u - mr_size[bad_bank]);
        assert(mr_bad == (uint16_t)((bad_bank+1u)<<13) && mr_bad != 0);
        assert(arrs[bad_bank][0]==0x12345678u);
    }

    /* 3. All 5 banks clean -> full 356,000 B cache bonus + small-to-large placement */
    reset_banks();
    mrp_mode=1;mr_enable();
    assert(g_ext_inited==0x1Fu && mr_bad==0 && mr_cache_bonus()==356000u);
    g_mem_reclaim_on=0;assert(mr_cache_bonus()==0u);g_mem_reclaim_on=1;
    g_ota_visible=1;fallback(128);g_ota_visible=0;
    g_was_proj=1;fallback(128);g_was_proj=0;
    g_offchg_active=1;fallback(128);g_offchg_active=0;
    uint32_t p96=get(96u*1024u);assert(p96==MR_RELOC);
    uint32_t p4=get(4u*1024u);assert(p4==MR_SKIN);
    uint32_t p76=get(76u*1024u);assert(p76==MR_UIBSS);
    uint32_t p64=get(64u*1024u);assert(p64==MR_TFTPL);
    uint32_t p40=get(40u*1024u);assert(p40==MR_ANIM);
    assert(mr_borrow==0);
    mr_release(&p96);mr_release(&p4);mr_release(&p76);mr_release(&p64);mr_release(&p40);
    assert(!mr_used && !mr_borrow);

    /* 4. Loan rejection paths */
    low=1;fallback(140000);low=0;frag=1;fallback(140000);frag=0;
    post=1;fallback(140000);post=0;assert(!loans&&freed==1);
    oom=1;fallback(140000);oom=0;fallback(MR_LOAN_CAP+1);

    /* 5. 1000 full 5-bank + elastic-loan cycles */
    for(unsigned i=0;i<1000;i++){
        uint32_t b0=get(24576),b1=get(47072),b2=get(71616),b3=get(81920),b4=get(130816),b5=get(MR_LOAN_CAP);
        assert(b0==MR_SKIN && b1==MR_ANIM && b2==MR_TFTPL && b3==MR_UIBSS && b4==MR_RELOC && b5==0x40500020);
        assert(mr_used==(356000u+208896u) && mr_borrow==208896u);
        fallback(32);
        assert(mr_contains(b0,24576)&&mr_contains(b4,130816)&&!mr_contains(b4+1,130816));
        memset(skin,1,sizeof(skin));memset(anim,1,sizeof(anim));
        memset(tftpl,1,sizeof(tftpl));memset(uibss,1,sizeof(uibss));memset(reloc,1,sizeof(reloc));
        mrp_mode=0;
        mr_release(&b4);mr_release(&b2);mr_release(&b0);mr_release(&b5);mr_release(&b3);mr_release(&b1);mr_release(&b0);
        assert(!loans&&!mr_used&&!mr_borrow&&!mr_contains(MR_SKIN,1)&&!mr_contains(MR_RELOC,1));
        mrp_mode=1;
    }

    /* 6. 128-slot full capacity (eliminates V131's 32-slot ceiling), reuse, and bank isolation */
    uint32_t a[MR_SLOTS];
    for(unsigned i=0;i<MR_SLOTS;i++){a[i]=get(63);assert(a[i]==MR_SKIN+64*i);}
    fallback(64); /* 129th hits FULL */
    mr_release(&a[99]);a[99]=get(64);assert(a[99]==MR_SKIN+64*99);
    for(unsigned i=0;i<MR_SLOTS;i++)mr_release(&a[i]);

    skin[0]=123;
    uint32_t x=get(32);assert(x==MR_ANIM && skin[0]==123 && g_ext_inited==0x1Eu);mr_release(&x);
    anim[1]=2;
    x=get(32);assert(x==MR_TFTPL && anim[1]==2 && g_ext_inited==0x1Cu);mr_release(&x);
    tftpl[2]=3;
    x=get(32);assert(x==MR_UIBSS && tftpl[2]==3 && g_ext_inited==0x18u);mr_release(&x);
    uibss[3]=4;
    x=get(32);assert(x==MR_RELOC && uibss[3]==4 && g_ext_inited==0x10u);mr_release(&x);
    reloc[4]=5;
    loan=get(32);assert(loan==0x40500020 && mrp_mode && g_mem_reclaim_on && reloc[4]==5 && g_ext_inited==0);
    mr_release(&loan);
    low=1;fallback(32);low=0;
    assert(!g_ext_inited && mr_bad && skin[0]==123 && anim[1]==2 && tftpl[2]==3 && uibss[3]==4 && reloc[4]==5);

    /* 7. Mocked LVGL cache pressure & switch-off trim */
    cached=get(1024);cache.size=1024;low=1;pinned=1;
    asuka_cache_tick_pressure(500,0);assert(mr_borrow==1024&&cached);
    pinned=0;asuka_cache_tick_pressure(999,0);assert(cached);
    asuka_cache_tick_pressure(1000,0);assert(!cached&&!mr_used&&!loans);
    low=0;cached=get(1024);cache.size=1024;mrp_mode=0;
    asuka_cache_tick_pressure(1500,1);assert(cached);
    asuka_cache_tick_pressure(2000,0);assert(!cached&&!mr_used&&!loans);

    /* 8. Counter accounting */
    no_query=no_stock=mrp_mode=1;assert(!get(100));
    assert(md[QUERY]==1&&md[STOCK_FAIL]==1&&md[LAST_N]==128&&md[LAST_REASON]==QUERY);
    assert(md[SKIN_OK]+md[ANIM_OK]+md[TFTPL_OK]+md[UIBSS_OK]+md[RELOC_OK]+md[HEAP_OK]==mr_hits && md[RELEASED]==mr_hits);
    assert(md[TFTPL_OK]>0 && md[UIBSS_OK]>0 && md[RELOC_OK]>0);
    assert(md[TRIM_BYTES]==2048&&md[TRIM_AFTER]==0&&md[TRIM_BEFORE]==1024);
    assert(md[FRAG]&&md[LOW]&&md[OOM]&&md[POST]&&md[FULL]&&md[SKIP]&&md[HEAP_PEAK]==MR_LOAN_CAP);
    no_query=no_stock=0;cached=get(MR_LOAN_CAP);fallback(32);assert(md[CAP]);mr_release(&cached);
    puts("PASS V132 128-slot 5-bank static pools, dynamic cache bonus, MR_RELOC guard, all rejections");
    printf("PASS 1000 full 5-bank+loan cycles, peak=%u loan_frees=%u stock_frees=%u\n",mr_peak,freed,stockfree);
    return 0;
}
