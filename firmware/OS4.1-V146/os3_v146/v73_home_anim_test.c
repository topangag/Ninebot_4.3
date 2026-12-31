#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "home_anim.h"

/* ---- Mock environment for home_ge_comp.h ---- */
#define ASUKA_HOME_GE_HOST_TEST 1
#define ASUKA_GE_ERR_NONE     0u
#define ASUKA_GE_ERR_BUSY     1u
#define ASUKA_GE_ERR_HW_ERR   2u
#define ASUKA_GE_ERR_TIMEOUT  3u

#define ASUKA_GE_OP_FILLRECT    1u
#define ASUKA_GE_OP_BITBLT      2u
#define ASUKA_GE_OP_BLEND       4u
#define ASUKA_GE_OP_SCALE       5u
#define ASUKA_GE_OP_SCALE_BLEND 6u

#define ASUKA_GE_FMT_RGB565     14u

#define ASUKA_GE_CLIENT_WALLPAPER 3u
#define ASUKA_GE_CLIENT_HOME_COMP 2u

#define ASUKA_GE_CAP_COPY   (1u << 0)
#define ASUKA_GE_CAP_ROI    (1u << 1)
#define ASUKA_GE_CAP_BLEND  (1u << 2)
#define ASUKA_GE_CAP_SCALE  (1u << 3)
#define ASUKA_GE_CAP_PSRAM  (1u << 4)

typedef struct { int dummy; } lv_obj_t;
typedef struct {
    uint32_t header0;
    uint16_t w, h, stride, reserved;
    uint32_t data_size;
    const void *data;
    const void *extra;
} LvImgDsc;
typedef struct {
    uint32_t prefix[7];
    const LvImgDsc *decoded;
    uint32_t tail[7];
} VeDecoder;
typedef struct {
    uint32_t op;
    void    *dst_ptr;
    uint32_t dst_stride;
    const void *src_ptr;
    uint32_t src_stride;
    uint16_t src_x, src_y, src_w, src_h;
    uint16_t dst_x, dst_y, dst_w, dst_h;
    uint32_t color;
    uint8_t  src_fmt, alpha_mode, global_alpha, ck_en;
} AsukaGe2dOpDesc;

static uint32_t mock_time = 1000u;
#define VE_TIME() (mock_time)
static int fragment_on_alloc;
static uint32_t mock_sys_free = 800u * 1024u;
static uint32_t mock_cma_contig = 540u * 1024u;
static int mock_ge_ready = 1;
static int mock_alloc_cnt = 0;
static int mock_free_cnt = 0;
static int mock_submit_cnt = 0;
static uint32_t mock_last_op = 0;
static uint8_t mock_last_alpha = 0;
static uint16_t mock_last_sw = 0, mock_last_dw = 0;

static uint8_t mock_pool[4][261120u + 128u] __attribute__((aligned(64)));
static int mock_pool_used[4];

static int pp_info(int kind, uint32_t *q) {
    if (kind == 0) { q[0] = 1743u*1024u; q[1] = 0; q[2] = mock_sys_free; q[3] = fragment_on_alloc && mock_alloc_cnt!=mock_free_cnt ? 65536u : mock_sys_free; }
    else { q[0] = 1536u*1024u; q[1] = 0; q[2] = mock_cma_contig; q[3] = mock_cma_contig; }
    return 1;
}
static uintptr_t mock_pp_malloc(uint32_t sz) {
    (void)sz;
    for (int i = 0; i < 4; i++) {
        if (!mock_pool_used[i]) { mock_pool_used[i] = 1; mock_alloc_cnt++; return (uintptr_t)&mock_pool[i][0]; }
    }
    return 0u;
}
static void mock_hge_free(uintptr_t p) {
    for (int i = 0; i < 4; i++) {
        if ((uintptr_t)&mock_pool[i][0] == p && mock_pool_used[i]) { mock_pool_used[i] = 0; mock_free_cnt++; }
    }
}
#define PP_MALLOC(sz) mock_pp_malloc(sz)
#define PP_FREE(p)    mock_hge_free((uintptr_t)(p))

static uint16_t mock_ve_pixels[480u * 272u] __attribute__((aligned(64)));
static LvImgDsc mock_ve_dsc = { 0x1219u, 480u, 272u, 960u, 0u, 261120u, mock_ve_pixels, NULL };
static int mock_ve_open_cnt = 0, mock_ve_close_cnt = 0;
static int ve_open(VeDecoder *d, const char *p, const uint32_t *a) {
    (void)p; (void)a;
    mock_ve_open_cnt++;
    d->decoded = &mock_ve_dsc;
    return 1;
}
static void ve_close(VeDecoder *d) { d->decoded = NULL; mock_ve_close_cnt++; }
static int ve_valid(const LvImgDsc *d, unsigned w, unsigned h) {
    return d && d->w == w && d->h == h && d->header0 == 0x1219u;
}

