#pragma once
/* V132 (Plan B1 + Anti-Flash): Only the LVGL MPP image decoder plane loop uses these banks.
 * Never patch aicos_malloc, MPP video allocation, or the stock free routine.
 * V130 (SKIN/ANIM + heap_sys elastic loan), V131 (TFTPL/UIBSS/RELOC), and V132
 * (128 slots + dynamic LVGL cache budget boost + real-car HGE bg/base.jpg offload)
 * all share one reboot-recoverable switch (Settings -> Key System -> Memory Expansion).
 * GUI-owned slots survive disabling, including error unwind and cache eviction. */
#define MR_SLOTS       128u
#define MR_BANK_COUNT  5u
#define MR_LOAN_CAP    (204u*1024u)
#define MR_RESERVE     (512u*1024u)
#ifndef V138_LOAN_227K
#define V138_LOAN_227K 1
#endif
#if V138_LOAN_227K
#define MR_LARGEST     (227u*1024u) /* V138: 232,448 B (independent rollback via V138_LOAN_227K=0) */
#else
#define MR_LARGEST     (256u*1024u) /* V137 baseline: 262,144 B */
#endif
_Static_assert(MR_LARGEST == (V138_LOAN_227K ? 232448u : 262144u), "MR_LARGEST threshold check");
#ifndef MR_TEST
#ifdef AMM_PORT
#define MR_STOCK(n) am_get(DEC_HEAP,(n),100+__COUNTER__)
#define MR_STOCK_FREE(p) am_put(DEC_HEAP,(p))
#else
#define MR_STOCK(n)      ((uint32_t (*)(uint32_t))0x4013f162u)(n)
#define MR_STOCK_FREE(p) ((void (*)(int,uint32_t))0x401e2756u)(2,p)
#endif
#define MR_SKIN          0x40462d60u  /*  24,576 B ( 24.00 KiB) */
#define MR_ANIM          0x40429a20u  /*  47,072 B ( 45.97 KiB, past 4 KiB DEAD_BSS) */
#define MR_TFTPL         0x40480920u  /*  71,616 B ( 69.94 KiB, 32B aligned) */
#define MR_UIBSS         0x403b0000u  /*  81,920 B ( 80.00 KiB) */
#define MR_RELOC         0x40660000u  /* 130,816 B (127.75 KiB, stops before IPC) */
#endif
_Static_assert(MR_RELOC + 130816u == 0x4067ff00u, "MR_RELOC must stop before IPC");
_Static_assert(MR_ANIM  >= 0x40428a20u + 0x1000u, "MR_ANIM must start past DEAD_BSS");

typedef struct { uint32_t addr,bytes,loan; } MrBlock;
/* LOG2 190..198: four u32 words per page (36 u32s). Never perform I/O in decoder hooks. */
enum {
    SKIN_OK,ANIM_OK,HEAP_OK,RELEASED,
    FULL,CAP,QUERY,LOW,
    FRAG,OOM,POST,STOCK_FAIL,
    LAST_N,LAST_REASON,TRIMS,TRIM_BYTES,
    SYS_TOTAL,SYS_USED,SYS_FREE,SYS_MAX,
    CMA_TOTAL,CMA_USED,CMA_FREE,CMA_MAX,
    CACHE,EVICT,TRIM_BEFORE,TRIM_AFTER,
    RELEASE_BYTES,HEAP_PEAK,SKIP,SCENE,
    TFTPL_OK,UIBSS_OK,RELOC_OK,BANK_MASK,
    MR_COUNT
};
#ifdef MR_TEST
static unsigned md[MR_COUNT];
#else
static unsigned *md;
#endif
static __attribute__((noinline)) uint32_t mr_reject(unsigned reason,unsigned n){
    md[reason]++;
    md[LAST_N]=n;
    md[LAST_REASON]=reason;
    return 0;
}
#ifdef MR_TEST
static MrBlock mr_slots[MR_SLOTS];
#else
static MrBlock *mr_slots;
#endif
static unsigned mr_count;
static uint32_t mr_used,mr_borrow,mr_peak,mr_hits;
static uint8_t g_ext_inited,g_mem_reclaim_on,mr_probed,mr_reloc_cleared;
/* Small-to-large bank order keeps 127.75 KiB MR_RELOC & 80 KiB MR_UIBSS intact for large images. */
static const uint32_t mr_base[MR_BANK_COUNT]={MR_SKIN,MR_ANIM,MR_TFTPL,MR_UIBSS,MR_RELOC};
static const uint32_t mr_size[MR_BANK_COUNT]={24576u,47072u,71616u,81920u,130816u};
static const uint8_t  mr_stat_idx[MR_BANK_COUNT]={SKIN_OK,ANIM_OK,TFTPL_OK,UIBSS_OK,RELOC_OK};
#ifndef MR_WORDS
#define MR_WORDS(a) ((volatile uint32_t *)(uintptr_t)(a))
#endif
/* Last unexpected nonzero word: top 3 bits = (bank + 1) in 1..5 (never 0),
 * low 13 bits = 16-byte (4-word) offset inside bank (covers <= 128 KiB). 0 = clean. */
