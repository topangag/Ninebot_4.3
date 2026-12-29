/* Local aggregate records only. No radio payloads, account IDs or keys. */
#define DIAG_CUR "/data/asuka/os32.log"
#define DIAG_PREV "/data/asuka/os32.old"
#define DIAG_LIMIT 1048576
static int diag_allowed,slot_allowed;
static unsigned diag_last,diag_errors;

static int diag_append_rec(unsigned rec[8]){
    rec[0]=0x32474f4cu; /* "LOG2" */
    rec[7]=theme_crc32((const uint8_t*)rec,28);
    int fd=n3_posix_open(DIAG_CUR,N3_O_RDWR|N3_O_CREAT,0644);
    if(fd<0){diag_errors++;return 0;}
    int end=n3_posix_lseek(fd,0,2);
    if(end<0||end>DIAG_LIMIT){n3_posix_close(fd);diag_errors++;return 0;}
    if(end==DIAG_LIMIT){
        n3_posix_close(fd);
        (void)n3_posix_unlink(DIAG_PREV);
        if(n3_posix_rename(DIAG_CUR,DIAG_PREV)){diag_errors++;return 0;}
        fd=n3_posix_open(DIAG_CUR,N3_O_RDWR|N3_O_CREAT,0644);
        if(fd<0){diag_errors++;return 0;}
        end=0;
    }
    /* Recover the last incomplete record after power loss. */
    end&=~31;
    int ok=1;
    if(n3_posix_lseek(fd,end,0)!=end||n3_posix_write(fd,rec,32)!=32){diag_errors++;ok=0;}
    if(n3_posix_close(fd)){diag_errors++;ok=0;}
    return ok;
}

#ifdef ASUKA_OS3_GE2D_ACCEL_H
static uint32_t diag_ge2d_s2_last_ms;
static uint32_t diag_ge2d_sum_last_ms;
static uint32_t diag_ui_refresh_cnt, diag_ui_gui_frames, diag_ui_gui_sum_ms, diag_ui_slow_cnt;
static uint16_t diag_ui_gui_max_ms;
static uint8_t  diag_cp_last_mode;
static uint32_t diag_cp_enter_cnt, diag_cp_no_mem_total;
static uint8_t  diag_ring_wp_opt, diag_ring_flags;
/* Write standard 32-byte LOG2 frames (pages 238-247) into os32.log so the existing
 * iOS App CSV exporter retrieves GE2D CmdQ probe, CarPlay CMA tier, and Ring HUD perf. */
static void diag_write_ge2d_summary_pages(uint32_t now){
    unsigned r[8];
    r[1] = now;
    const AsukaGe2dProbeSnapshot *s = &g_ge2d.stage1;
    uint32_t flags = (uint32_t)s->stage1_ready | ((uint32_t)s->qemu_skipped << 1) |
                     ((uint32_t)s->lock_ok << 2) | ((uint32_t)s->event_ok << 3) |
                     ((uint32_t)s->ops_ok << 4) | ((uint32_t)g_ge2d.hw_ready << 5) |
                     ((uint32_t)s->hal_ge_ok << 6) | ((uint32_t)g_ge2d.ownership_paused << 7);
    r[2]=s->sid_ver; r[3]=s->ge_ptr; r[4]=s->ge_version_id;
    r[5]=238u|((s->ge_mode&0xFFu)<<8)|((uint32_t)s->hw_running<<16)|(flags<<24);
    r[6]=s->total_size;
    int ok1 = diag_append_rec(r);
    r[2]=s->cmd_phys; r[3]=(uint32_t)s->empty_size; r[4]=s->base_phys;
    r[5]=239u|((s->status&0xffffffu)<<8); r[6]=s->dither_phys;
    if(ok1 && diag_append_rec(r) && g_ge2d.probed) g_ge2d.stage1.log_written = 1u;

    if(g_ge2d.stage2.ran){
        const AsukaGe2dStage2State *s2 = &g_ge2d.stage2;
        r[2]=(uint32_t)s2->ran | ((uint32_t)s2->passed<<8) | ((uint32_t)s2->fail_stage<<16) | ((uint32_t)s2->tests_passed<<24);
        r[3]=(uint32_t)s2->pixel_diffs | ((uint32_t)s2->guard_errs<<16);
        r[4]=(uint32_t)s2->fill_ms[3] | ((uint32_t)s2->blit_ms[3]<<8) |
             ((uint32_t)s2->cpu_fill_ms[3]<<16) | ((uint32_t)s2->cpu_blit_ms[3]<<24);
        r[5]=242u | ((uint32_t)s2->quarantined_count<<8) | ((uint32_t)g_ge2d.last_err<<16) |
             ((uint32_t)((g_ge2d.ownership_paused&1u)|((g_ge2d.disabled_by_fault&1u)<<1)|
                         ((s2->min_size_idx&3u)<<2)|((asuka_ge2d_stage3_ready()&1u)<<4))<<24);
        r[6]=s2->ran_ms;
        int ok2 = diag_append_rec(r);
        r[2]=(uint32_t)s2->fill_ms[0] | ((uint32_t)s2->fill_ms[1]<<8) |
             ((uint32_t)s2->fill_ms[2]<<16) | ((uint32_t)s2->fill_ms[3]<<24);
        r[3]=(uint32_t)s2->blit_ms[0] | ((uint32_t)s2->blit_ms[1]<<8) |
             ((uint32_t)s2->blit_ms[2]<<16) | ((uint32_t)s2->blit_ms[3]<<24);
        r[4]=(uint32_t)s2->cpu_blit_ms[0] | ((uint32_t)s2->cpu_blit_ms[1]<<8) |
             ((uint32_t)s2->cpu_blit_ms[2]<<16) | ((uint32_t)s2->cpu_blit_ms[3]<<24);
        r[5]=243u | (((uint32_t)(g_ge2d.s3_en_clear&1u)|((uint32_t)(g_ge2d.s3_en_cp_copy&1u)<<1)|
                      ((uint32_t)(asuka_ge2d_stage3_ready()&1u)<<2)|((uint32_t)ge_requested<<3))<<8) | ((uint32_t)g_ge2d.timeout_count<<16);
        r[6]=g_ge2d.s3_min_pixels;
        if(ok2 && diag_append_rec(r)) g_ge2d.stage2.log_written = 1u;
    }
    if(g_ge2d.first_err){
        /* Page 244: latched first-fault summary (never overwritten by subsequent faults). */
        r[2]=(uint32_t)g_ge2d.first_err | ((uint32_t)g_ge2d.first_err_stage<<8) |
             ((uint32_t)g_ge2d.last_err<<16) | ((uint32_t)g_ge2d.consec_faults<<24);
        r[3]=g_ge2d.first_err_ms;
        r[4]=g_ge2d.last_dst;
        r[5]=244u | ((uint32_t)g_ge2d.stage2.fail_stage<<8) |
             ((uint32_t)((g_ge2d.ownership_paused&1u)|((g_ge2d.disabled_by_fault&1u)<<1))<<16);
        r[6]=g_ge2d.timeout_count;
        (void)diag_append_rec(r);
    }
}