static const void *mock_bg_src = NULL;
static lv_obj_t *other_bg;
static const void *other_src;
static int reject_change;
static int mock_cache_drops = 0, mock_invalidates = 0;
static const void *lv_image_get_src(lv_obj_t *o) { return o==other_bg?other_src:mock_bg_src; }
static void lv_image_set_src(lv_obj_t *o, const void *s) { if(!reject_change){if(o==other_bg)other_src=s;else mock_bg_src=s;} }
static void lv_image_cache_drop(const void *s) { (void)s; mock_cache_drops++; }
static void lv_obj_invalidate(const lv_obj_t *o) { (void)o; mock_invalidates++; }

static int asuka_ge2d_sched_can_run(uint8_t client, uint8_t caps) {
    (void)client; (void)caps;
    return mock_ge_ready;
}
static int asuka_ge2d_is_quarantined(uintptr_t p){(void)p;return 0;}
static uint8_t asuka_ge2d_sched_submit(uint8_t client, const AsukaGe2dOpDesc *d) {
    (void)client;
    mock_submit_cnt++;
    mock_last_op = d->op;
    mock_last_alpha = d->global_alpha;
    mock_last_sw = d->src_w;
    mock_last_dw = d->dst_w;
    mock_time += 2u;
    return ASUKA_GE_ERR_NONE;
}

#include "home_ge_comp.h"

static void test_home_anim_spec(void) {
    assert(ha_dur_ms(0) == 440u && ha_hdur_ms(0) == 390u && ha_enter_dur_ms(0) == 462u);
    assert(ha_dur_ms(1) == 310u && ha_hdur_ms(1) == 280u && ha_enter_dur_ms(1) == 325u);
    assert(ha_dur_ms(2) == 0u   && ha_hdur_ms(2) == 0u   && ha_enter_dur_ms(2) == 0u);

    assert(ha_ease_out_cubic(0) == 0 && ha_ease_out_cubic(1024) == 1024);
    assert(ha_ease_out_back(700) > 1024 && ha_ease_out_back(1024) == 1024);
    assert(ha_sin_pi_q8(512) == 256 && ((ha_sin_pi_q8(512) * 15 + 256) >> 9) == 8);

    /* Scene A: Entry stagger (0 / +55 / +95 / +225 ms -> 130ms card stagger) */
    ha_reset();
    ha_trigger_enter(1000u, 0u);
    ha_tick(1000u, 0u, 1, 0, 0, 0, 1, 0);
    assert(g_ha.any_active == 1u && g_ha.bg_scale_q10 == 1106 && g_ha.ring_dy == 14 && g_ha.ring_opa == 26);
    ha_tick(1150u, 0u, 1, 0, 0, 0, 1, 0);
    assert(g_ha.card_x[0] < 319 + 28 && g_ha.card_x[1] == 319 + 28);
    ha_tick(1700u, 0u, 1, 0, 0, 0, 1, 0);
    assert(g_ha.any_active == 0u && g_ha.bg_scale_q10 == 1024 && g_ha.ring_dy == 0 && g_ha.ring_opa == 255u);
    assert(g_ha.sb_x == 4 && g_ha.sb_w == 34 && g_ha.sb_h == 206 && g_ha.sb_bg_opa == 145u);

    /* Scene B: Sidebar expand (32ms/row top-down + 130ms card stagger + 0.92x/0.78 depth) & collapse (20ms/row bottom-up) */
    ha_tick(2000u, 0u, 1, 1, 0, 0, 1, 0);
    ha_tick(2090u, 0u, 1, 1, 0, 0, 1, 0);
    assert(g_ha.sb_txt_opa[0] > g_ha.sb_txt_opa[2] && g_ha.sb_txt_opa[4] == 0u);
    assert(g_ha.card_x[0] > 319 && g_ha.card_x[1] == 319);
    ha_tick(2600u, 0u, 1, 1, 0, 0, 1, 0);
    assert(g_ha.sb_w == 152 && g_ha.sb_h == 208 && g_ha.sb_bg_opa == 209u && g_ha.bg_scale_q10 == 942 && g_ha.ring_opa == 199u);
    ha_tick(3000u, 0u, 1, 0, 0, 0, 1, 0);
    ha_tick(3050u, 0u, 1, 0, 0, 0, 1, 0);
    assert(g_ha.sb_txt_opa[4] < g_ha.sb_txt_opa[0]);
    ha_tick(3700u, 0u, 1, 0, 0, 0, 1, 0);
    assert(g_ha.any_active == 0u && g_ha.sb_w == 34 && g_ha.bg_scale_q10 == 1024);

    /* Scene C: Sub-page morph (130ms stagger, 165ms cover delay, 12ms/col bar wave, dot width conserved) */
    ha_tick(4000u, 0u, 1, 0, 1, 3, 1, 0);
    ha_tick(4100u, 0u, 1, 0, 1, 3, 1, 0);
    assert(g_ha.sub_p_top > 0 && g_ha.sub_p_bot == 0 && g_ha.cov_opa == 255u && g_ha.dot0_w + g_ha.dot1_w == 16);
    assert(ha_trip_bar_q10(4100u, 0u, 0, 0) > ha_trip_bar_q10(4100u, 0u, 0, 6));
    ha_tick(4700u, 0u, 1, 0, 1, 3, 1, 0);
    assert(g_ha.any_active == 0u && g_ha.dot0_w == 4 && g_ha.dot1_w == 12);
    assert(g_ha.acc_top_rgb == 0x00F0B5u && g_ha.acc_bot_rgb == 0x52BBFFu);

    /* Scene D: Focus capsule stretch */
    ha_tick(5000u, 0u, 1, 1, 1, 0, 1, 0);
    ha_tick(5195u, 0u, 1, 1, 1, 0, 1, 0);
    assert(g_ha.hl_stretch_px >= 7);
    ha_tick(5500u, 0u, 1, 1, 1, 0, 1, 0);
    assert(g_ha.hl_stretch_px == 0 && g_ha.hl_y == 4);

    /* OPT_ANIM_FAST==2 snap */
    ha_trigger_enter(6000u, 2u);
    ha_tick(6000u, 2u, 1, 1, 0, 2, 1, 0);
    assert(g_ha.any_active == 0u && g_ha.sb_w == 152 && g_ha.hl_y == 84);
}

