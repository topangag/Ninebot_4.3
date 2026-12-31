#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* ---- Mock Stock 1945 LVGL v9.1 Image Cache + CMA Query ---- */
#define ASUKA_CGOV_HOST_TEST 1

static uint32_t mock_cma[4] = { 1536u*1024u, 900u*1024u, 611u*1024u, 611u*1024u };
static uint32_t mock_sys[4] = { 1743u*1024u, 1046u*1024u, 697u*1024u, 615u*1024u };
static int pp_info(int kind, uint32_t *q) {
    const uint32_t *src = kind ? mock_cma : mock_sys;
    for (int i = 0; i < 4; i++) q[i] = src[i];
    return 1;
}

static int mock_cache_valid = 1;
static int mock_lock_cnt = 0;
static int mock_unlock_cnt = 0;
static uint32_t mock_evict_step = 32768u;
static uint32_t mock_pinned_floor = 65536u;

static int asuka_lv_mutex_lock(void *m) { (void)m; mock_lock_cnt++; return 0; }
static int asuka_lv_mutex_unlock(void *m) { (void)m; mock_unlock_cnt++; return 0; }

/* Include header declarations first, then bind mock pointer helper */
#include "cma_cache_gov.h"

static AsukaLvCacheHead mock_cache;

static AsukaLvCacheHead *asuka_cgov_cache_ptr(void) {
    if (!mock_cache_valid) return NULL;
    if (mock_cache.node_size != 0x18u) return NULL;
    if ((mock_cache.clz & 3u) || mock_cache.clz < 0x40200000u || mock_cache.clz > 0x4036CD00u) return NULL;
    return &mock_cache;
}

static uint8_t asuka_lv_cache_evict_one(void *c, void *ud) {
    AsukaLvCacheHead *h = (AsukaLvCacheHead *)c;
    (void)ud;
    if (h->size <= mock_pinned_floor) return 0u;
    if (h->size > mock_evict_step) h->size -= mock_evict_step;
    else h->size = mock_pinned_floor;
    return 1u;
}

/* Mock detach hook + lazy cover alloc/free in os39_meta.h */
static int mock_detach_cnt = 0;
static void os39_meta_detach_cover(void) { mock_detach_cnt++; }
#define OS39_META_HAS_DETACH_HOOK 1
#include "os39_meta.h"