static void diag_write_phase2_telemetry(uint32_t now){
    unsigned r[8];
    r[1]=now;
    /* Page 245: Read-only live stock GE2D CmdQ & MMIO CTRL/STATUS snapshot for Phase 2 */
    const AsukaGeData *ge = asuka_ge2d_stock_ge_ptr();
    uint32_t ge_ctrl = 0u, ge_st = 0u, wr_off = 0u, cur_id = 0u;
    int32_t empty_sz = 0;
    uint8_t ge_live_flags = 0u;
#if !defined(ASUKA_QEMU) && !defined(QEMU_SIM) && !defined(GE2D_HOST_TEST) && !defined(ASUKA_OS3_HOST_TEST)
    if (g_ge2d.stage1.stage1_ready) {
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
    if (ge_requested) ge_live_flags |= 0x40u;
    r[2] = ge_ctrl;
    r[3] = ge_st;
    r[4] = wr_off;
    r[5] = 245u | ((uint32_t)ge_live_flags << 8) | ((cur_id & 0xFFFFu) << 16);
    r[6] = (uint32_t)empty_sz;
    (void)diag_append_rec(r);

#ifdef ASUKA_OS3_DE_DUAL_LAYER_H
    /* Page 246: CarPlay 3-tier CMA allocation & DE presentation telemetry */
    uint32_t cp_fl = (uint32_t)(g_de_dual.pp_mode & 3u) |
                     ((uint32_t)(g_de_dual.pp_ready & 1u) << 2) |
                     ((uint32_t)(g_de_dual.vi_active & 1u) << 3) |
                     ((uint32_t)(g_de_dual.direct_hooked & 1u) << 4) |
                     ((uint32_t)(g_de_dual.disabled_by_fault & 1u) << 5) |
                     ((uint32_t)(g_de_dual.pp_alloc_failed & 1u) << 6) |
                     ((uint32_t)(diag_cp_last_mode & 3u) << 8) |
                     ((diag_cp_enter_cnt & 0xFFu) << 10) |
                     ((diag_cp_no_mem_total & 0x3Fu) << 18);
    r[2] = g_de_dual.pp_buf[0];
    r[3] = g_de_dual.pp_buf[1];
    r[4] = g_de_dual.present_ok;
    r[5] = 246u | (cp_fl << 8);
    r[6] = (g_de_dual.pp_flips & 0xFFFFu) | ((g_de_dual.fallback_count & 0xFFFFu) << 16);
    (void)diag_append_rec(r);
#endif

    /* Page 247: Ring HUD sidebar state & LVGL frame render timing telemetry */
    uint32_t avg_ms = diag_ui_gui_frames ? (diag_ui_gui_sum_ms / diag_ui_gui_frames) : 0u;
    if (avg_ms > 255u) avg_ms = 255u;
    r[2] = diag_ui_refresh_cnt;
    r[3] = diag_ui_gui_frames;
    r[4] = diag_ui_slow_cnt;
    r[5] = 247u | ((uint32_t)diag_ring_wp_opt << 8) | ((uint32_t)diag_ring_flags << 16) | (avg_ms << 24);
    r[6] = (uint32_t)diag_ui_gui_max_ms | ((diag_errors & 0xFFFFu) << 16);
    (void)diag_append_rec(r);
}

static void diag_write_ge2d_runtime_pages(uint32_t now){
    unsigned r[8];
    r[1]=now;
    r[2]=g_ge2d.fill_ok; r[3]=g_ge2d.blit_ok; r[4]=g_ge2d.fallback_count;
    r[5]=240u|((g_ge2d.timeout_count&0xFFu)<<8)|((uint32_t)g_ge2d.consec_faults<<16)|
         ((uint32_t)((g_ge2d.disabled_by_fault&1u)|((g_ge2d.hw_ready&1u)<<1)|
                     ((g_ge2d.last_err&7u)<<2)|((g_ge2d.ownership_paused&1u)<<6)|
                     ((g_ge2d.ota_paused&1u)<<7))<<24);
    r[6]=(uint32_t)g_ge2d.peak_ms|((uint32_t)(g_ge2d.last_w&0xFFFu)<<8)|((uint32_t)(g_ge2d.last_h&0xFFFu)<<20);
    (void)diag_append_rec(r);
    r[2]=g_ge2d.s3_carplay_blits; r[3]=g_ge2d.s3_argb_fills; r[4]=ve_cma.contig_min;
    r[5]=241u|((ve_metrics.commits&0xFFFFFFu)<<8);
    r[6]=(uint32_t)g_ge2d.peak_ms|((ve_cma.low_skips&0xFFFFu)<<16);
    (void)diag_append_rec(r);
    diag_write_phase2_telemetry(now);
}

static void diag_write_ge2d_probe(uint32_t now){
    if(g_ge2d.last_selection!=ge_requested){
        g_ge2d.last_selection=ge_requested;
        g_ge2d.stage1.log_written=0u;
        diag_write_ge2d_runtime_pages(now);
    }
    if(!g_ge2d.probed || !g_ge2d.stage1.log_written){
        (void)asuka_ge2d_stage1_probe(now);
        diag_write_ge2d_summary_pages(now);
        diag_ge2d_sum_last_ms = now;
    } else if(g_ge2d.stage2.ran && !g_ge2d.stage2.log_written){
        diag_write_ge2d_summary_pages(now);
        diag_ge2d_sum_last_ms = now;
    } else if(now - diag_ge2d_sum_last_ms >= 120000u){
        /* Re-emit Stage 1 + Stage 2 summary every 120s so 2 MiB rotation never loses boot results. */
        diag_write_ge2d_summary_pages(now);
        diag_ge2d_sum_last_ms = now;
    }
    if(now - diag_ge2d_s2_last_ms >= 30000u || (!diag_ge2d_s2_last_ms && now >= 3000u)){
        diag_ge2d_s2_last_ms = now;
        diag_write_ge2d_runtime_pages(now);
    }
}
#endif

static void diag_write(unsigned now,int speed,int soc,int power,int cp,int radar,int pwm,int tcs){
    if(now-diag_last<30000u && (diag_last||now<3000u))return;
    diag_last=now;
    unsigned rec[8]={0u,now,(unsigned)speed,(unsigned)soc,(unsigned)power,
        (unsigned)page|((unsigned)profile.opt[2]<<8)|(((unsigned)cp&255u)<<16)|(((unsigned)radar&255u)<<24),
        ((unsigned)pwm&255u)|(((unsigned)tcs&255u)<<8)|((diag_errors&65535u)<<16),0u};
    (void)diag_append_rec(rec);
}
/* Do not rotate during export. The phone may already have read os32.old. */
#ifdef ASUKA_OS3_GE2D_ACCEL_H
static int diag_summary_fits(void){
    int fd=n3_posix_open(DIAG_CUR,N3_O_RDONLY,0);
    if(fd<0)return 0;
    int end=n3_posix_lseek(fd,0,2);
    n3_posix_close(fd);
    return end>=0 && end<=DIAG_LIMIT-10*32;
}
#endif
static int diag_read(unsigned which,unsigned off,uint8_t *dst,unsigned *total){
    if(which>1||off>DIAG_LIMIT||off%32)return -1;
#ifdef ASUKA_OS3_GE2D_ACCEL_H
    /* Flush latest Stage 1/2/3 + first-fault summary before export so 2 MiB rotation never drops boot results. */
    if(which==1u && off==0u && !g_ge2d.ota_paused && diag_summary_fits()){
        uint32_t now_export = asuka_ge2d_now_ms();
        if(g_ge2d.probed) diag_write_ge2d_summary_pages(now_export);
        diag_write_ge2d_runtime_pages(now_export);
    }
#endif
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
