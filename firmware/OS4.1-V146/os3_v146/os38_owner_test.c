#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
static uint32_t frames[3][65280],src[65280];
static int blocked;
#define ASUKA_OS3_HOST_TEST 1
#define OS38_WAIT() blocked
#define OS38_PIXELS(i) frames[i]
#define N3_NAVI_FRAME_BUF src
static struct {const void *data;} g_carwithin_dsc={frames[1]};
static int drops;
static void lv_image_cache_drop(const void *d){
    assert(d==&g_carwithin_dsc && g_carwithin_dsc.data==src); ++drops;
}
#include "de_dual_layer.h"
int main(void){
    g_de_dual.pp_ready=g_de_dual.direct_hooked=1;
    g_de_dual.pp_buf[0]=1; g_de_dual.pp_buf[1]=2;
    g_de_dual.pp_free_mask=3;
    de_set(DE_IDLE);
    memset(src,0x55,sizeof src);
    asuka_navi_video_cb(NULL,src,2);
    assert(de_state()==DE_IDLE && !cp_valid);
    asuka_navi_video_cb(NULL,src,sizeof src);
    assert(de_state()==DE_READY && g_de_dual.pp_front==1);
    de_set(DE_IDLE);
    asuka_navi_video_cb(NULL,src,sizeof src);
    assert(cp_stats.duplicate==1 && de_state()==DE_IDLE && g_de_dual.direct_seq==1);
    assert(!asuka_de_pp_snapshot(0x403270bc,480,272));
    memset(src,0x66,sizeof src);
    asuka_navi_video_cb(NULL,src,sizeof src);
    memset(src,0x77,sizeof src);
    asuka_navi_video_cb(NULL,src,sizeof src);
    assert(g_de_dual.direct_seq==2 && frames[2][0]==0x55555555 && frames[1][0]==0x66666666);
    de_set(DE_WRITING);
    asuka_de_dual_teardown();
    assert(de_retiring && g_de_dual.pp_ready && g_de_dual.pp_free_mask==3);
    de_set(DE_READY);
    de_sync_pending=1;blocked=1;
    assert(!asuka_de_retire() && g_de_dual.pp_ready);
    assert(!drops && g_carwithin_dsc.data==frames[1]);
    blocked=0;
    assert(asuka_de_retire() && !g_de_dual.pp_ready && !cp_valid && de_state()==DE_CLOSED);
    asuka_navi_video_cb(NULL,src,sizeof src);
    assert(!cp_valid && !g_de_dual.direct_seq);
    assert(drops==1 && g_carwithin_dsc.data==src);
    for(unsigned i=0;i<10000;i++) {
        de_set(DE_WRITING);assert(!asuka_de_retire());
        de_set(DE_IDLE);assert(asuka_de_retire());
    }
    puts("PASS OS38 duplicate, stale mailbox, pending frame pin, busy/late callback, VSYNC timeout, 10000 retire cycles");
    return 0;
}
