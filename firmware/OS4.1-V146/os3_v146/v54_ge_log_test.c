/* V54 (OS3.9.22): Production-gate (STAGE3=0) + LOG2 Page 250/251 CSV-parity & 25-record headroom test. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define GE2D_HOST_TEST 1
/* Keep ASUKA_GE2D_STAGE3_COMPILE_ENABLE at its production default (0)! */
#include "ge2d_accel.h"
#include "router.h"
#include "theme_crc.h"

#define N3_O_RDWR   2
#define N3_O_CREAT  4
#define N3_O_RDONLY 0

static struct { uint32_t contig_min, low_skips; } ve_cma = { 0x1A2B3Cu, 3u };
static struct { uint32_t commits; } ve_metrics = { 7u };
static uint8_t g_files[2][1048576];
static int opens,closes,writes;
static int g_sizes[2], g_pos;
static int n3_posix_open(const char *p, int f, int m) { if(strstr(p,".rot") || (strstr(p,".old")&&!g_sizes[0]))return -1; opens++; (void)f; (void)m; g_pos = 0; return !!strstr(p, ".log"); }
static int n3_posix_lseek(int fd, int off, int how) { g_pos = (how == 2) ? g_sizes[fd] : off; return g_pos; }
static int n3_posix_write(int fd, const void *p, int n) {
    ++writes;
    assert(g_pos >= 0 && g_pos + n <= 1048576);
    memcpy(g_files[fd] + g_pos, p, (size_t)n);
    g_sizes[fd] = g_pos + n;
    return n;
}
static int n3_posix_read(int fd, void *p, int n) {
    assert(g_pos + n <= g_sizes[fd]);
    memcpy(p, g_files[fd] + g_pos, (size_t)n);
    return n;
}
static int n3_posix_unlink(const char *p) { (void)p; g_sizes[0] = 0; return 0; }
static int n3_posix_rename(const char *a, const char *b) {
    (void)a; (void)b;
    memcpy(g_files[0], g_files[1], (size_t)g_sizes[1]);
    g_sizes[0] = g_sizes[1];
    g_sizes[1] = 0;
    return 0;
}
static int n3_posix_close(int fd) { closes++; (void)fd; return 0; }

#include "slot_snapshot.h"
#define ASUKA_OS3_DE_DUAL_LAYER_H 1
#define asuka_get_last_power_mode() 0
#define asuka_get_boot_animation_mode() 0
#define asuka_get_remote_power_on_countdown() 0
#define asuka_get_bt_unlock_status() 0
#define asuka_get_boot_animation_is_showed() 0
static unsigned pp_retries;
static struct {unsigned present_ok,pp_mode,pp_ready,vi_active,direct_hooked,disabled_by_fault,
    pp_alloc_failed,pp_buf[2],pp_flips,fallback_count;}g_de_dual;
#define PP_TRACE 1
#define V59_CP_ONLY 1
#define ASUKA_OS3_HOST_TEST 1
#include "projection_guard.h"
static unsigned pp_hold,pp_low_free,pp_low_max,ge_live_attempt,ge_live_base,ge_live_skip,ge_live_max;
static volatile uint32_t cp_cb_total, cp_cb_copy_max_ms, cp_ready_tick;
static uint32_t cp_wake_max_ms, cp_sync_max_ms, cp_fast_flips;
static volatile uint32_t cp_ge_ok, cp_ge_fb_count, cp_ge_fb_reason, cp_ge_src_addr, cp_ge_max_ms;
static uint32_t cp_backend_max_ms, cp_cockpit_max_ms, cp_sleep_max_ms, pp_fb_idle_ever;
static unsigned pp_trace[6][8];
#include "home_ge_stats.h"
#define ASUKA_OS3_CMA_CACHE_GOV_H 1
static struct {unsigned cache_size_now,cma_contig_now,cma_contig_min,abi_ok,scene,cache_max_now,evict_cnt,pressure_cnt;} g_cgov;
static unsigned home_rate=60;
#define FX94 1
static unsigned fx_ok[6]={11,12,13,14,15,16},fx_err=3,fx_skip=17;
#include "diagnostics.h"

