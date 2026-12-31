/*
 * Asuka OS3.9.42 (V74): Home GE2D Compositor Telemetry Struct
 * Split out before theme_net.h / diagnostics.h so LOG2 page=224 always compiles.
 */
#ifndef ASUKA_OS3_HOME_GE_STATS_H
#define ASUKA_OS3_HOME_GE_STATS_H

#include <stdint.h>

typedef struct {
    uint32_t frames;
    uint32_t ops;
    uint32_t blend_ops;
    uint32_t scale_ops;
    uint32_t wp_offloads;
    uint32_t fallbacks;
    uint16_t peak_ms;
    uint16_t cma_low_kb;
    uint8_t  fb_reason;
    uint8_t  wp_ready;
    uint8_t  anim_live;
    uint8_t  wp_tried;
} AsukaHomeGeStats;

static AsukaHomeGeStats g_hge_stats;

#endif /* ASUKA_OS3_HOME_GE_STATS_H */