static uint16_t mr_bad;
static int mr_zero(unsigned bank,uint32_t a,uint32_t n){
    const volatile uint32_t *p=MR_WORDS(a);
    while(n){
        if(*p){
            uint32_t off=(a-mr_base[bank])+(uint32_t)(p-MR_WORDS(a))*4u;
            mr_bad=(uint16_t)(((bank+1u)<<13)|((off>>4)&0x1fffu));
            return 0;
        }
        p++;n-=4u;
    }
    return 1;
}
static void mr_enable(void){
#ifndef MR_TEST
    if(!mr_slots)return;
#endif
    if(!mr_probed){
        mr_probed=1u;
        for(unsigned i=0;i<MR_BANK_COUNT;i++){
            /* Bank 4 (MR_RELOC, 0x40660000..0x4067FF00) is outside stock .bss; clear once on first enable,
             * then enforce mr_zero() on every subsequent allocation/reuse. */
            if(i==4u && !mr_reloc_cleared){
                volatile uint32_t *p=MR_WORDS(mr_base[i]);
                for(uint32_t rem=mr_size[i];rem;rem-=4u)*p++=0u;
                mr_reloc_cleared=1u;
            }
            if(mr_zero(i,mr_base[i],mr_size[i]))g_ext_inited|=(uint8_t)(1u<<i);
        }
    }
    g_mem_reclaim_on=1u;
}
/* Active non-CMA static pool capacity (0 when disabled), added to LVGL cache budget
 * so animations stay resident without LRU thrashing or reducing CMA safety headroom. */
static uint32_t mr_cache_bonus(void){
    if(!g_mem_reclaim_on || !g_ext_inited)return 0u;
    uint32_t total=0u;
    for(unsigned i=0;i<MR_BANK_COUNT;i++)
        if(g_ext_inited&(1u<<i))total+=mr_size[i];
    for(unsigned i=0;i<mr_count;i++){
        unsigned tag=mr_slots[i].loan;
        if(tag && tag<=MR_BANK_COUNT && (g_ext_inited&(1u<<(tag-1))))
            total-=mr_slots[i].bytes;
    }
    return total;
}
/* One unlocked LRU entry per 500 ms, at most eight per episode.
 * Never release a live plane directly. Only the decoder owns its lifetime. */
static int mr_adaptive(void){return g_mem_reclaim_on && mrp_mode && g_ext_inited;}
static uint8_t mr_steps;
static int mr_trim_due(int busy){
    if(busy || g_ota_visible || g_offchg_active || g_was_proj)return 0;
    uint32_t q[4];
    if(!mr_used || (mrp_mode && (!mr_borrow || !pp_info(0,q) ||
        (q[2]>=MR_RESERVE && q[3]>=MR_LARGEST)))){
        mr_steps=0;return 0;
    }
    if(mr_steps>=8)return 0;
    md[TRIMS]++;md[TRIM_BEFORE]=mr_used;
    ++mr_steps;return 1;
}
static void mr_trim_done(void){
    md[TRIM_AFTER]=mr_used;
    md[TRIM_BYTES]+=md[TRIM_BEFORE]-mr_used;
}
static int mr_contains(uintptr_t p,uint32_t n){
#ifndef MR_TEST
    if(!mr_slots)return 0;
#endif
    for(unsigned i=0;i<MR_SLOTS;i++){
        MrBlock *b=mr_slots+i;
        if((!b->loan || b->loan>MR_BANK_COUNT) && n && n<=b->bytes && p>=b->addr && p-b->addr<=b->bytes-n)return 1;
    }
    return 0;
}
/* Sorted descriptors only. Never move a live image or change its address. */

