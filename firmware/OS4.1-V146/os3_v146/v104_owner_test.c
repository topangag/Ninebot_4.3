#define main previous_main
#include "v73_home_anim_test.c"
#undef main
int main(void){
    lv_obj_t ring={0},theme={0};
    other_bg=&theme;
    fragment_on_alloc=1;
    uintptr_t raw=0;
    assert(!asuka_hge_alloc_frame(&raw,256*1024) && !raw);
    assert(mock_alloc_cnt==1 && mock_free_cnt==1);
    fragment_on_alloc=0;
    mock_cma_contig=0;
    asuka_hge_sample_cma();
    mock_cma_contig=540u*1024u;
    asuka_hge_sample_cma();
    assert(g_hge_stats.cma_low_kb==0);
    for(int i=0;i<1000;i++){
        assert(asuka_home_ge_prepare_wallpaper(&theme,"U:bg/base.jpg"));
        assert(other_src==&g_hge_wp_dsc && g_hge_wp_dsc.data);
        asuka_home_ge_release_obj(&ring);
        assert(!other_src && !mock_bg_src && mock_alloc_cnt==mock_free_cnt);
        assert(asuka_home_ge_prepare_wallpaper(&ring,"ring.jpg"));
        assert(asuka_home_ge_compose_bg(&ring,1000,1106,255,0));
        reject_change=1;
        asuka_home_ge_release_obj(&ring);
        assert(mock_bg_src==&g_hge_anim_dsc && g_hge_anim_dsc.data && g_hge_wp_dsc.data);
        reject_change=0;
        asuka_home_ge_release_obj(&theme);
        assert(!mock_bg_src && mock_alloc_cnt==mock_free_cnt);
    }
    printf("PASS 1000 cross-owner releases, detach failures, %d balanced frees",mock_free_cnt);
}
