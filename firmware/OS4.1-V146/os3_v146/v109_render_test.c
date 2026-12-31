#define main old_main
#include "v73_home_anim_test.c"
#undef main
#include "motion_clock.h"
static MotionClock ui_clock,morph_clock;
static int ring_anim_active,ring_bar_active=1,hud_live=1,g_key_this_tick,critical_hot,g_toast_active,g_ota_visible,ring_sub,ring_menu_open,ring_menu_cursor=4,ring_dx,ring_mus_sh,morph_render;
static struct { int trip_cards,meta_cards; } g_os39_feat={1,1};
static struct { int opt[1]; } profile;
#define OPT_ANIM_FAST 0
#define ring_cache_reset() ((void)0)
#define os39_meta_nav_visible() 0
#define os39_meta_music_visible() 0
#define nav_slot_of(x) 0
#include "hud_motion.h"
int main(void){
 for(int a=942;a<=1106;a++)for(int b=942;b<=1106;b++){
   int match=a==b || (a<1024 && b<1024 &&
      ((480*a/1024)&~1)==((480*b/1024)&~1) &&
      ((272*a/1024)&~1)==((272*b/1024)&~1));
   assert(match==hge_same_geometry(a,b));
 }
 lv_obj_t bg={0};
 assert(asuka_home_ge_prepare_wallpaper(&bg,"L:/ring.jpg"));
 assert(asuka_home_ge_compose_bg(&bg,1000,944,199,0));
 int n=mock_submit_cnt, inv=mock_invalidates;
 assert(asuka_home_ge_compose_bg(&bg,1040,943,199,0));
 assert(mock_submit_cnt==n && inv==mock_invalidates);
 assert(asuka_home_ge_compose_bg(&bg,1080,943,200,0));
 assert(mock_submit_cnt==n+2 && inv+1==mock_invalidates);
 assert(!asuka_home_ge_compose_bg(&bg,1120,943,200,1));
 assert(!g_hge_stats.anim_live);
 asuka_home_ge_release_obj(&bg);
 for(unsigned mode=0;mode<3;mode++){
  profile.opt[0]=mode;ring_anim_reset();ring_menu_open=0;
  unsigned t=0xfffffff0u;
  ring_anim_tick(t-600);ring_anim_tick(t-1);
  ring_menu_open=g_key_this_tick=1;ring_anim_tick(t);motion_commit(&ui_clock,t,1);
  g_key_this_tick=0;
  int p=g_ha.sb_p;assert(p>0);
  for(unsigned j=1;j<=16;j++){ring_anim_tick(t+j);assert(g_ha.sb_p==p);}
  ring_menu_open=0;ring_anim_tick(t+16);assert(!g_ha.sb_target);
  ring_menu_open=1;ring_anim_tick(t+17);motion_commit(&ui_clock,t+17,0);
  critical_hot=1;ring_anim_tick(t+25);critical_hot=0;
  g_ota_visible=1;ring_anim_tick(t+26);assert(!ring_anim_active);g_ota_visible=0;
  ring_menu_open=0;g_key_this_tick=1;ring_anim_tick(t+27);g_key_this_tick=0;
  for(unsigned j=28;j<=900;j++){ring_anim_tick(t+j);if(!motion_wait(&ui_clock,t+j))motion_commit(&ui_clock,t+j,0);}
  assert(g_ha.sb_w==34 && g_ha.sb_p==0 && !ring_anim_active);
 }
 puts("PASS V108: 27225 geometry pairs, blend, preemption, reversal, wrap, 3 speeds");
}


