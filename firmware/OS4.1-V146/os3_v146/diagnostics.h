/* Local aggregate records only. No radio payloads, account IDs or keys. */
#define DIAG_CUR "/data/asuka/os32.log"
#define DIAG_PREV "/data/asuka/os32.old"
#define DIAG_LIMIT 1048576
static uint8_t diag_allowed,slot_allowed,diag_group,home_parked;
#ifdef ASUKA_RT_HEAP
#ifndef ASUKA_DIAG_HEAP_COUNTERS
typedef struct {
    unsigned diag_last, diag_errors;
    unsigned loop_samples, loop_over16, loop_peak, loop_relaxed;
    unsigned music_ms, music_n, music_gui, music_slow, music_swaps, cp_raw_n, cp_direct_ms;
    unsigned home_active_ms, home_ticks, home_swaps, home_park_loops;
    unsigned cp_loops, cp_wall, cp_relaxed, cp_peak;
    uint32_t diag_ge2d_s2_last_ms, diag_ge2d_sum_last_ms;
    uint32_t diag_ui_refresh_cnt, diag_ui_gui_frames, diag_ui_gui_sum_ms;
    uint32_t diag_cp_enter_cnt, diag_cp_no_mem_total;
    unsigned boot_first_ms, boot_last_ms, boot_holds, boot_route;
    unsigned cp_start_tick, cp_seen_total, cp_shown_total, cp_duration, cp_gui_peak, cp_copy_peak;
    unsigned diag_retry_at;
    uint16_t diag_ui_gui_max_ms;
} DiagHeapCounters;
static DiagHeapCounters *g_dc;
#endif
static inline DiagHeapCounters *diag_dc_get(void) { return g_dc; }
#define DIAG_DC_CACHE() DiagHeapCounters *const g_dc = diag_dc_get(); (void)g_dc
#define diag_last            (g_dc->diag_last)
#define diag_errors          (g_dc->diag_errors)
#define loop_samples         (g_dc->loop_samples)
#define loop_over16          (g_dc->loop_over16)
#define loop_peak            (g_dc->loop_peak)
#define loop_relaxed         (g_dc->loop_relaxed)
#define music_ms             (g_dc->music_ms)
#define music_n              (g_dc->music_n)
#define music_gui            (g_dc->music_gui)
#define music_slow           (g_dc->music_slow)
#define music_swaps          (g_dc->music_swaps)
#define cp_raw_n             (g_dc->cp_raw_n)
#define cp_direct_ms         (g_dc->cp_direct_ms)
#define home_active_ms       (g_dc->home_active_ms)
#define home_ticks           (g_dc->home_ticks)
#define home_swaps           (g_dc->home_swaps)
#define home_park_loops      (g_dc->home_park_loops)
#define cp_loops             (g_dc->cp_loops)
#define cp_wall              (g_dc->cp_wall)
#define cp_relaxed           (g_dc->cp_relaxed)
#define cp_peak              (g_dc->cp_peak)
#define diag_ge2d_s2_last_ms (g_dc->diag_ge2d_s2_last_ms)
#define diag_ge2d_sum_last_ms (g_dc->diag_ge2d_sum_last_ms)
#define diag_ui_refresh_cnt  (g_dc->diag_ui_refresh_cnt)
#define diag_ui_gui_frames   (g_dc->diag_ui_gui_frames)
#define diag_ui_gui_sum_ms   (g_dc->diag_ui_gui_sum_ms)
#define diag_ui_gui_max_ms   (g_dc->diag_ui_gui_max_ms)
#define diag_cp_enter_cnt    (g_dc->diag_cp_enter_cnt)
#define diag_cp_no_mem_total (g_dc->diag_cp_no_mem_total)
#define boot_first_ms        (g_dc->boot_first_ms)
#define boot_last_ms         (g_dc->boot_last_ms)
#define boot_holds           (g_dc->boot_holds)
#define boot_route           (g_dc->boot_route)
#define cp_start_tick        (g_dc->cp_start_tick)
#define cp_seen_total        (g_dc->cp_seen_total)
#define cp_shown_total       (g_dc->cp_shown_total)
#define cp_duration          (g_dc->cp_duration)
#define cp_gui_peak          (g_dc->cp_gui_peak)
#define cp_copy_peak         (g_dc->cp_copy_peak)
#define diag_retry_at        (g_dc->diag_retry_at)
#else
#define DIAG_DC_CACHE() ((void)0)
static unsigned diag_last,diag_errors;
static unsigned loop_samples,loop_over16,loop_peak,loop_relaxed;
#ifdef ASUKA_OS3_HOME_GE_STATS_H
static unsigned music_ms,music_n,music_gui,music_slow,music_swaps,cp_raw_n,cp_direct_ms;
static unsigned home_active_ms,home_ticks,home_swaps,home_park_loops;
#endif
static unsigned cp_loops,cp_wall,cp_relaxed,cp_peak;
#endif
/* Group only within a single GUI diagnostic block, never across callbacks. */
static int diag_fd=-1;
static void diag_finish(void){
    if(diag_fd>=0 && n3_posix_close(diag_fd))++diag_errors;
    diag_fd=-1;
}
/* Preserve both files until the full current file is safely renamed.
 * At most two data files. Recover an interrupted rename before writing. */
