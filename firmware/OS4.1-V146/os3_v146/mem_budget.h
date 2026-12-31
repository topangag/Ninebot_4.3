/* V80 (OS3.9.48): CMA/PSRAM memory budget, fragmentation tiering, OOM recovery & quarantine accounting.
 * Guarantees quarantined DMA blocks are never prematurely freed, alarms/exit/reconnect survive OOM,
 * and post-exit CMA/PSRAM watermarks are tracked without downward drift. */
#ifndef ASUKA_OS3_MEM_BUDGET_H
#define ASUKA_OS3_MEM_BUDGET_H

#include <stdint.h>

#define ASUKA_FRAME_RGB565_BYTES 261120u /* 480 * 272 * 2 */
#define ASUKA_PSRAM_RESERVE_MIN  512u * 1024u

typedef enum {
    MEM_TIER_MAILBOX_0CMA = 0, /* 0-CMA stock mailbox LVGL fallback */
    MEM_TIER_1CMA_SINGLE  = 1, /* 1x CMA frame (261,120 B) */
    MEM_TIER_1CMA_FB_IDLE = 2, /* 1x CMA + borrowed FB_IDLE */
    MEM_TIER_2CMA_PINGPONG = 3 /* 2x CMA ping-pong (>= 522,240 B) */
} MemAllocTier;

typedef struct {
    uint32_t cma_free_min;
    uint32_t cma_contig_min;
    uint32_t psram_free_min;
    uint32_t psram_contig_min;
    uint32_t oom_count;
    uint32_t recovery_count;
    uint32_t recovery_max_ms;
    uint32_t oom_start_ms;
    uint32_t quarantine_blocks;
    uint32_t quarantine_bytes;
    uint8_t  degrade_level; /* 0=normal, 1=drop_decor, 2=fallback_safe */
    uint8_t  in_oom;
    uint8_t  last_tier;
    uint8_t  sampled;
} MemBudgetTracker;

#ifdef ASUKA_RT_HEAP
#define g_mem_budget_p ((MemBudgetTracker *)g_rt[RT_mem_budget])
#define g_mem_budget (*g_mem_budget_p)
#else
static MemBudgetTracker g_mem_budget;
#endif

static inline MemAllocTier mem_budget_decide_tier(
    uint32_t cma_contig, uint32_t cma_free, uint32_t psram_free,
    int fb_idle_ok, uint32_t frame_bytes) {
    if (frame_bytes == 0u) frame_bytes = ASUKA_FRAME_RGB565_BYTES;
    if (cma_contig >= frame_bytes+1024u && cma_free>frame_bytes+1024u && cma_free >= frame_bytes * 2u + 32768u) {
        return MEM_TIER_2CMA_PINGPONG;
    }
    if (cma_contig >= frame_bytes+1024u && cma_free>frame_bytes+1024u) {
        return (fb_idle_ok && psram_free >= ASUKA_PSRAM_RESERVE_MIN)
                   ? MEM_TIER_1CMA_FB_IDLE
                   : MEM_TIER_1CMA_SINGLE;
    }
    return MEM_TIER_MAILBOX_0CMA;
}

static __attribute__((unused, noinline)) void mem_budget_sample(
    MemBudgetTracker *mb, uint32_t cma_free, uint32_t cma_contig,
    uint32_t psram_free, uint32_t psram_contig,
    uint32_t quar_blocks, uint32_t quar_bytes) {
    if (!mb->sampled || cma_free < mb->cma_free_min) mb->cma_free_min = cma_free;
    if (!mb->sampled || cma_contig < mb->cma_contig_min) mb->cma_contig_min = cma_contig;
    if (!mb->sampled || psram_free < mb->psram_free_min) mb->psram_free_min = psram_free;
    if (!mb->sampled || psram_contig < mb->psram_contig_min) mb->psram_contig_min = psram_contig;
    mb->sampled=1;
    /* Quarantine is strictly monotonic until reboot — never decrement! */
    if (quar_blocks > mb->quarantine_blocks) mb->quarantine_blocks = quar_blocks;
    if (quar_bytes > mb->quarantine_bytes) mb->quarantine_bytes = quar_bytes;
    if (cma_contig < ASUKA_FRAME_RGB565_BYTES) mb->degrade_level = 2u;
    else if (cma_free < ASUKA_FRAME_RGB565_BYTES * 2u) mb->degrade_level = 1u;
    else mb->degrade_level = 0u;
}

static inline void mem_budget_on_oom(MemBudgetTracker *mb, uint32_t now_ms) {
    mb->oom_count++;
    if (!mb->in_oom) {
        mb->in_oom = 1u;
        mb->oom_start_ms = now_ms;
    }
    mb->degrade_level = 2u;
    mb->last_tier = (uint8_t)MEM_TIER_MAILBOX_0CMA;
}

static inline void mem_budget_on_recover(MemBudgetTracker *mb, uint32_t now_ms, MemAllocTier tier) {
    if (mb->in_oom) {
        uint32_t dt = now_ms - mb->oom_start_ms;
        if (dt > mb->recovery_max_ms) mb->recovery_max_ms = dt;
        mb->recovery_count++;
        mb->in_oom = 0u;
    }
    mb->last_tier = (uint8_t)tier;
    if (tier >= MEM_TIER_1CMA_FB_IDLE) mb->degrade_level = 0u;
}

#endif /* ASUKA_OS3_MEM_BUDGET_H */