int main(void) {
    /* 1. Verify exact LVGL v9.1 lv_cache_t ABI offsets from 0x401C75AC..0x401C760E */
    assert(__builtin_offsetof(AsukaLvCacheHead, clz) == 0x00u);
    assert(__builtin_offsetof(AsukaLvCacheHead, node_size) == 0x04u);
    assert(__builtin_offsetof(AsukaLvCacheHead, max_size) == 0x08u);
    assert(__builtin_offsetof(AsukaLvCacheHead, size) == 0x0Cu);
    assert(__builtin_offsetof(AsukaLvCacheHead, mutex_head) == 0x1Cu);

    /* 2. Reject invalid ABI / uninitialized cache pointer safely */
    memset(&mock_cache, 0, sizeof(mock_cache));
    memset(&g_cgov, 0, sizeof(g_cgov));
    assert(asuka_cache_set_budget(ASUKA_CACHE_BUDGET_HOME, 1u) == 0);
    assert(g_cgov.abi_ok == 0u);

    /* 3. Valid stock 1 MiB cache shrinks to 768 KiB (Home) -> evicts excess down to <= 768 KiB */
    mock_cache.clz = 0x40307224u;
    mock_cache.node_size = 0x18u;
    mock_cache.max_size = 1024u * 1024u;
    mock_cache.size = 896u * 1024u;
    assert(asuka_cache_set_budget(ASUKA_CACHE_BUDGET_HOME, 1u) == 1);
    assert(g_cgov.abi_ok == 1u && g_cgov.scene == 1u);
    assert(mock_cache.max_size == ASUKA_CACHE_BUDGET_HOME);
    assert(mock_cache.size <= ASUKA_CACHE_BUDGET_HOME && mock_cache.size == 768u * 1024u);
    assert(mock_lock_cnt == 1 && mock_unlock_cnt == 1);
    assert(g_cgov.evict_cnt == 4u);

    /* 4. Menu budget (128 KiB) + Low budget (64 KiB) evict further cleanly */
    assert(asuka_cache_set_budget(ASUKA_CACHE_BUDGET_MENU, 2u) == 1);
    assert(mock_cache.max_size == ASUKA_CACHE_BUDGET_MENU && mock_cache.size == ASUKA_CACHE_BUDGET_MENU);
    assert(asuka_cache_set_budget(ASUKA_CACHE_BUDGET_LOW, 3u) == 1);
    assert(mock_cache.max_size == ASUKA_CACHE_BUDGET_LOW && mock_cache.size == ASUKA_CACHE_BUDGET_LOW);

    /* 5. CMA pressure watchdog triggers when contiguous CMA < 96 KiB outside CarPlay, suppressed inside CarPlay */
    mock_cache.size = 256u * 1024u;
    mock_cma[3] = 80u * 1024u;
    asuka_cache_tick_pressure(1000u, 1); /* CarPlay active: must NOT evict */
    assert(g_cgov.pressure_cnt == 0u && mock_cache.size == 256u * 1024u);
    assert(g_cgov.cma_contig_min == 80u * 1024u);
    asuka_cache_tick_pressure(1500u, 0); /* Non-CarPlay: must gently evict half */
    assert(g_cgov.pressure_cnt == 1u && mock_cache.size == 128u * 1024u);

    mock_cma[2]=mock_cma[3]=0;
    asuka_cache_tick_pressure(2000u,1);
    mock_cma[2]=mock_cma[3]=400u*1024u;
    asuka_cache_tick_pressure(2500u,0);
    assert(!g_cgov.cma_free_min && !g_cgov.cma_contig_min);
    uint32_t q[4]={0,0,0,400u*1024u};
    assert(asuka_cache_reclaim_cma(391680u,q) && mock_cache.size==128u*1024u);
    q[3]=200u*1024u;
    assert(asuka_cache_reclaim_cma(391680u,q) && mock_cache.size==96u*1024u);
    mock_cma[3]=q[3]=200u*1024u;
    assert(!asuka_cache_reclaim_cma(391680u,q) && mock_cache.size==65536u);

    /* 6. os39_meta lazy cover_rgb565 allocation + detach hook before free */
    assert(g_meta.cover_rgb565 == NULL);
    assert(sizeof(Os39MetaState) < 256u); /* Proves 5202 B removed from .bss */
    uint8_t cpkt[12 + 8 + 867];
    memset(cpkt, 0, sizeof(cpkt));
    cpkt[0]='N'; cpkt[1]='3'; cpkt[2]='M'; cpkt[3]='D';
    cpkt[4]=OS39_META_VER; cpkt[5]=OS39_PKT_COVER;
    cpkt[6]=1; cpkt[10]=875&255; cpkt[11]=875>>8;
    cpkt[12]=0x34; cpkt[13]=0x12; /* track_id=0x1234 */
    cpkt[16]=0; cpkt[17]=6;
    cpkt[20]=0xAA; cpkt[35]=0x55;
    assert(os39_meta_rx_packet(cpkt,36,1999u)!=1 && !g_meta.cover_rgb565);
    for(unsigned i=0;i<6;i++){
        cpkt[16]=i;cpkt[18]=i*867;cpkt[19]=(i*867)>>8;
        assert(os39_meta_rx_packet(cpkt, sizeof(cpkt), 2000u+i) == 1);
        if(i<5)assert(!g_meta.music.has_cover);
    }
    assert(g_meta.cover_rgb565 != NULL && g_meta.music.has_cover == 1u);
    assert(g_meta.cover_rgb565[0] == 0xAAu && g_meta.cover_rgb565[15] == 0x55u);
    os39_meta_clear_music();
    assert(mock_detach_cnt == 1 && g_meta.cover_rgb565 == NULL && g_meta.music.has_cover == 0u);

    printf("V72_CACHE_MEM_TEST_PASS (cgov_abi + dynamic_budgets + pressure_evict + lazy_cover_2x5202B)\n");
    return 0;
}