int main(void) {
    unsigned sample[8]={0};
    diag_group=1;
    for(int i=0;i<20;i++){sample[1]=i;assert(diag_append_rec(sample));}
    diag_finish();assert(opens==1 && closes==1 && g_sizes[1]==640);
    g_sizes[1]=DIAG_LIMIT-32;
    assert(diag_append_rec(sample) && diag_append_rec(sample));
    diag_finish();diag_group=0;
    assert(g_sizes[0]==DIAG_LIMIT && g_sizes[1]==32 && opens==closes && diag_fd==-1);
    g_sizes[0]=g_sizes[1]=0;
    int start=writes;
    unsigned batch[64];
    bulk_buf=batch; bulk_cap=64u; queued=0u;
    diag_group=1;
    for(int i=0;i<20;i++){sample[1]=i;assert(diag_append_rec(sample));}
    assert(diag_drain() && writes-start==3);
    for(unsigned i=0;i<20;i++){
        uint32_t r[8];memcpy(r,g_files[1]+i*32,32);
        assert(r[1]==i && r[7]==theme_crc32((const uint8_t*)r,28));
    }
    g_sizes[1]=DIAG_LIMIT-32;
    for(int i=0;i<3;i++)assert(diag_append_rec(sample));
    assert(diag_drain() && g_sizes[0]==DIAG_LIMIT && g_sizes[1]==64);
    bulk_buf=NULL; bulk_cap=0u; diag_group=0;diag_finish();g_sizes[0]=g_sizes[1]=0;
    /* 1. Production compile gate (ASUKA_GE2D_STAGE3_COMPILE_ENABLE == 0) must block HW submit */
    uint16_t buf[64 * 32] __attribute__((aligned(64)));
    assert(ASUKA_GE2D_STAGE3_COMPILE_ENABLE == 0);
    assert(asuka_ge2d_stage3_ready() == 0);
    assert(asuka_ge2d_hw_exec_locked(ASUKA_GE_OP_FILLRECT, buf, 128u, 0, 0u, 64u, 32u, 0xF800u) == ASUKA_GE_ERR_BUSY);
    assert(g_ge2d.req_seq == 0u && g_ge2d.done_seq == 0u);

    /* 2. Populate V54 telemetry state and verify exact iOS CustomThemeClient.swift CSV decoding for Pages 250 & 251 */
    memset(&g_ge2d, 0, sizeof(g_ge2d));
    g_ge2d.probed = 1u;
    g_ge2d.stage1.queue_abi_ok = 1u;
    g_ge2d.stage1.hal_ge_ok = 1u;
    g_ge2d.stage1.dcache_abi_ok = 1u;
    g_ge2d.stage1.pm_abi_ok = 1u;
    g_ge2d.stage1.clk_ok = 1u;
    g_ge2d.stage1.stage1_ready = 1u;
    g_ge2d.req_seq = 12u;
    g_ge2d.done_seq = 11u;
    g_ge2d.last_op = ASUKA_GE_OP_BITBLT;
    g_ge2d.last_w = 480u;
    g_ge2d.last_h = 272u;
    g_ge2d.stage2.ran = 1u;
    g_ge2d.stage2.fail_stage = 6u;
    g_ge2d.stage2.quarantined_count = 2u;
    g_ge2d.first_err = ASUKA_GE_ERR_TIMEOUT;
    g_ge2d.first_err_stage = 30u;
    g_ge2d.last_err = ASUKA_GE_ERR_QUARANTINE;
    g_ge2d.peak_ms = 9u;
    g_ge2d.ownership_paused = 1u;
    ge_requested = 1;
    diag_errors = 4u;

    g_ge2d.start_status=0x31u;g_ge2d.last_hw_status=0x31u;g_ge2d.poll_exit=5;
    g_ge2d.first_finish_ms=1;g_ge2d.poll_count=23;g_ge2d.poll_ms=12;
    slot_snapshot=(SlotSnapshot){1,2,1,0,5,1};
    boot_bound=boot_total=55;boot_route=1;
    g_sizes[0] = g_sizes[1] = 0;
    uint8_t export_buf[2048];
    unsigned total = 0u;
    /* Worst-case flush: summary (5 records: 238,239,242,243,244) + runtime (7 records: 240,241,245,250,251,247) */
    roi_stats.roi=3;roi_stats.recovered=6;roi_stats.max_bytes=75552;
    v66.pressure=9;v66.full=3;v66.roi=2;v66.recovered=4;v66.peak_ms=7;
    v66.skips=3;v66.faults=1;v66.low_cma=49152;v66.max_bytes=261120;
    home_park_loops=345; home_active_ms=1200; home_ticks=66; home_swaps=48;
    g_hge_stats.frames=57;
    unsigned theme_pages=0, fx_pages=0;
    int n = diag_read(1u, 0u, export_buf, &total);
    assert(n > 0 && total == (unsigned)n && total == 27u * 32u);

    int saw226 = 0, saw227 = 0, saw250 = 0, saw251 = 0,saw252=0,saw253=0,saw254=0,saw255=0;
    for (unsigned i = 0u; i + 32u <= total; i += 32u) {
        const uint8_t *p = export_buf + i;
        uint32_t rec[8];
        memcpy(rec, p, 32u);
        assert(rec[0] == 0x32474F4Cu);
        assert(rec[7] == theme_crc32(p, 28u));
        uint8_t pg = p[20], wp = p[21], cp = p[22], rl = p[23] & 15u, rr = p[23] >> 4;
        uint8_t pwm = p[24];
        int8_t tcs = (int8_t)p[25];
        uint16_t werr = (uint16_t)(p[26] | ((uint16_t)p[27] << 8));
        if(pg==214||pg==215){
            int base=pg==214?11:14;
            assert(rec[2]==base&&rec[3]==base+1&&rec[4]==base+2&&wp==3&&rec[6]==17);
            fx_pages|=1u<<(pg-214);
        }
        if(pg==222u){assert(wp==60 && rec[2]==1200 && rec[3]==66 && rec[4]==48 && rec[6]==345);theme_pages|=4;}
        if(pg==224u){assert(rec[2]==57);theme_pages|=8;}
        if(pg==225u)theme_pages|=16;
        if(pg==226u){saw226=1;}
        if(pg==227u){saw227=1;}
        if(pg==229u){assert(rec[2]==9 && rec[3]==3 && rec[4]==2 && rec[6]==4 && cp==7);theme_pages|=1;}
        if(pg==230u){assert(rec[2]==3 && rec[3]==1 && rec[4]==49152 && rec[6]==261120);theme_pages|=2;}
        if(pg==254u){saw254=1;assert(wp==1 && cp==55 && rl==7 && rr==3);}
        if(pg==255u){saw255=1;assert(wp==1 && cp==2 && rl==1 && rec[4]==1 && rec[6]==113);}
        if(pg==252u){saw252=1;assert(rec[3]==49 && rec[4]==49 && wp==5 && rec[6]==1);}
        if(pg==253u){saw253=1;assert(rec[2]==23 && rec[3]==12 && rec[6]==(480u|(272u<<16)));}
        if (pg == 250u) {
            saw250 = 1;
            assert(wp == 113u);
            assert(cp == 1u);
            assert(rl == 1u && rr == 0u);
            /* power_w = dcache(1) | pm(2) | no_client(4) | s1_ready(8) | owner_paused(32) | ge_req(128) | clk_ok(256) | s2_en(512) */
            assert(rec[4] == (1u | 2u | 4u | 8u | 32u | 128u | 256u | 512u));
            assert(rec[6] == 0x1A2B3Cu);
        } else if (pg == 251u) {
            saw251 = 1;
            assert(rec[2] == 12u && rec[3] == 11u);
            assert((rec[4] & 0xFFu) == ASUKA_GE_OP_BITBLT);
            assert(((rec[4] >> 8) & 0xFFFu) == 480u);
            assert(((rec[4] >> 20) & 0xFFFu) == 272u);
            assert(wp == 6u && cp == 2u);
            assert(rl == ASUKA_GE_ERR_TIMEOUT && rr == ASUKA_GE_ERR_QUARANTINE);
            assert(pwm == 9u && tcs == 30 && werr == 4u);
        }
    }
    assert(fx_pages==3 && theme_pages==31 && saw226 && saw227 && saw250 && saw251 && saw252 && saw253 && saw254 && saw255);

    g_sizes[1]=0;
    cp_duration=10000;cp_seen_total=215;cp_shown_total=180;cp_gui_peak=52;cp_copy_peak=13;
    diag_cp_enter_cnt=3;diag_cp_last_mode=1;
    pp_trace[3][1]=2406;pp_trace[3][2]=154264;pp_trace[3][3]=154264;
    pp_trace[3][4]=41484996;pp_trace[3][5]=0x13603ec;pp_trace[3][6]=39321602;
    cp_count(&cp_stats.duplicate);cp_count(&cp_stats.races);cp_count(&cp_stats.stripes);
    cp_event(&cp_busy_n);pp_low_free=445000;pp_low_max=330000;ge_live_attempt=ge_live_skip=1;
    cp_raw_n=47;cp_direct_ms=8111;diag_cp_initial_mode=0;
    cp_loops=4200;cp_wall=762;cp_relaxed=2800;cp_peak=71;
    diag_group=1;int oldopens=opens;
    diag_write_transition(22000);
    diag_finish();diag_group=0;
    assert(opens==oldopens+1 && diag_fd==-1);
    uint32_t first[8];memcpy(first,g_files[1],32);
    assert(first[5]==(212u|(3u<<16)) && first[2]==47 && first[3]==8111 && first[4]==0 && first[6]==1);
    assert(first[7]==theme_crc32(g_files[1],28));
    unsigned load_row[8];memcpy(load_row,(g_files[1]+32)+7*32,32);
    assert(load_row[2]==4200 && load_row[3]==762 && load_row[4]==2800);
    assert(load_row[5]==(223u|(3u<<16)) && load_row[6]==71);
    assert(load_row[7]==theme_crc32((g_files[1]+32)+7*32,28));
    uint32_t cp_row[8];memcpy(cp_row,(g_files[1]+32),32);
    assert(cp_row[2]==10000 && cp_row[3]==215 && cp_row[4]==180 && !cp_duration);
    assert(cp_row[5]==(237u|(1u<<8)|(3u<<16)) && cp_row[6]==(52u|(13u<<16)));
    assert(cp_row[7]==theme_crc32((g_files[1]+32),28));
    memcpy(cp_row,(g_files[1]+32)+32,32);
    assert(cp_row[5]==0x13603ec && cp_row[6]==39321602 && pp_trace[3][5]==0);
    assert(cp_row[7]==theme_crc32((g_files[1]+32)+32,28));
    memcpy(cp_row,(g_files[1]+32)+64,32);
    assert(cp_row[5]==(235u|(3u<<16)) && cp_row[2]==1 && cp_row[3]==1 && cp_row[4]==1 && cp_row[6]==1);
    assert(cp_row[7]==theme_crc32((g_files[1]+32)+64,28));
    memcpy(cp_row,(g_files[1]+32)+96,32);
    assert(cp_row[5]==(234u|(3u<<16)) && cp_row[2]==445000 && cp_row[3]==330000 && cp_row[6]==257);
    assert(cp_row[7]==theme_crc32((g_files[1]+32)+96,28));
    /* 3. Exact 27-record headroom boundary check (must never rotate during export) */
    g_sizes[1] = DIAG_LIMIT - 27 * 32;
    for (int i = 0; i < 2048; i += 32) memcpy(g_files[1] + i, export_buf, 32);
    assert(diag_summary_fits() == 1);
    assert(diag_read(1u, 0u, export_buf, &total) == 2048);
    assert(g_sizes[0] == 0 && g_sizes[1] <= DIAG_LIMIT && g_sizes[1] > DIAG_LIMIT - 27 * 32);

    g_sizes[1] = DIAG_LIMIT - 26 * 32;
    assert(diag_summary_fits() == 0);
    assert(diag_read(1u, 0u, export_buf, &total) == 2048);
    assert(g_sizes[0] == 0 && g_sizes[1] == DIAG_LIMIT - 26 * 32);

    puts("PASS V54 production gate, Page 250/251 CSV parity, 27-record headroom");
    return 0;
}
