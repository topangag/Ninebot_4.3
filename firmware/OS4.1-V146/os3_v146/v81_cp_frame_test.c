#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "cp_frame_dedup.h"

#define W 480u
#define H 272u
#define WORDS (W * H / 2u)

static uint16_t base_fb[W * H];
static uint16_t test_fb[W * H];

static int old_v80_stride64_dup(const uint32_t *s32, const uint32_t *old, uint32_t words) {
    uint32_t dup_i = 0u;
    if (s32[words - 1u] == old[words - 1u] && s32[words / 2u] == old[words / 2u]) {
        while (dup_i < words && s32[dup_i] == old[dup_i]) dup_i += 64u;
    }
    return dup_i >= words;
}

static void fill_rect(uint16_t *fb, uint32_t x0, uint32_t y0, uint32_t rw, uint32_t rh, uint16_t col) {
    for (uint32_t y = y0; y < y0 + rh && y < H; y++)
        for (uint32_t x = x0; x < x0 + rw && x < W; x++)
            fb[y * W + x] = col;
}

int main(void) {
    for (uint32_t i = 0; i < W * H; i++) base_fb[i] = (uint16_t)((i * 17u) ^ 0x3141u);
    memcpy(test_fb, base_fb, sizeof(base_fb));

    /* 1. True duplicate MUST be detected as duplicate */
    assert(cp_frame_is_dup_fast((const uint32_t *)test_fb, (const uint32_t *)base_fb, WORDS) == 1);

    /* 2. Prove V80 stride-64 had a real blind spot for a 24x24 nav icon at (4, 4) */
    fill_rect(test_fb, 4, 4, 24, 24, 0xF800u);
    assert(old_v80_stride64_dup((const uint32_t *)test_fb, (const uint32_t *)base_fb, WORDS) == 1); /* old BUG! */
    assert(cp_frame_is_dup_fast((const uint32_t *)test_fb, (const uint32_t *)base_fb, WORDS) == 0); /* V81 FIXED! */

    /* 3. Exhaustively test 24x24 patches across the entire 480x272 screen (step 7x7): ZERO false drops! */
    uint32_t patches_checked = 0u;
    for (uint32_t y = 0; y <= H - 24u; y += 7u) {
        for (uint32_t x = 0; x <= W - 24u; x += 7u) {
            memcpy(test_fb, base_fb, sizeof(base_fb));
            fill_rect(test_fb, x, y, 24, 24, 0x07E0u);
            assert(cp_frame_is_dup_fast((const uint32_t *)test_fb, (const uint32_t *)base_fb, WORDS) == 0);
            patches_checked++;
        }
    }

    /* 4. Thin horizontal progress bar (24x2), vertical nav arrow stem (2x24), subtitle (40x8), 4 edges */
    const uint32_t cases[][4] = {
        {10, 260, 24, 2},   /* progress bar */
        {19, 100, 2, 24},   /* thin vertical line */
        {200, 240, 40, 8},  /* subtitle */
        {0, 0, 2, 1},       /* top-left corner */
        {478, 0, 2, 1},     /* top-right corner */
        {0, 271, 2, 1},     /* bottom-left corner */
        {478, 271, 2, 1},   /* bottom-right corner */
    };
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        memcpy(test_fb, base_fb, sizeof(base_fb));
        fill_rect(test_fb, cases[i][0], cases[i][1], cases[i][2], cases[i][3], 0xFFFFu);
        assert(cp_frame_is_dup_fast((const uint32_t *)test_fb, (const uint32_t *)base_fb, WORDS) == 0);
    }

    /* 5. Per-stage latency & drop attribution */
    CpLatencyStats st;
    cp_lat_reset(&st);
    cp_lat_record_shown(&st, 1050, 1000, 3, 2, 1);
    cp_lat_record_shown(&st, 1066, 1000, 4, 1, 2);
    cp_lat_record_drop(&st, CP_DROP_DUP);
    cp_lat_record_drop(&st, CP_DROP_BUSY);
    cp_lat_record_shown(&st, 1120, 1000, 2, 5, 1); /* 54 ms gap -> gt33 & gt50 */
    assert(st.first_frame_ms == 50u && st.frames_shown == 3u && st.frames_in == 5u);
    assert(st.drop_dup == 1u && st.drop_busy == 1u && st.max_stall_ms == 54u);
    assert(st.interval_gt33 == 1u && st.interval_gt50 == 1u);

    printf("PASS V81 CarPlay dedup & latency: old_bug=reproduced patches_checked=%u false_drops=0\n", patches_checked);
    return 0;
}
