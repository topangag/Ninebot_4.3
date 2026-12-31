#include <stdint.h>
#include <stdio.h>
#include <assert.h>
typedef struct { int style[10]; } lv_obj_t;
typedef struct { lv_obj_t *img; int16_t id,x,y,opa; } HudSlot;
enum {LV_STYLE_WIDTH=1, LV_STYLE_HEIGHT=2, LV_STYLE_X=8, LV_STYLE_Y=9, LV_PART_MAIN=0, TRIP_BUCKET_COUNT=16};
static unsigned writes;
static void aos_thunk_style_prop(lv_obj_t *o,unsigned p,int v,unsigned sel){
    assert(o && !sel && p<10); o->style[p]=v; ++writes;
}
#include "hud_render.h"
int main(void){
    static HudRender state;
    static lv_obj_t objects[512];
    render=&state;
    hud_position(NULL,5,4);
    hud_position(objects,0,0);
    hud_size(objects,10,10);
    assert(writes==4);
    hud_position(objects,0,0);
    hud_size(objects,10,10);
    assert(writes==4);
    hud_position(objects,-12,0);
    hud_size(objects,10,12);
    assert(writes==6);
    for(unsigned i=0;i<100000;i++){
        lv_obj_t *o=objects+((i*151)%512);
        int x=(i%599)-80,y=(i%331)-30,w=i%480+1,h=i%272+1;
        hud_position(o,x,y);hud_size(o,w,h);
        assert(o->style[8]==x && o->style[9]==y && o->style[1]==w && o->style[2]==h);
        unsigned n=writes;
        hud_position(o,x,y);hud_size(o,w,h);assert(n==writes);
    }
    HudSlot a={.img=objects,.x=500,.y=0};
    hud_slot_move(&a,-5,39);hud_slot_move(&a,500,0);
    assert(objects->style[8]==500 && objects->style[9]==0);
    puts("PASS geometry cache, independent axes, collisions, hidden slots");
}
