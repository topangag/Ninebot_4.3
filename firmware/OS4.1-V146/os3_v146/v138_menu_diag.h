#pragma once
#include <stdint.h>

/* V138: Menu & page transition latency + display integrity telemetry.
 * Aggregated in memory (zero file I/O on draw critical path); flushed on
 * transition end or anomaly inside the safe diagnostic write window (LOG2 page 211). */

#define V138_ANOM_STOCK_FAIL   (1u << 0)
#define V138_ANOM_VSYNC_TO     (1u << 1)
#define V138_ANOM_CMA_CRIT     (1u << 2)
#define V138_ANOM_BUDGET_OVER  (1u << 3)
#define V138_ANOM_LONG_FRAME   (1u << 4)

typedef struct {
    uint32_t input_ms;
    uint32_t last_frame_ms;
    uint32_t flushes_start;
    uint32_t stock_fail_start;
    uint32_t vsync_to_start;
    uint32_t last_flush_ms;
    uint16_t dt_ring[16];
    uint16_t trans_seq;
    uint8_t  active;
    uint8_t  pending_log;
    uint8_t  from_page;
    uint8_t  to_page;
    uint8_t  submit_id;
    uint8_t  scanout_id;
    uint16_t first_vis_ms;
    uint16_t dt_p95_ms;
    uint16_t dt_max_ms;
    uint16_t dt_gt33;
    uint16_t dt_gt50;
    uint16_t stock_fail_delta;
    uint8_t  samples_n;
    uint8_t  anom_flags;
    uint8_t  slide_reason;
    uint8_t  slide_steps;
} V138MenuDiag;

static uint16_t v138_menu_calc_p95(const uint16_t *arr, uint8_t n) {
    if (!n) return 0u;
    if (n > 16u) n = 16u;
    uint16_t tmp[16];
    for (uint8_t i = 0; i < n; i++) tmp[i] = arr[i];
    for (uint8_t i = 1; i < n; i++) {
        uint16_t v = tmp[i];
        uint8_t j = i;
        while (j > 0 && tmp[j - 1] > v) { tmp[j] = tmp[j - 1]; j--; }
        tmp[j] = v;
    }
    uint8_t idx = (uint8_t)(((unsigned)(n - 1u) * 95u + 50u) / 100u);
    if (idx >= n) idx = (uint8_t)(n - 1u);
    return tmp[idx];
}

static void v138_menu_finish(V138MenuDiag *m, uint32_t stock_fail, uint32_t vsync_to,
                             uint8_t submit_id, uint8_t scanout_id) {
    if (!m || !m->active) return;
    m->active = 0u;
    m->dt_p95_ms = v138_menu_calc_p95(m->dt_ring, m->samples_n);
    uint32_t sf_d = stock_fail - m->stock_fail_start;
    m->stock_fail_delta = (uint16_t)(sf_d > 65535u ? 65535u : sf_d);
    if (sf_d) m->anom_flags |= V138_ANOM_STOCK_FAIL;
    if (vsync_to > m->vsync_to_start) m->anom_flags |= V138_ANOM_VSYNC_TO;
    if (m->dt_gt50) m->anom_flags |= V138_ANOM_LONG_FRAME;
    m->submit_id = submit_id;
    m->scanout_id = scanout_id;
    m->pending_log = 1u;
}

static void v138_menu_on_change(V138MenuDiag *m, uint32_t now_ms, uint8_t from_p, uint8_t to_p,
                                uint32_t flushes, uint32_t stock_fail, uint32_t vsync_to,
                                uint8_t submit_id, uint8_t scanout_id) {
    if (!m) return;
    if (m->active) v138_menu_finish(m, stock_fail, vsync_to, submit_id, scanout_id);
    m->trans_seq++;
    m->active = 1u;
    m->from_page = from_p;
    m->to_page = to_p;
    m->input_ms = now_ms;
    m->last_frame_ms = now_ms;
    m->flushes_start = flushes;
    m->stock_fail_start = stock_fail;
    m->vsync_to_start = vsync_to;
    m->submit_id = submit_id;
    m->scanout_id = scanout_id;
    uint8_t *z = (uint8_t *)&m->first_vis_ms;
    for (uint32_t i = 0u; i < (uint32_t)((uint8_t *)(m + 1) - z); i++) z[i] = 0u;
}

static void v138_menu_on_tick(V138MenuDiag *m, uint32_t now_ms, uint32_t flushes,
                              uint32_t stock_fail, uint32_t vsync_to,
                              uint32_t cma_contig, uint8_t budget_overruns,
                              int sliding, uint8_t submit_id, uint8_t scanout_id) {
    if (!m || !m->active) return;
    uint32_t dt = now_ms - m->last_frame_ms;
    if (dt > 0u) {
        uint16_t d16 = (uint16_t)(dt > 65535u ? 65535u : dt);
        if (m->samples_n < 16u) m->dt_ring[m->samples_n++] = d16;
        else m->dt_ring[15] = (d16 > m->dt_ring[15]) ? d16 : m->dt_ring[15];
        if (d16 > m->dt_max_ms) m->dt_max_ms = d16;
        if (dt > 33u) m->dt_gt33++;
        if (dt > 50u) m->dt_gt50++;
        m->last_frame_ms = now_ms;
    }
    if (!m->first_vis_ms && flushes != m->flushes_start) {
        uint32_t lat = now_ms - m->input_ms;
        m->first_vis_ms = (uint16_t)(lat > 65535u ? 65535u : (lat ? lat : 1u));
    }
    if (cma_contig && cma_contig < 65536u) m->anom_flags |= V138_ANOM_CMA_CRIT;
    if (budget_overruns) m->anom_flags |= V138_ANOM_BUDGET_OVER;
    uint32_t elapsed = now_ms - m->input_ms;
    if ((!sliding && m->first_vis_ms && elapsed >= 120u) || elapsed >= 600u) {
        v138_menu_finish(m, stock_fail, vsync_to, submit_id, scanout_id);
    }
}
