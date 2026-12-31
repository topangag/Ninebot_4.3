#include <stdint.h>
#include <assert.h>
#include <stdio.h>
typedef struct {int x;} lv_obj_t;
static lv_obj_t objects[12], *slots[1], *panel;
static int count,wake_refresh;
static struct {lv_obj_t *carwithin_img;} g_ui;
static struct {unsigned opt[1];} profile;
#define OPT_ANIM_FAST 0
#define make_box(...) (&objects[count++])
#define n3_lv_set_bg_color(...) ((void)0)
static void place(lv_obj_t *o,int x,int y){assert(o);o->x=x;}
#include "cp_wait.h"
int main(void){
    wait_page(1,0);assert(!count);
    slots[0]=objects;
    for(int i=0;i<4;i++){
        wait_page(1,3 + i * 600);assert(count==2 && cp_status->x>=190 && cp_status->x<=285);
        wait_page(0,4);assert(cp_status->x==500 && cp_halo->x==500 && cp_light==-1);
    }
}
