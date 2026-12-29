/* Host unit test for ASUKA-OS3-V1-alpha DE dual-layer & GE2D ABI + safe CPU fill/blit. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define ASUKA_OS3_HOST_TEST 1
#include "de_dual_layer.h"
#include "ge2d_accel.h"

int main(void) {
    /* 1. Verify exact stock 1945 struct ABI sizes */
    assert(sizeof(AsukaDeLayerData) == 0x5Cu);
#if UINTPTR_MAX == 0xFFFFFFFFu
    assert(sizeof(AsukaGeData) == 0x6Cu);
    assert(sizeof(AsukaGeBatch) == 0x14u);
#endif
    assert(g_de_dual.opt_in == 1u);

    /* 2. Verify 32-bit word-aligned RGB565 fill on both 4-byte aligned and 2-byte aligned buffers */
    uint16_t raw[16 * 8 + 3];
    memset(raw, 0, sizeof(raw));
    int rc = asuka_ge2d_fillrect_rgb565(&raw[0], 16u, 8u, 0xF800u);
    assert(rc == 1);
    assert(g_ge2d.fallback_count == 1u);
    for (int i = 0; i < 16 * 8; i++) assert(raw[i] == 0xF800u);
    assert(raw[16 * 8] == 0u);

    /* Unaligned start (+1 uint16_t) + odd pixel count (15 * 7 = 105) */
    memset(raw, 0, sizeof(raw));
    rc = asuka_ge2d_fillrect_rgb565(&raw[1], 15u, 7u, 0x07E0u);
    assert(rc == 1);
    assert(raw[0] == 0u);
    for (int i = 1; i <= 15 * 7; i++) assert(raw[i] == 0x07E0u);
    assert(raw[1 + 15 * 7] == 0u);

    /* 3. Verify BitBLT CPU path */
    uint16_t src[16 * 8];
    uint16_t dst[16 * 8];
    for (int i = 0; i < 16 * 8; i++) src[i] = (uint16_t)(0x1000u + (uint16_t)i);
    memset(dst, 0, sizeof(dst));
    rc = asuka_ge2d_bitblt_rgb565(dst, 32u, src, 32u, 16u, 8u);
    assert(rc == 1);
    assert(g_ge2d.fallback_count == 3u);
    assert(memcmp(src, dst, sizeof(src)) == 0);

    /* 4. Verify invalid arguments & DE opt-in gate (default ON in V3) */
    assert(asuka_ge2d_fillrect_rgb565(NULL, 16u, 8u, 0x07E0u) == -1);
    assert(asuka_ge2d_fillrect_rgb565(raw, 0u, 8u, 0x07E0u) == -1);
    g_de_dual.opt_in = 0u;
    assert(asuka_de_vi_present_rgb565(0x403270BCu, 480u, 272u, 1) == -1);
    g_de_dual.opt_in = 1u;
    assert(asuka_de_vi_present_rgb565(0u, 480u, 272u, 1) == -1);
    assert(asuka_de_vi_present_rgb565(0x403270BCu, 0u, 272u, 1) == -1);
    assert(asuka_de_vi_present_pingpong(0x403270BCu, 480u, 272u) == -2); /* no CMA: no source fallback */
    assert(g_de_dual.pp_alloc_failed && !g_de_dual.pp_ready && cp_stats.no_mem==1);
    asuka_de_dual_teardown();
    assert(!g_de_dual.pp_alloc_failed && !cp_valid && !cp_confirm);

    printf("PASS os3_hw_test (DE 0x5C ABI + opt-in gate, GE2D 0x6C/0x14 ABI, aligned/unaligned 32-bit RGB565 fill)\n");
    return 0;
}
