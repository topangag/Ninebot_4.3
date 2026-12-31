/* Exercise the production LOG2 writer with the stock host filesystem stubs. */
#include "cp_frame_dedup.h"
#include "home_perf_roi.h"
#include "mem_budget.h"
#include "display_handoff.h"
#include "page_sched.h"
#include "boot_idle_audit.h"
#define main v54_existing_checks
#include "v54_ge_log_test.c"
#undef main
int main(void){
    boot_audit_mark(&g_boot_audit,0,1,0,0);
    boot_audit_mark(&g_boot_audit,150,1,1,0);
    boot_audit_mark(&g_boot_audit,600,1,1,1);
    assert(g_boot_audit.first_vehicle_ms==0 && g_boot_audit.first_home_ms==150 && g_boot_audit.first_cp_ms==600);
    assert(g_boot_audit.marks==15);
    mem_budget_sample(&g_mem_budget,0,0,900000,440000,0,0);
    mem_budget_sample(&g_mem_budget,400000,200000,800000,430000,0,0);
    assert(g_mem_budget.cma_free_min==0 && g_mem_budget.cma_contig_min==0);
    assert(g_mem_budget.psram_free_min==800000 && g_mem_budget.psram_contig_min==430000);
    cp_lat_record_shown(&g_cp_lat,100,50,0,0,0);
    cp_lat_record_shown(&g_cp_lat,152,50,0,0,0);
    diag_cp_enter_cnt=263;
    cp_duration=1000;
    g_handoff.alarm_preempts=1;
    g_handoff.alarm_reentries=1;
    diag_write_transition(2000);
    g_ge2d.probed=1;
    g_ge2d.stage1.log_written=1;
    diag_write_ge2d_probe(35000);
    diag_finish();
    unsigned seen=0;
    for(int i=0;i<g_sizes[1];i+=32){
        unsigned r[8];memcpy(r,g_files[1]+i,32);
        assert(r[0]==0x32474f4cu && r[7]==theme_crc32(g_files[1]+i,28));
        unsigned pg=r[5]&255;
        if(pg>=216 && pg<=221){
            seen|=1u<<(pg-216);
            if(pg==221)assert(r[3]==150 && r[4]==600 && r[5]==(221|(15u<<8)));
            if(pg==219)assert(r[2]==0 && r[3]==0 && r[4]==800000 && r[6]==430000);
            if(pg==218)assert(r[2]==2 && r[3]==50 && r[4]==52 && r[6]==65537);
            if(pg>=217 && pg<=219)assert((r[5]>>16)==263);
            printf("%u,%d,%d,%d,%u,%u,%u,%u,%u,%u,%d,%u\n",r[1],(int)r[2],(int)r[3],(int)r[4],pg,(r[5]>>8)&255,(r[5]>>16)&255,(r[5]>>24)&15,r[5]>>28,r[6]&255,(int)(int8_t)(r[6]>>8),r[6]>>16);
        }
    }
    assert(seen==63);
    return 0;
}
