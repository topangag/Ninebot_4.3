#include <assert.h>
#include <stdio.h>
#define main previous_suite
#include "v73_home_anim_test.c"
#undef main
int main(void){
    unsigned rates[]={12,16,20,24,30,60};
    for(unsigned r=0;r<6;r++){
        lv_obj_t bg={0};
        home_rate=rates[r];
        assert(asuka_home_ge_prepare_wallpaper(&bg,"ring.jpg"));
        unsigned start=g_hge_stats.frames;
        for(unsigned dt=0;dt<10000;dt++){
            unsigned now=0xfffff800u+dt;
            assert(asuka_home_ge_compose_bg(&bg,now,942+(dt%77),199,0));
        }
        unsigned count=g_hge_stats.frames-start;
        printf("rate=%u count=%u\n",home_rate,count);
        assert(count==10*home_rate);
        unsigned before=g_hge_stats.frames;
        assert(asuka_home_ge_compose_bg(&bg,22000,1080,255,0));
        assert(asuka_home_ge_compose_bg(&bg,22001,1060,255,0));
        assert(g_hge_stats.frames==before+1);
        assert(!asuka_home_ge_compose_bg(&bg,22002,1060,255,1));
        assert(mock_bg_src==&g_hge_wp_dsc && !g_hge_stats.anim_live);
        asuka_home_ge_release_obj(&bg);
        assert(mock_alloc_cnt==mock_free_cnt);
    }
    assert(home_delay(16,7)==9 && home_delay(16,25)==1);
}
