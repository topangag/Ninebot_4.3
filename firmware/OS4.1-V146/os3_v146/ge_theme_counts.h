#pragma once
typedef struct {
    unsigned pressure,full,roi,recovered,skips,faults,low_cma,max_bytes;
    unsigned reason,err,peak_ms,diff;
} ThemeStats;
#ifdef ASUKA_RT_HEAP
#define v66_p ((ThemeStats *)g_rt[RT_v66_st])
#define roi_stats_p ((ThemeStats *)g_rt[RT_roi_st])
#define v66 (*v66_p)
#define roi_stats (*roi_stats_p)
#else
static ThemeStats v66,roi_stats;
#endif
static unsigned roi_used;