#define DIAG_HOLD "/data/asuka/os32.rot"
static int diag_exists(const char *name){
    int fd=n3_posix_open(name,N3_O_RDONLY,0);
    if(fd<0)return 0;
    n3_posix_close(fd);
    return 1;
}
static uint8_t diag_rotation_checked;
static int diag_recover_rotation(void){
    if(diag_rotation_checked)return 1;
    if(diag_exists(DIAG_HOLD)){
        if(diag_exists(DIAG_PREV)){
            if(n3_posix_unlink(DIAG_HOLD))return 0;
        }else if(n3_posix_rename(DIAG_HOLD,DIAG_PREV))return 0;
    }
    diag_rotation_checked=1;
    return 1;
}
/* Batch periodic counters only. Boot, fault and transition acknowledgements
 * retain synchronous success reporting. Never split a record at rotation. */
static int diag_open_cur(void){
    return n3_posix_open(DIAG_CUR,N3_O_RDWR|N3_O_CREAT,0644);
}
static int diag_store(unsigned *rec,int bytes){
    DIAG_DC_CACHE();
    while(bytes){
        if(!diag_recover_rotation()) goto err;
        int fd=diag_fd>=0?diag_fd:diag_open_cur();
        diag_fd=-1;
        if(fd<0) goto err;
        int end=n3_posix_lseek(fd,0,2);
        if(end<0||end>DIAG_LIMIT){n3_posix_close(fd); goto err;}
        if(end==DIAG_LIMIT){
            if(n3_posix_close(fd)) goto err;
            if(diag_exists(DIAG_PREV) && n3_posix_rename(DIAG_PREV,DIAG_HOLD)) goto err;
            diag_rotation_checked=0;
            if(n3_posix_rename(DIAG_CUR,DIAG_PREV)){ (void)diag_recover_rotation(); goto err; }
            if(!diag_recover_rotation()) goto err;
            fd=diag_open_cur();
            if(fd<0) goto err;
            end=0;
        }
        /* Recover the last incomplete record after power loss. */
        end&=~31;
        int ok=1, n=DIAG_LIMIT-end;
        if(n>bytes)n=bytes;
        if(n3_posix_lseek(fd,end,0)!=end||n3_posix_write(fd,rec,n)!=n){diag_errors++;ok=0;}
        if(ok && diag_group)diag_fd=fd;
        else if(n3_posix_close(fd)){diag_errors++;ok=0;}
        if(!ok)return 0;
        bytes-=n; rec+=n/4;
    }
    return 1;
err:
    ++diag_errors;
    return 0;
}
/* V105: Stack-backed 8-record (256 B) periodic write coalescing (0 B static BSS). */
static unsigned *bulk_buf;
static uint8_t bulk_cap,queued;
static int diag_drain(void){
    unsigned n=queued;
    queued=0;
    return (!n || !bulk_buf) ? 1 : diag_store(bulk_buf,(int)(n*4u));
}
#ifdef AMM_PORT
static __attribute__((noinline)) int diag_bulk_begin(uint8_t cap){
    if(bulk_buf)return 0;
    bulk_buf=am_take(2)?amc->batch:NULL;
    bulk_cap=cap; queued=0u;
    return 1;
}
static __attribute__((noinline)) void diag_bulk_end(int drain){
    if(drain)(void)diag_drain();
    int had=bulk_buf!=NULL;
    bulk_buf=NULL; bulk_cap=0u;
    if(had)am_done(2);
}
#endif
static int diag_append_rec(unsigned rec[8]){
    rec[0]=0x32474f4cu;
    rec[7]=theme_crc32((const uint8_t*)rec,28);
    if(!bulk_buf || !bulk_cap)return diag_store(rec,32);
    for(unsigned i=0;i<8;i++)bulk_buf[queued+i]=rec[i];
    queued+=8;
    return queued<bulk_cap || diag_drain();
}
#define dp16(lo, hi) (((uint32_t)(lo) & 0xFFFFu) | (((uint32_t)(hi) & 0xFFFFu) << 16))
#define dp8(a, b, c, d) (((uint32_t)(a) & 0xFFu) | (((uint32_t)(b) & 0xFFu) << 8) | (((uint32_t)(c) & 0xFFu) << 16) | (((uint32_t)(d) & 0xFFu) << 24))
static uint32_t diag_now;
static __attribute__((noinline)) int diag_emit5(uint32_t w2, uint32_t w3, uint32_t w4, uint32_t w5, uint32_t w6){
    unsigned r[8]={0u,diag_now,w2,w3,w4,w5,w6,0u};
    return diag_append_rec(r);
}
static __attribute__((noinline)) void diag_emit139(uint32_t w2, uint32_t w3, uint32_t w4, uint32_t pg, uint32_t hi16, uint32_t w6){
    (void)diag_emit5(w2, w3, w4, pg | (139u << 8) | (hi16 << 16), w6);
}
static inline int diag_emit6(uint32_t now, uint32_t w2, uint32_t w3, uint32_t w4, uint32_t w5, uint32_t w6){
    diag_now = now;
    return diag_emit5(w2, w3, w4, w5, w6);
}
#define DIAG_EMIT_SEL(_1,_2,_3,_4,_5,_6,FN,...) FN
#define diag_emit(...) DIAG_EMIT_SEL(__VA_ARGS__, diag_emit6, diag_emit5)(__VA_ARGS__)

