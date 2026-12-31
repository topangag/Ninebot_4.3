/* V68: Unified GE2D global resource scheduler, capability gate, and 0ms preemption. */
#ifndef ASUKA_OS3_GE2D_SCHED_H
#define ASUKA_OS3_GE2D_SCHED_H

#include <stdint.h>

#define ASUKA_GE_CLIENT_FX 5u
#define ASUKA_GE_CLIENT_NONE       0u
#define ASUKA_GE_CLIENT_CARPLAY    1u
#define ASUKA_GE_CLIENT_HOME_COMP  2u
#define ASUKA_GE_CLIENT_WALLPAPER  3u
#define ASUKA_GE_CLIENT_SELFTEST   4u

#define ASUKA_GE_CAP_COPY          (1u << 0)
#define ASUKA_GE_CAP_ROI           (1u << 1)
#define ASUKA_GE_CAP_BLEND         (1u << 2)
#define ASUKA_GE_CAP_SCALE         (1u << 3)
#define ASUKA_GE_CAP_PSRAM         (1u << 4)

#define ASUKA_GE_PREEMPT_CARPLAY   1u
#define ASUKA_GE_PREEMPT_ALERT     2u
#define ASUKA_GE_PREEMPT_OTA       3u
#define ASUKA_GE_PREEMPT_FAULT     4u

typedef void (*asuka_ge2d_release_fn)(void);
static asuka_ge2d_release_fn g_ge2d_home_release_cb;

static inline uint8_t asuka_ge2d_cap_mask(void) {
    const AsukaGe2dStage2State *s2 = &g_ge2d.stage2;
    return (uint8_t)((s2->passed ? ASUKA_GE_CAP_COPY : 0u) |
                     (s2->roi_passed ? ASUKA_GE_CAP_ROI : 0u) |
                     (s2->blend_passed ? ASUKA_GE_CAP_BLEND : 0u) |
                     (s2->scale_passed ? ASUKA_GE_CAP_SCALE : 0u) |
                     (s2->psram_probe_status == 1u ? ASUKA_GE_CAP_PSRAM : 0u));
}

static inline void asuka_ge2d_sched_register_home_release(asuka_ge2d_release_fn fn) {
    g_ge2d_home_release_cb = fn;
}

static inline void asuka_ge2d_sched_preempt(uint8_t reason) {
    g_ge2d.sched_preempts++;
    g_ge2d.sched_last_preempt_reason = reason;
    if (g_ge2d.sched_active_client == ASUKA_GE_CLIENT_HOME_COMP ||
        g_ge2d.sched_active_client == ASUKA_GE_CLIENT_WALLPAPER ||
        g_ge2d.sched_active_client == ASUKA_GE_CLIENT_FX) {
        g_ge2d.sched_active_client = ASUKA_GE_CLIENT_NONE;
    }
    /* Submitter still owns the in-flight allocation. On fault it unwinds
       locally and keeps the last good wallpaper bound. */
    if (reason != ASUKA_GE_PREEMPT_FAULT && g_ge2d_home_release_cb) g_ge2d_home_release_cb();
}

static inline int asuka_ge2d_sched_can_run(uint8_t client, uint8_t need_caps) {
    if (!asuka_ge2d_stage3_ready()) return 0;
    if ((asuka_ge2d_cap_mask() & need_caps) != need_caps) return 0;
    if (client > ASUKA_GE_CLIENT_CARPLAY && g_ge2d.sched_active_client == ASUKA_GE_CLIENT_CARPLAY) {
        return 0;
    }
    return 1;
}

static __attribute__((unused, noinline)) uint8_t asuka_ge2d_sched_submit(uint8_t client, const AsukaGe2dOpDesc *d) {
    if (!d) return ASUKA_GE_ERR_ALIGN;
    uint8_t need = ASUKA_GE_CAP_COPY;
    if (d->src_x || d->src_y || d->dst_x || d->dst_y) need |= ASUKA_GE_CAP_ROI;
    if (d->op == ASUKA_GE_OP_BLEND || d->op == ASUKA_GE_OP_SCALE_BLEND) need |= ASUKA_GE_CAP_BLEND;
    if (d->op == ASUKA_GE_OP_SCALE || d->op == ASUKA_GE_OP_SCALE_BLEND) need |= ASUKA_GE_CAP_SCALE;
    if (!asuka_ge2d_sched_can_run(client, need)) return ASUKA_GE_ERR_BUSY;
    uint8_t prev = g_ge2d.sched_active_client;
    g_ge2d.sched_active_client = client;
    uint8_t rc = asuka_ge2d_exec_desc(d);
    g_ge2d.sched_active_client = prev;
    if (rc == ASUKA_GE_ERR_TIMEOUT || rc == ASUKA_GE_ERR_HW_ERR) {
        if (g_ge2d.disabled_by_fault) asuka_ge2d_sched_preempt(ASUKA_GE_PREEMPT_FAULT);
    }
    return rc;
}

#endif /* ASUKA_OS3_GE2D_SCHED_H */
