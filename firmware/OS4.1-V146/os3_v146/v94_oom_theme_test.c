/* Target-equivalent PP_MALLOC failure & recovery test for theme_loader.h (V94). */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int mock_oom = 0;
static int mock_allocs = 0;
static uint8_t mock_heap[32768];
static uintptr_t mock_malloc(unsigned n) {
    if (mock_oom || n > sizeof(mock_heap)) return 0u;
    mock_allocs++;
    return (uintptr_t)mock_heap;
}
#define PP_MALLOC(n) mock_malloc(n)
#define N3_THEME_HOST_TEST 1
#include "theme_loader.h"

int main(void) {
    /* Build a valid minimal theme.bin (0 widgets, 0 rules, solid bg) */
    uint8_t buf[THEME_BYTES];
    memset(buf, 0, sizeof(buf));
    ThemeHeader *h = (ThemeHeader *)buf;
    h->magic = N3_THEME_MAGIC;
    h->version = N3_THEME_VERSION;
    h->bg_mode = TBG_SOLID;
    h->bg_fps = 30u;
    h->payload_crc32 = theme_crc32(buf + sizeof(ThemeHeader), 0u);

    /* 1. OOM on first theme_apply_ram: must fail cleanly with TLOAD_ERR_SHORT and record last_err */
    mock_oom = 1;
    assert(theme_apply_ram(buf, sizeof(buf)) == TLOAD_ERR_SHORT);
    assert(g_theme.raw == NULL && !g_theme.valid && !g_theme.enabled);
    assert(g_theme.last_err == TLOAD_ERR_SHORT && mock_allocs == 0);

    /* 2. Corrupt magic must fail BEFORE allocating storage */
    mock_oom = 0;
    buf[0] ^= 0xFFu;
    assert(theme_apply_ram(buf, sizeof(buf)) == TLOAD_ERR_MAGIC);
    assert(g_theme.raw == NULL && mock_allocs == 0);
    buf[0] ^= 0xFFu;

    /* 3. Valid theme allocates once and keeps stable pointer across hot-swaps */
    assert(theme_apply_ram(buf, sizeof(buf)) == TLOAD_OK);
    assert(g_theme.raw != NULL && g_theme.valid && g_theme.enabled && mock_allocs == 1);
    uint8_t *first_ptr = g_theme.raw;

    /* 4. Hot-swap reuses stable allocation even if heap later reports OOM */
    mock_oom = 1;
    assert(theme_apply_ram(buf, sizeof(buf)) == TLOAD_OK);
    assert(g_theme.raw == first_ptr && mock_allocs == 1 && g_theme.generation == 2u);

    /* 5. Disable resets valid/enabled without freeing/invalidating stable pointer */
    theme_disable_to_default();
    assert(!g_theme.valid && !g_theme.enabled && g_theme.raw == first_ptr);
    puts("PASS V94 theme_loader PP_MALLOC OOM, corrupt reject, and stable-pointer hot-swap");
    return 0;
}