#ifdef ASUKA_OS3_GE2D_ACCEL_H
#ifndef ASUKA_RT_HEAP
static uint32_t diag_ge2d_s2_last_ms;
static uint32_t diag_ge2d_sum_last_ms;
static uint32_t diag_ui_refresh_cnt, diag_ui_gui_frames, diag_ui_gui_sum_ms;
static uint16_t diag_ui_gui_max_ms;
static uint32_t diag_cp_enter_cnt, diag_cp_no_mem_total;
#endif
static uint32_t diag_ui_slow_cnt;
static uint8_t  diag_cp_last_mode;
#ifdef ASUKA_OS3_DE_DUAL_LAYER_H
static uint8_t diag_transition_pending,diag_cp_initial_mode,diag_intro_mode,diag_intro_flags,diag_intro_result;
#ifdef ASUKA_RT_HEAP
static unsigned boot_bound,boot_total;
#define diag_boot     (g_boot_audit.diag_boot)
#else
static unsigned diag_boot[8],boot_first_ms,boot_last_ms,boot_bound,boot_holds,boot_route,boot_total;
#endif
static __attribute__((noinline)) void diag_intro_details(void){
    (void)diag_emit(boot_first_ms,boot_last_ms,boot_holds,
        dp8(254u,boot_route,boot_total,boot_bound),diag_intro_flags|((unsigned)diag_intro_result<<8));
    /* Only emit non-sensitive parsed fields. 255=env only, no image claim. */
    (void)diag_emit(slot_snapshot.count,slot_snapshot.limit,slot_snapshot.trial,
        dp8(255u,slot_snapshot.now,slot_snapshot.next,slot_snapshot.valid),113u);
}
static void diag_boot_sample(uint32_t now){
    boot_first_ms=boot_last_ms=boot_bound=boot_holds=boot_route=boot_total=0;
    diag_boot[1]=now;
    diag_boot[2]=(unsigned)asuka_get_last_power_mode();
    diag_boot[3]=(unsigned)asuka_get_boot_animation_mode();
    diag_boot[4]=(unsigned)asuka_get_remote_power_on_countdown();
    diag_boot[5]=249u | ((unsigned)diag_intro_mode<<8) |
        ((asuka_get_bt_unlock_status()&255u)<<16) |
        ((asuka_get_boot_animation_is_showed()&255u)<<24);
    diag_boot[6]=0;
}
/* Deferred until projection/export/OTA are idle. No file I/O on the first frame. */
#ifndef ASUKA_RT_HEAP
static unsigned cp_start_tick,cp_seen_total,cp_shown_total,cp_duration,cp_gui_peak,cp_copy_peak;
static unsigned diag_retry_at;
#endif
static uint8_t diag_retrying;
static __attribute__((noinline)) void diag_write_transition(uint32_t now){
    DIAG_DC_CACHE();
    if(diag_retrying && (int32_t)(now-diag_retry_at)<0)return;
    diag_now = now;
    unsigned before=diag_errors;
    if(cp_duration){
        unsigned sid = (diag_cp_enter_cnt & 65535u) << 16;
#define E_SID(a,b,c,d,e) (void)diag_emit5((a),(b),(c),(d)|sid,(e))
#ifdef FX94
        E_SID(cp_raw_n,cp_direct_ms,diag_cp_initial_mode,212u,cp_race_n);
#endif
        E_SID(cp_duration,cp_seen_total,cp_shown_total,
            237u|(diag_cp_last_mode<<8), cp_gui_peak|(cp_copy_peak<<16));
#ifdef PP_TRACE
        for(unsigned i=0;i<6;i++) if(pp_trace[i][5]){
            if(diag_append_rec(pp_trace[i])) pp_trace[i][5]=0;
        }
#endif
#if defined(CP_SESSION_LOG) && defined(V59_CP_ONLY)
        E_SID(cp_dup_n,cp_race_n,cp_band_n, 235u, cp_busy_n);
        E_SID(pp_low_free,pp_low_max,g_ge2d.s3_carplay_blits-ge_live_base,
            234u|(pp_hold<<8), dp8(ge_live_skip,ge_live_attempt,ge_live_max,ge_live_max>>8));
        E_SID(cp_cb_total,
            dp16(cp_cb_copy_max_ms,cp_wake_max_ms), dp16(cp_sync_max_ms,cp_fast_flips),
            233u|((uint32_t)g_ge2d.stage2.psram_probe_status<<8),
            dp16(g_ge2d.stage2.psram_probe_ms,g_ge2d.stage2.psram_probe_diffs));
        E_SID(cp_ge_ok,cp_ge_fb_count,cp_ge_src_addr,
            232u|((cp_ge_fb_reason&0xFFu)<<8),
            dp16(cp_ge_max_ms,(uint32_t)g_ge2d.last_err|((uint32_t)g_ge2d.disabled_by_fault<<8)));
        E_SID(cp_backend_max_ms,cp_cockpit_max_ms,cp_sleep_max_ms,
            231u|(((diag_cp_last_mode&0x0Fu)|((pp_fb_idle_ever&1u)<<4))<<8),
            (pp_fb_idle_ever&1u)|(((diag_cp_last_mode==3u)?1u:0u)<<8));
        E_SID(cp_loops,cp_wall,cp_relaxed, 223u, cp_peak);
#endif
#ifdef ASUKA_OS3_BOOT_IDLE_AUDIT_H
        const MemBudgetTracker *mb = &g_mem_budget;
        const CpLatencyStats *cl = &g_cp_lat;
        E_SID(mb->cma_free_min,mb->cma_contig_min,mb->psram_free_min,
            219u|((unsigned)mb->last_tier<<8),mb->psram_contig_min);
        E_SID(cl->frames_shown,cl->first_frame_ms,cl->max_stall_ms,
            218u,dp16(cl->interval_gt33,cl->interval_gt50));
        E_SID(g_handoff.alarm_preempts,g_handoff.alarm_reentries,mb->recovery_max_ms,
            217u,mb->oom_count);
#endif
#undef E_SID
        if(before==diag_errors)cp_duration=0;
    }
    if(diag_boot[5]){
        diag_boot[6]=(asuka_get_bt_unlock_status()&255u) | ((unsigned)diag_intro_flags<<8);
        if(diag_append_rec(diag_boot))diag_boot[5]=0;
    }
    diag_intro_details();
    diag_transition_pending=0;
    (void)diag_emit(diag_cp_enter_cnt,diag_cp_no_mem_total,g_de_dual.present_ok,
        dp8(248u,diag_intro_mode,diag_intro_flags,diag_intro_result),
        diag_cp_initial_mode | ((unsigned)diag_cp_last_mode<<8) | (pp_retries<<16));
    diag_retrying=diag_transition_pending=(diag_errors!=before);
    if(diag_retrying)diag_retry_at=now+2000u;
}
#endif
static uint8_t  diag_ring_wp_opt, diag_ring_flags;
/* Write standard 32-byte LOG2 frames (pages 238-247) into os32.log so the existing
 * iOS App CSV exporter retrieves GE2D CmdQ probe, CarPlay CMA tier, and Ring HUD perf. */