static void test_home_ge_comp(void) {
    lv_obj_t bg = {0};

    /* 1. Main wallpaper offload via VE open -> GE2D BITBLT -> immediate VE close (382.5 KiB CMA freed!) */
    assert(asuka_home_ge_prepare_wallpaper(&bg, "L:/ring.jpg") == 1);
    assert(g_hge_stats.wp_ready == 1u && g_hge_stats.wp_offloads == 1u);
    assert(mock_ve_open_cnt == 1 && mock_ve_close_cnt == 1);
    assert(mock_cache_drops >= 2); /* V74: drops ring.jpg before ve_open AND after binding wp_dsc */
    assert(mock_bg_src == (const void *)&g_hge_wp_dsc);
    assert(mock_alloc_cnt == 1 && mock_free_cnt == 0);

    /* 2. Entry zoom 1.08x (1106) -> GE2D SCALER0 ROI upscale, binds anim_dsc */
    int inv_before = mock_invalidates;
    assert(asuka_home_ge_compose_bg(&bg, 1000u, 1106, 255u, 0) == 1);
    assert(g_hge_stats.anim_live == 1u && g_hge_stats.scale_ops == 1u && g_hge_stats.blend_ops == 0u);
    assert(mock_last_op == ASUKA_GE_OP_SCALE && mock_last_sw < 480u && mock_last_dw == 480u);
    assert(mock_bg_src == (const void *)&g_hge_anim_dsc);
    assert(mock_invalidates == inv_before + 1);

    /* 2b. V77 pacing: burst 8ms later MUST NOT re-submit GE2D or re-invalidate bg_img! */
    assert(asuka_home_ge_compose_bg(&bg, 1008u, 1070, 255u, 0) == 1);
    assert(g_hge_stats.scale_ops == 1u && mock_invalidates == inv_before + 1);

    /* 3. Sidebar depth 0.92x (942) + 0.78 alpha (199) after >=33ms -> FILLRECT + SCALE_BLEND */
    assert(asuka_home_ge_compose_bg(&bg, 1040u, 942, 199u, 0) == 1);
    assert(mock_last_op == ASUKA_GE_OP_SCALE_BLEND && mock_last_alpha == 199u && mock_last_dw < 480u);
    assert(g_hge_stats.blend_ops == 1u && g_hge_stats.scale_ops == 2u);

    /* 4. Settle to static (1024, 255): frees temporary anim surface immediately, returns to wp_dsc */
    assert(asuka_home_ge_compose_bg(&bg, 1100u, 1024, 255u, 0) == 0);
    assert(g_hge_stats.anim_live == 0u && mock_bg_src == (const void *)&g_hge_wp_dsc);
    assert(mock_free_cnt == 1);

    /* 5. 0ms CarPlay / Alert preemption releases ALL buffers cleanly */
    asuka_home_ge_release_obj(&bg);
    assert(g_hge_stats.wp_ready == 0u && mock_bg_src == NULL);
    assert(mock_alloc_cnt == mock_free_cnt);
}

int main(void) {
    test_home_anim_spec();
    test_home_ge_comp();
    printf("V77_HOME_ANIM_TEST_PASS (spec_curves + SceneA/B/C/D + wp_offload + 60Hz_pacing + SCALER0_BLEND + 0ms_preempt)\n");
    return 0;
}
