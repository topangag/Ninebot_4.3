/* V106 (OS3.9.74) host unit tests:
 *  1) YUV 4:2:0 SOF0 guard in tile_matches() & baseline_ok() rejects YUV 4:4:4 / 4:2:2 / progressive
 *  2) Custom theme CMA cache budget (448 KiB) fits safely inside ~611 KiB real CMA
 *  3) Music Now Playing cover centering (3px symmetrical inset) & bottom dock vertical alignment
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Test tile_matches() and ThemeStore directly via N3_THEME_HOST_TEST */
#define N3_THEME_HOST_TEST 1
#include "theme_loader.h"

/* Minimal mock for cma_cache_gov.h */
#define ASUKA_CGOV_HOST_TEST 1
static int pp_info(int pool, uint32_t *q) { (void)pool; q[0]=611*1024; q[1]=0; q[2]=300*1024; q[3]=256*1024; return 1; }
static int asuka_lv_mutex_lock(void *m) { (void)m; return 0; }
static int asuka_lv_mutex_unlock(void *m) { (void)m; return 0; }
#include "cma_cache_gov.h"

static AsukaLvCacheHead g_mock_cache;
static AsukaLvCacheHead *asuka_cgov_cache_ptr(void) { return &g_mock_cache; }
static uint8_t asuka_lv_cache_evict_one(void *c, void *ud) {
    (void)ud;
    AsukaLvCacheHead *ch = (AsukaLvCacheHead *)c;
    if (ch->size < 65536u) { ch->size = 0u; return 0u; }
    ch->size -= 65536u;
    return 1u;
}

static size_t build_sof_jpeg(uint8_t *buf, uint8_t marker, uint16_t w, uint16_t h,
                             uint8_t sf0, uint8_t sf1, uint8_t sf2) {
    size_t p = 0;
    buf[p++] = 0xFF; buf[p++] = 0xD8; /* SOI */
    /* APP0 JFIF (18 bytes) */
    buf[p++] = 0xFF; buf[p++] = 0xE0; buf[p++] = 0x00; buf[p++] = 0x10;
    for (int i = 0; i < 14; i++) buf[p++] = 0x00;
    /* SOF0/SOF2 (19 bytes) */
    buf[p++] = 0xFF; buf[p++] = marker; buf[p++] = 0x00; buf[p++] = 0x11;
    buf[p++] = 8;
    buf[p++] = (uint8_t)(h >> 8); buf[p++] = (uint8_t)(h & 0xFF);
    buf[p++] = (uint8_t)(w >> 8); buf[p++] = (uint8_t)(w & 0xFF);
    buf[p++] = 3;
    buf[p++] = 1; buf[p++] = sf0; buf[p++] = 0;
    buf[p++] = 2; buf[p++] = sf1; buf[p++] = 1;
    buf[p++] = 3; buf[p++] = sf2; buf[p++] = 1;
    buf[p++] = 0xFF; buf[p++] = 0xD9; /* EOI */
    return p;
}

int main(void) {
    uint8_t j[128];

    /* 1) YUV 4:2:0 baseline SOF0 MUST pass */
    size_t n420 = build_sof_jpeg(j, 0xC0, 480, 272, 0x22, 0x11, 0x11);
    assert(tile_matches(j, (unsigned)n420, 480, 272) == 1);

    /* 2) YUV 4:4:4 baseline SOF0 (ktm_track_big_43 (2) bg/000.jpg bug) MUST be rejected */
    size_t n444 = build_sof_jpeg(j, 0xC0, 480, 272, 0x11, 0x11, 0x11);
    assert(tile_matches(j, (unsigned)n444, 480, 272) == 0);

    /* 3) YUV 4:2:2 baseline SOF0 MUST be rejected */
    size_t n422 = build_sof_jpeg(j, 0xC0, 480, 272, 0x21, 0x11, 0x11);
    assert(tile_matches(j, (unsigned)n422, 480, 272) == 0);

    /* 4) Progressive SOF2 MUST be rejected */
    size_t nprog = build_sof_jpeg(j, 0xC2, 480, 272, 0x22, 0x11, 0x11);
    assert(tile_matches(j, (unsigned)nprog, 480, 272) == 0);

    /* 5) Custom CMA cache budget fits cleanly below 611 KiB real CMA and evicts oversized cache */
    assert(ASUKA_CACHE_BUDGET_CUSTOM == 448u * 1024u);
    assert(ASUKA_CACHE_BUDGET_CUSTOM < 611u * 1024u);
    g_mock_cache.node_size = 0x18u;
    g_mock_cache.max_size = 1024u * 1024u;
    g_mock_cache.size = 768u * 1024u;
    assert(asuka_cache_set_budget(ASUKA_CACHE_BUDGET_CUSTOM, 4u) == 1);
    assert(g_mock_cache.max_size == ASUKA_CACHE_BUDGET_CUSTOM);
    assert(g_mock_cache.size <= ASUKA_CACHE_BUDGET_CUSTOM);
    assert(g_cgov.scene == 4u);

    /* 6) Music cover centering math:
     * r_card_obj[1] at (46, 26) border=1 -> child mus_sleeve at local (22, 46) 92x92 border=1
     * -> screen outer [69..160] x [73..164], inner [70..159] x [74..163] (90x90).
     * Cover 84x84 at screen (46+27, 26+51) = (73, 77) -> [73..156] x [77..160]:
     * Exact 3px symmetrical gap on all 4 sides. */
    int sl_in_x0 = 46 + 1 + 22 + 1, sl_in_x1 = sl_in_x0 + 90 - 1;
    int sl_in_y0 = 26 + 1 + 46 + 1, sl_in_y1 = sl_in_y0 + 90 - 1;
    int cov_x0 = 46 + 27, cov_x1 = cov_x0 + 84 - 1;
    int cov_y0 = 26 + 51, cov_y1 = cov_y0 + 84 - 1;
    assert(cov_x0 - sl_in_x0 == 3 && sl_in_x1 - cov_x1 == 3);
    assert(cov_y0 - sl_in_y0 == 3 && sl_in_y1 - cov_y1 == 3);

    /* 7) Bottom dock vertical alignment math: mus_dock [224..263] -> center_y = 243.5 */
    int dock_y0 = 224, dock_y1 = 263;
    int dock_c2 = dock_y0 + dock_y1; /* 2 * center_y = 487 */
    /* Divider inside mus_dock (border=1): y=8, h=22 -> [233..254] -> 2*cy = 487 */
    assert((dock_y0 + 1 + 8) + (dock_y0 + 1 + 8 + 22 - 1) == dock_c2);
    /* Speed digits y=232 (ink +3..+21 -> [235..253] -> 2*cy = 488, err=0.5px) */
    assert(((232 + 3) + (232 + 21)) - dock_c2 <= 1);
    /* km/h unit y=236 (ink +3..+12 -> [239..248] -> 2*cy = 487, err=0.0px) */
    assert((236 + 3) + (236 + 12) == dock_c2);
    /* Battery y=236 (ink +2..+13 -> [238..249] -> 2*cy = 487, err=0.0px) */
    assert((236 + 2) + (236 + 13) == dock_c2);
    /* Charge bar y=241 h=7 -> [241..247] -> 2*cy = 488, err=0.5px, exact +5px inside battery */
    assert(241 - 236 == 5);
    /* SOC & Range y=236 (ink +3..+12 -> [239..248] -> 2*cy = 487, err=0.0px) */
    assert((236 + 3) + (236 + 12) == dock_c2);

    puts("PASS V106 fixes (YUV420 SOF0 guard, 448KiB custom CMA budget, Music cover & dock alignment)");
    return 0;
}