static __attribute__((noinline)) uint32_t diag_pack4(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static __attribute__((noinline)) void diag_write_ge2d_summary_pages(void){
    AsukaGe2dState *g = &g_ge2d;
    const AsukaGe2dProbeSnapshot *s = &g->stage1;
    uint32_t flags = (uint32_t)s->stage1_ready | ((uint32_t)s->qemu_skipped << 1) |
                     ((uint32_t)s->lock_ok << 2) | ((uint32_t)s->event_ok << 3) |
                     ((uint32_t)s->queue_abi_ok << 4) | ((uint32_t)g->hw_ready << 5) |
                     ((uint32_t)s->hal_ge_ok << 6) | ((uint32_t)g->ownership_paused << 7);
    int ok1 = diag_emit(s->sid_ver,s->ge_ptr,s->ge_version_id,
        dp8(238u,s->ge_mode,s->hw_running,flags),s->total_size);
    if(ok1 && diag_emit(s->cmd_phys,(uint32_t)s->empty_size,s->base_phys,
        239u|((s->status&0xffffffu)<<8),s->dither_phys) && g->probed) g->stage1.log_written = 1u;

    const AsukaGe2dStage2State *s2 = &g->stage2;
    uint32_t op_df = (g->ownership_paused&1u)|((g->disabled_by_fault&1u)<<1);
    if(s2->ran){
        uint32_t s3r = (uint32_t)(asuka_ge2d_stage3_ready() & 1u);
        int ok2 = diag_emit(
            dp8(s2->ran,s2->passed,s2->fail_stage,s2->tests_passed),
            dp16(s2->pixel_diffs,s2->guard_errs),
            dp8(s2->fill_ms[3],s2->blit_ms[3],s2->cpu_fill_ms[3],s2->cpu_blit_ms[3]),
            dp8(242u,s2->quarantined_count,g->last_err,op_df|((s2->min_size_idx&3u)<<2)|(s3r<<4)),
            s2->ran_ms);
        (void)diag_emit(0u,0u,0u,233u|((uint32_t)s2->psram_probe_status<<8),
            dp16(s2->psram_probe_ms,s2->psram_probe_diffs));
        if(ok2 && diag_emit(diag_pack4(s2->fill_ms), diag_pack4(s2->blit_ms), diag_pack4(s2->cpu_blit_ms),
            243u | (((uint32_t)(g->s3_en_clear&1u)|((uint32_t)(g->s3_en_cp_copy&1u)<<1)|
                      (s3r<<2)|((uint32_t)ge_requested<<3))<<8) | ((uint32_t)g->timeout_count<<16),
            g->s3_min_pixels)) g->stage2.log_written = 1u;
        (void)diag_emit(
            dp16(s2->ext_sample_px,s2->ext_expect_px),
            g->last_hw_status,
            dp8(s2->ext_sub_pass,s2->ext_fail_stage,s2->ext_last_err,s2->roi_ms),
            dp8(226u,g->sched_last_preempt_reason,g->sched_active_client,asuka_ge2d_cap_mask()),
            ve_cma.contig_min);
    }
    if(g->req_seq){
        unsigned seq_hi = (g->req_seq & 65535u) << 16;
        (void)diag_emit(g->pre_status,g->start_status,g->last_hw_status,
            252u | ((unsigned)g->poll_exit<<8) | seq_hi, g->first_finish_ms);
        (void)diag_emit(g->poll_count,g->poll_ms,g->status_edges,
            253u | ((unsigned)g->last_op<<8) | seq_hi, dp16(g->last_w,g->last_h));
    }
    if(g->first_err){
        (void)diag_emit(
            dp8(g->first_err,g->first_err_stage,g->last_err,g->consec_faults),
            g->first_err_ms, g->last_dst,
            dp8(244u,s2->fail_stage,op_df,0u),
            g->timeout_count);
    }
}

#include "ge_theme_counts.h"
#if defined(ASUKA_OS3_MIOS_MOTION_H) && !defined(ASUKA_OS3_HOST_TEST)
static __attribute__((noinline)) void diag_emit_mios_motion(int with_stats) {
    MiosMotionState *m = g_mios_mot_p;
    if (!m) return;
    int16_t dg = (int16_t)m->ch[0].eff_val;
    int16_t dr = (int16_t)mios_mot_disp_deg(m->ch[1].eff_val);
    (void)diag_emit(
        dp8((uint8_t)m->diag_raw[0], (uint8_t)m->diag_raw[1], m->diag_gyro_st, m->diag_gear),
        dp16(m->diag_imu_st, m->diag_spd01), dp16(m->diag_age[0], m->diag_age[1]),
        dp8(208u, m->diag_flags, g_mios_rx_tap.seq[0], g_mios_rx_tap.seq[1]),
        dp16((uint16_t)dg, (uint16_t)dr));
    if (with_stats) {
        (void)diag_emit(
            g_mios_rx_tap.seq[0], g_mios_rx_tap.seq[1],
            dp16(m->redraw_strips, m->oom_fallbacks),
            dp16(209u | ((uint32_t)m->last_arc_mode << 8), m->peak_draw_us),
            dp16(m->ch[0].period_ms, m->ch[1].period_ms));
    }
}
#endif
static __attribute__((noinline)) void diag_write_ge2d_runtime_pages(void){
    DIAG_DC_CACHE();
    AsukaGe2dState *g = &g_ge2d;
    (void)diag_emit(g->fill_ok,g->blit_ok,g->fallback_count,
        dp8(240u,g->timeout_count,g->consec_faults,
            g->disabled_by_fault|(g->hw_ready<<1)|((g->last_err&7u)<<2)|
            (g->ownership_paused<<6)|(g->ota_paused<<7)),
        (uint32_t)g->peak_ms|((uint32_t)(g->last_w&0xFFFu)<<8)|((uint32_t)(g->last_h&0xFFFu)<<20));
    (void)diag_emit(g->s3_carplay_blits,g->s3_argb_fills,ve_cma.contig_min,
        241u|((ve_metrics.commits&0xFFFFFFu)<<8), dp16(g->peak_ms,ve_cma.low_skips));
    if(g->stage2.ran || g->blend_ok || g->scale_ok || g->sched_preempts){
        const AsukaGe2dStage2State *s2=&g->stage2;
        (void)diag_emit(g->blend_ok,g->scale_ok,g->sched_preempts,
            dp8(227u,asuka_ge2d_cap_mask(),s2->blend_ms,s2->scale_ms),
            dp16(s2->blend_diffs,s2->scale_diffs));
    }
    {
        const ThemeStats *rs = &roi_stats;
        if(rs->roi || rs->skips || rs->faults){
            (void)diag_emit(rs->roi,rs->recovered,rs->skips,
                228u|(rs->reason<<8)|(rs->peak_ms<<16),rs->max_bytes);
        }
    }
    {
        const ThemeStats *v = &v66;
        if(v->pressure){
            (void)diag_emit(v->pressure,v->full,v->roi,
                229u|(v->reason<<8)|(v->peak_ms<<16),v->recovered);
            (void)diag_emit(v->skips,v->faults,v->low_cma,
                230u|(v->err<<8)|(v->diff<<16),v->max_bytes);
        }
    }
#ifdef ASUKA_OS3_HOME_GE_STATS_H
    (void)diag_emit(home_active_ms,home_ticks,home_swaps,
        222u|(home_rate<<8)|(home_parked<<16),home_park_loops);
    {
        const AsukaHomeGeStats *hg = &g_hge_stats;
        if(hg->frames || hg->wp_offloads || hg->fallbacks){
            (void)diag_emit(hg->frames,hg->ops,
                dp16(hg->blend_ops, hg->scale_ops),
                dp16(224u | ((uint32_t)(hg->fb_reason & 0xFu) << 8) |
                 ((uint32_t)(hg->wp_ready & 1u) << 12) |
                 ((uint32_t)(hg->anim_live & 1u) << 13), hg->cma_low_kb),
                dp16(hg->peak_ms, hg->fallbacks));
        }
    }
#endif
#ifdef ASUKA_OS3_CMA_CACHE_GOV_H
    {
        const __typeof__(g_cgov) *cg = &g_cgov;
        (void)diag_emit(cg->cache_size_now,cg->cma_contig_now,cg->cma_contig_min,
            dp16(225u | ((uint32_t)(cg->abi_ok & 1u) << 8) | ((uint32_t)(cg->scene & 7u) << 9),
             cg->cache_max_now >> 10),
            dp16(cg->evict_cnt, cg->pressure_cnt));
    }
#endif
#ifdef FX94
        for(unsigned i=0;i<2;i++)
            diag_emit(fx_ok[3*i],fx_ok[3*i+1],fx_ok[3*i+2],(214u+i)|(fx_err<<8),fx_skip);
#endif
#if defined(ASUKA_OS3_MIOS_MOTION_H) && !defined(ASUKA_OS3_HOST_TEST)
    diag_emit_mios_motion(1);
#endif
    const AsukaGe2dProbeSnapshot *s = &g->stage1;
    /* Page 245: Read-only live stock GE2D CmdQ & MMIO CTRL/STATUS snapshot for Phase 2 */
    const volatile AsukaGeData *ge = 0;
#if !defined(ASUKA_QEMU) && !defined(QEMU_SIM) && !defined(GE2D_HOST_TEST) && !defined(ASUKA_OS3_HOST_TEST)
    if(s->queue_abi_ok) ge=asuka_ge2d_stock_ge_ptr();
#endif
    unsigned queue=ge_queue_observe(ge), device=0;
    uint32_t ge_ctrl = 0u, ge_st = 0u, wr_off = 0u, cur_id = 0u;
    int32_t empty_sz = 0;
    uint8_t ge_live_flags = 0u;
#if !defined(ASUKA_QEMU) && !defined(QEMU_SIM) && !defined(GE2D_HOST_TEST) && !defined(ASUKA_OS3_HOST_TEST)
    if(s->queue_abi_ok)
        device=ge_device_mask((const volatile uint8_t *)0x403c9a64u);
    if (s->stage1_ready && queue==1 && (uintptr_t)ge==s->ge_ptr) {
        volatile uint32_t *mmio = asuka_ge2d_mmio_base();
        ge_ctrl = mmio[ASUKA_GE_REG_CTRL >> 2];
        ge_st   = mmio[ASUKA_GE_REG_STATUS >> 2];
        ge_live_flags |= 1u;
    }
#endif
    if (ge) {
        wr_off   = (uint32_t)ge->write_offset;
        cur_id   = ge->cur_id;
        empty_sz = ge->empty_size;
        if (ge->hw_running) ge_live_flags |= 2u;
        if (ge->cur_batch)  ge_live_flags |= 4u;
        if (ge->batch_full) ge_live_flags |= 8u;
        ge_live_flags |= (uint8_t)((ge->ge_mode & 3u) << 4);
    }
    /* Keep the original page 245 intact. Separate observations do not grant ownership. */
    unsigned end_queue=ge_queue_observe(ge);
    queue|=end_queue|(queue!=end_queue?64u:0u);
    if (ge_requested) ge_live_flags |= 0x40u;
    (void)diag_emit(ge_ctrl, ge_st, wr_off,
        245u | ((uint32_t)ge_live_flags << 8) | ((cur_id & 0xFFFFu) << 16), (uint32_t)empty_sz);

    /* Page 250: V94 (0x5E) queue/device masks + read-only ABI/clock audit flags + CMA low watermark. */
    uint32_t v56_audit = (uint32_t)s->dcache_abi_ok |
                         ((uint32_t)s->pm_abi_ok << 1) |
                         (1u << 2) | /* 1945 stock has no compiled GE client producer */
                         ((uint32_t)s->stage1_ready << 3) |
                         ((uint32_t)g->disabled_by_fault << 4) |
                         ((uint32_t)g->ownership_paused << 5) |
                         ((uint32_t)g->ota_paused << 6) |
                         ((uint32_t)(ge_requested & 1u) << 7) |
                         ((uint32_t)s->clk_ok << 8) |
                         ((uint32_t)ASUKA_GE2D_STAGE2_SELFTEST_ENABLE << 9);
    (void)diag_emit(queue,device,v56_audit,
        dp8(250u,0x71u,s->queue_abi_ok,s->hal_ge_ok),
        ve_cma.contig_min);
    (void)diag_emit(g->req_seq,g->done_seq,
        (uint32_t)g->last_op | (((uint32_t)g->last_w & 0xFFFu) << 8) | (((uint32_t)g->last_h & 0xFFFu) << 20),
        dp8(251u,g->stage2.fail_stage,g->stage2.quarantined_count,(g->first_err & 0xFu) | ((g->last_err & 0xFu) << 4)),
        dp16((uint32_t)g->peak_ms | ((uint32_t)(g->first_err_stage & 0x7Fu) << 8), diag_errors));

#ifdef ASUKA_OS3_DE_DUAL_LAYER_H
    /* Page 246: CarPlay 3-tier CMA allocation & DE presentation telemetry */
    const __typeof__(g_de_dual) *dd = &g_de_dual;
    uint32_t cp_fl = (uint32_t)(dd->pp_mode & 3u) |
                     ((uint32_t)dd->pp_ready << 2) |
                     ((uint32_t)dd->vi_active << 3) |
                     ((uint32_t)dd->direct_hooked << 4) |
                     ((uint32_t)dd->disabled_by_fault << 5) |
                     ((uint32_t)dd->pp_alloc_failed << 6) |
                     ((uint32_t)(diag_cp_last_mode & 3u) << 8) |
                     ((diag_cp_enter_cnt & 0xFFu) << 10) |
                     ((diag_cp_no_mem_total & 0x3Fu) << 18);
    (void)diag_emit(dd->pp_buf[0], dd->pp_buf[1], dd->present_ok,
        246u | (cp_fl << 8), dp16(dd->pp_flips, dd->fallback_count));
#endif

    /* Page 247: Ring HUD sidebar state & LVGL frame render timing telemetry */
    uint32_t avg_ms = diag_ui_gui_frames ? (diag_ui_gui_sum_ms / diag_ui_gui_frames) : 0u;
    if (avg_ms > 255u) avg_ms = 255u;
    (void)diag_emit(diag_ui_refresh_cnt, diag_ui_gui_frames, diag_ui_slow_cnt,
        dp8(247u, diag_ring_wp_opt, diag_ring_flags, avg_ms),
        dp16(diag_ui_gui_max_ms, diag_errors));
}

static void diag_write_ge2d_probe(uint32_t now){
    DIAG_DC_CACHE();
    diag_now = now;
    AsukaGe2dState *g = &g_ge2d;
    if(g->last_selection!=ge_requested){
        g->last_selection=ge_requested;
        g->stage1.log_written=0u;
        if(ge_requested && g->stage2.ran && !g->stage2.passed &&
           (g->stage2.fail_stage==12u || g->stage2.fail_stage==13u) &&
           !g->disabled_by_fault && !g->ownership_paused && !g->stage2.quarantined_count){
            g->stage2.ran=0u; g->stage2.log_written=0u;
        }
        diag_write_ge2d_runtime_pages();
    }
#ifndef AMM_PORT
    unsigned batch[64];
#endif
    int do_sum = 0, do_s2 = 0;
    if (!g->probed || !g->stage1.log_written || (g->stage2.ran && !g->stage2.log_written)) {
        if (!g->probed || !g->stage1.log_written) (void)asuka_ge2d_stage1_probe(now);
        diag_write_ge2d_summary_pages();
        diag_ge2d_sum_last_ms = now;
    } else if (now - diag_ge2d_sum_last_ms >= 120000u) {
        do_sum = 1;
        diag_ge2d_sum_last_ms = now;
    }
    if(now - diag_ge2d_s2_last_ms >= 30000u || (!diag_ge2d_s2_last_ms && now >= 3000u)){
        diag_ge2d_s2_last_ms = now;
        do_s2 = 1;
    }
    if (do_sum || do_s2) {
#ifdef AMM_PORT
        if(!diag_bulk_begin(64u))return;
#else
        bulk_buf = batch; bulk_cap = 64u; queued = 0u;
#endif
        if (do_sum) diag_write_ge2d_summary_pages();
        if (do_s2) {
            (void)diag_emit(loop_samples,loop_over16,loop_peak,210u,loop_relaxed);
#ifdef ASUKA_OS3_BOOT_IDLE_AUDIT_H
#ifdef FX94
            (void)diag_emit(music_ms,music_n,music_swaps,213u|((music_slow&65535u)<<8),music_gui);
#endif
            const BootIdleAudit *ba = &g_boot_audit;
            const HomePerfMeter *hp = &g_home_perf;
            (void)diag_emit(ba->first_vehicle_ms,ba->first_home_ms,ba->first_cp_ms,
                221u|((unsigned)ba->marks<<8),ba->fault_retry_backoff_skips);
            (void)diag_emit(ba->idle_ticks,ba->idle_redraws,hp->composed_frames,
                220u,hp->submitted_frames);
            (void)diag_emit(hp->dt_gt33_cnt,hp->dt_gt50_cnt,hp->max_interval_ms,
                216u,g_psched.backlog_discards);
#endif
            diag_write_ge2d_runtime_pages();
        }
#ifdef AMM_PORT
        diag_bulk_end(1);
#else
        (void)diag_drain();
        bulk_buf = NULL; bulk_cap = 0u;
#endif
    }
}
#endif

#ifdef MR_SLOTS
static __attribute__((noinline)) void mr_snapshot(unsigned scene){
    _Static_assert(MR_COUNT==36,"LOG2 batch size");
    unsigned *m=md;
    for(unsigned i=0;i<2;i++){
        unsigned *q=m+SYS_TOTAL+i*4;
        if(!pp_info(i,q))q[0]=0;
    }
    m[CACHE]=g_cgov.cache_size_now;
    m[EVICT]=g_cgov.evict_cnt;
    m[SCENE]=scene;
    m[BANK_MASK]=(unsigned)g_ext_inited | ((unsigned)mr_reloc_cleared<<8) | (MR_BANK_COUNT<<16);
#ifdef AMM_PORT
    if(!diag_bulk_begin(72u))return;
#else
    unsigned batch[72];
    bulk_buf=batch;bulk_cap=72;queued=0;
#endif
    for(unsigned i=0;i<MR_COUNT;i+=4)
        diag_emit(m[i],m[i+1],m[i+2],(190u+i/4)|(138u<<8),m[i+3]);
#ifdef AMM_PORT
    diag_bulk_end(0);
#else
    bulk_buf=NULL;bulk_cap=0;
#endif
}
#endif
static void diag_write(unsigned now,int speed,int soc,int power,int cp,int radar,int pwm,int tcs){
    DIAG_DC_CACHE();
    diag_now = now;
#if defined(ASUKA_OS3_MIOS_MOTION_H) && !defined(ASUKA_OS3_HOST_TEST)
    if(g_mios_mot_p && g_mios_mot.log_dirty && (uint32_t)(now - g_mios_mot.last_log_ms) >= 500u){
        g_mios_mot.last_log_ms = now;
        g_mios_mot.log_dirty = 0u;
        diag_emit_mios_motion(0);
    }
#endif
    if(now-diag_last<30000u && (diag_last||now<3000u))return;
    diag_last=now;
    (void)diag_emit((unsigned)speed,(unsigned)soc,(unsigned)power,
        dp8((unsigned)page,profile.opt[2],(unsigned)cp,(unsigned)radar),
        dp16(((unsigned)pwm&255u)|(((unsigned)tcs&255u)<<8),diag_errors));
}
/* Do not rotate during export. The phone may already have read os32.old. */
#ifdef ASUKA_OS3_GE2D_ACCEL_H
static int diag_summary_fits(void){
    int fd=n3_posix_open(DIAG_CUR,N3_O_RDONLY,0);
    if(fd<0)return 0;
    int end=n3_posix_lseek(fd,0,2);
    n3_posix_close(fd);
    return end>=0 && end<=DIAG_LIMIT-27*32;
}
#endif
static int diag_read(unsigned which,unsigned off,uint8_t *dst,unsigned *total){
    if(which>1||off>DIAG_LIMIT||off%32)return -1;
#ifdef ASUKA_OS3_GE2D_ACCEL_H
    /* Flush latest Stage 1/2/3 + first-fault summary before export so 2 MiB rotation never drops boot results. */
    if(which==1u && off==0u && !g_ge2d.ota_paused && diag_summary_fits()){
        diag_now = asuka_ge2d_now_ms();
        if(g_ge2d.probed) diag_write_ge2d_summary_pages();
        diag_write_ge2d_runtime_pages();
#ifdef ASUKA_OS3_DE_DUAL_LAYER_H
        diag_intro_details();
#endif
    }
#endif
    if(!diag_recover_rotation())return -1;
    int fd=n3_posix_open(which?DIAG_CUR:DIAG_PREV,N3_O_RDONLY,0);
    *total=0;
    if(fd<0)return off?-1:0;
    int end=n3_posix_lseek(fd,0,2),n=-1;
    if(end>=0&&end<=DIAG_LIMIT&&off<=(unsigned)end){
        *total=(unsigned)end&~31u;
        n=*total-off>2048?2048:*total-off;
        if(n&&(n3_posix_lseek(fd,off,0)!=(int)off||n3_posix_read(fd,dst,n)!=n))n=-1;
        for(int i=0;i<n;i+=32){
            const uint8_t *p=dst+i;
            if(p[0]!=76||p[1]!=79||p[2]!=71||p[3]!=50){n=-1;break;}
        }
    }
    n3_posix_close(fd);
    return n;
}
