/*
 * ASUKA-OS3-V19 (V19-04): Dual-Endpoint Handlebar Key Deduplication & Clean Teardown
 *
 * - Deduplicates identical (action, key) reverse-control events within 180ms so
 *   a single physical handlebar click never triggers twice on iPhone or Android.
 * - Clears pending/recent state on projection exit, Wi-Fi loss, page leave, OTA,
 *   or power-off so zero stale control events leak after exiting CarPlay/CarLife.
 */
#ifndef N3_KEY_DEDUP_H
#define N3_KEY_DEDUP_H

#include <stdint.h>

#define KEY_DEDUP_WINDOW_MS 180u

typedef struct {
    uint8_t  armed;
    uint8_t  last_act;
    uint8_t  last_key;
    uint32_t last_ms;
    uint32_t sent_ok;
    uint32_t dedup_dropped;
    uint32_t stale_cleared;
} KeyDedupState;

static KeyDedupState g_key_dedup;

static __attribute__((noinline)) void key_dedup_clear(int *pending_ctrl) {
    if (pending_ctrl && *pending_ctrl > 0) {
        *pending_ctrl = 0;
        g_key_dedup.stale_cleared++;
    }
    g_key_dedup.armed = 0u;
    g_key_dedup.last_act = 0u;
    g_key_dedup.last_key = 0u;
}

static __attribute__((noinline)) int key_dedup_allow(uint8_t act, uint8_t key, uint32_t now_ms) {
    if (act == 0u) return 0;
    if (g_key_dedup.armed && g_key_dedup.last_act == act && g_key_dedup.last_key == key &&
        (now_ms - g_key_dedup.last_ms) < KEY_DEDUP_WINDOW_MS) {
        g_key_dedup.dedup_dropped++;
        return 0;
    }
    g_key_dedup.armed = 1u;
    g_key_dedup.last_act = act;
    g_key_dedup.last_key = key;
    g_key_dedup.last_ms = now_ms;
    g_key_dedup.sent_ok++;
    return 1;
}

#endif /* N3_KEY_DEDUP_H */