/* loan: 0 static decoder, 1..5 AMM bank+1, otherwise original heap pointer. */
static void mr_insert(uint32_t a,uint32_t n,uint32_t loan)    {
        unsigned j=mr_count++;
        while(j && mr_slots[j-1].addr>a){mr_slots[j]=mr_slots[j-1];j--;}
        mr_slots[j]=(MrBlock){a,n,loan};
    }

static void mr_erase(unsigned i){
        --mr_count;
        for(unsigned j=i;j<mr_count;j++)mr_slots[j]=mr_slots[j+1];
        mr_slots[mr_count]=(MrBlock){0};
}

static __attribute__((noinline)) uint32_t mr_try(uint32_t n){
    if(mr_count>=MR_SLOTS)return mr_reject(FULL,n);
    uint32_t a=0,loan=0;
    while(g_ext_inited){
        unsigned bank=MR_BANK_COUNT;
        uint32_t best=~0u;
        for(unsigned i=0;i<MR_BANK_COUNT;i++){
            if(!(g_ext_inited&(1u<<i)) || n>mr_size[i])continue;
            uint32_t pos=mr_base[i],end=pos+mr_size[i];
            for(unsigned j=0;j<=mr_count;j++){
                uint32_t next=j<mr_count?mr_slots[j].addr:end;
                if(next<pos)continue;
                uint32_t gap=(next<end?next:end)-pos;
                if(gap>=n && gap<best){best=gap;bank=i;a=pos;}
                if(next>=end)break;
                pos=next+mr_slots[j].bytes;
            }
        }
        if(bank==MR_BANK_COUNT)break;
        if(mr_zero(bank,a,n)){md[mr_stat_idx[bank]]++;goto found;}
        g_ext_inited&=(uint8_t)~(1u<<bank);
    }
    /* Loans are charged until their exact decoder plane is freed. */
    uint32_t q[4]={0};
    if(n>MR_LOAN_CAP-mr_borrow)return mr_reject(CAP,n);
    if(!pp_info(0,q))return mr_reject(QUERY,n);
    if(q[2]<MR_RESERVE+n+128)return mr_reject(LOW,n);
    if(q[3]<MR_LARGEST)return mr_reject(FRAG,n);
    loan=PP_MALLOC(n+32);
    if(!loan)return mr_reject(OOM,n);
    if(loan<0x404ac52cu || loan>0x40660000u-n-32u || !pp_info(0,q) || q[2]<MR_RESERVE || q[3]<MR_LARGEST){
        PP_FREE(loan);return mr_reject(POST,n);
    }
    a=(loan+31u)&~31u;
    md[HEAP_OK]++;mr_borrow+=n;
    if(mr_borrow>md[HEAP_PEAK])md[HEAP_PEAK]=mr_borrow;
found:
    mr_insert(a,n,loan);
    mr_used+=n;mr_hits++;
    if(mr_used>mr_peak)mr_peak=mr_used;
    return a;
}
/* RV32 a0/a1 pair: raw address and original decoder length +31. */
__attribute__((noinline,used)) uint64_t mr_alloc(uint32_t bytes){
    uint32_t n=bytes+31u,p=0;
    if(mrp_mode && g_mem_reclaim_on && !g_ota_visible && !g_offchg_active &&
        !g_was_proj && bytes && bytes<=MR_LOAN_CAP)
        p=mr_try(n&~31u);
    else if(g_mem_reclaim_on)md[SKIP]++;
    if(!p){
        p=MR_STOCK(n);
        if(!p && md)md[STOCK_FAIL]++;
    }
    return ((uint64_t)n<<32)|p;
}
__attribute__((noinline,used)) void mr_release(uint32_t *field){
    uint32_t a=*field;
    *field=0;
    if(!a)return;
    if(mr_count) for(unsigned i=0;i<mr_count;i++){
        MrBlock *b=mr_slots+i;
        if(b->addr!=a)continue;
        uint32_t n=b->bytes,loan=b->loan;
        if(loan && loan<=MR_BANK_COUNT)return; /* CPU-only AMM marker */
        mr_erase(i);
        mr_used-=n;md[RELEASED]++;md[RELEASE_BYTES]+=n;
        if(loan){mr_borrow-=n;PP_FREE(loan);}
        else { volatile uint32_t *p=MR_WORDS(a); while(n){*p++=0;n-=4;} }
        return;
    }
    MR_STOCK_FREE(a);
}
