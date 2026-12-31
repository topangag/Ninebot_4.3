#pragma once
/* Only the GUI owner writes the ledger. Original allocation addresses never
 * change. Decoder imports may predate the hook. No lock across stock calls. */
enum { SYS_HEAP, MPP_HEAP, DEC_HEAP, HEAP_KINDS, TRACK_N=112 };
typedef struct { uint32_t raw,size; uint16_t site; uint8_t kind,reserved; } Allocation;
typedef struct {
    Allocation rec[TRACK_N];
    uint32_t live[3],peak[3],count,max_count,failed,foreign,overflow,invalid;
    uint32_t udp[256],batch[72],prefix[48];
    uint32_t sp_top,sp_bottom,work_busy,collisions;
    uint32_t incomplete;
} AmControl;
static AmControl *amc;
static uint32_t am_boot,am_boot_n;
#ifndef AMM_MOCK
static uint32_t native_get(unsigned kind,uint32_t n){
    if(kind==MPP_HEAP)return asuka_mpp_phy_alloc(n);
    if(kind==DEC_HEAP)return ((uint32_t (*)(uint32_t))0x4013f162u)(n);
    return ((uint32_t (*)(uint32_t))0x4016E9BCu)(n);
}
static void native_put(unsigned kind,uint32_t p){
    if(kind==MPP_HEAP)asuka_mpp_phy_free(p);
    else if(kind==DEC_HEAP)((void (*)(int,uint32_t))0x401e2756u)(2,p);
    else ((void (*)(uint32_t))0x4016EA76u)(p);
}
#endif
static void am_track(unsigned kind,uint32_t raw,uint32_t n,unsigned site){
    if(!amc)return;
    if(!raw){amc->failed++;return;}
    /* Reserve 32 records for the OS and display under decoder pressure. */
    unsigned limit=kind==DEC_HEAP?TRACK_N-32:TRACK_N;
    for(unsigned i=0;i<limit;i++){
        Allocation *a=amc->rec+i;
        if(a->raw)continue;
        *a=(Allocation){raw,n,site,kind,0};
        unsigned used=amc->live[kind]+=n;
        if(used>amc->peak[kind])amc->peak[kind]=used;
        if(++amc->count>amc->max_count)amc->max_count=amc->count;
        return;
    }
    /* Preserve stock availability. Report incomplete accounting explicitly. */
    amc->overflow++;amc->incomplete|=1u<<kind;
}
static __attribute__((noinline)) uint32_t am_get(unsigned kind,uint32_t n,unsigned site){
    if(!n || n>0x800000u)return 0;
    uint32_t p=native_get(kind,n);
    am_track(kind,p,n,site);
    return p;
}
static __attribute__((noinline)) void am_put(unsigned kind,uint32_t p){
    if(!p)return;
    if(amc){
        if(p==am_boot || p==(uintptr_t)amc){amc->invalid++;return;}
        for(unsigned i=0;i<TRACK_N;i++){
            Allocation *a=amc->rec+i;
            if(a->raw!=p)continue;
            if(a->kind!=kind){amc->invalid++;return;}
            amc->live[kind]-=a->size;
            a->raw=0;amc->count--;
            native_put(kind,p);return;
        }
        if(kind!=DEC_HEAP && !(amc->incomplete&(1u<<kind))){amc->invalid++;return;}
        amc->foreign++;
    }
    native_put(kind,p);
}
static void am_start(uint32_t p,uint32_t n){
    am_boot=p;am_boot_n=n;
    AmControl *c=(AmControl*)(uintptr_t)native_get(SYS_HEAP,sizeof(*c));
    if(!c)return;
    fx_zero(c,sizeof(*c));amc=c;
    am_track(SYS_HEAP,am_boot,am_boot_n,0);
    am_track(SYS_HEAP,(uintptr_t)c,sizeof(*c),1);
}
static inline void am_sample(void){
#if defined(__riscv)
    uintptr_t sp;
    __asm__ volatile("mv %0, sp":"=r"(sp));
    if(amc){
        if(!amc->sp_bottom || sp<amc->sp_bottom)amc->sp_bottom=sp;
        if(sp>amc->sp_top)amc->sp_top=sp;
    }
#endif
}
static int am_take(unsigned bit){
    am_sample();
    if(!amc)return 0;
    if(amc->work_busy&bit){amc->collisions++;return 0;}
    amc->work_busy|=bit;
    return 1;
}
static void am_done(unsigned bit){amc->work_busy&=~bit;}
#define AMM_PORT 1
#define PP_MALLOC(n) am_get(SYS_HEAP,(n),100+__COUNTER__)
#define PP_FREE(p) am_put(SYS_HEAP,(p))
#undef asuka_mpp_phy_alloc
#undef asuka_mpp_phy_free
#define asuka_mpp_phy_alloc(n) am_get(MPP_HEAP,(n),100+__COUNTER__)
#define asuka_mpp_phy_free(p) am_put(MPP_HEAP,(p))
