#define main original_router_suite
#include "os32_test.c"
#undef main
int main(void){
    reset_all();open_page(4);
    for(int j=0;j<3;j++)press(1);
    press(2);assert(cat==4 && depth==1);
    for(int j=0;j<6;j++)press(1);
    assert(items[cat_start[cat]+cursor]==ITEM_MEM_PROBE);
    assert(!mrp_mode);
    input(2,1);assert(!mrp_mode);
    press(2);assert(mrp_mode && pending_vcu_cmd==-1);
    press(2);assert(!mrp_mode);
    press(2);reset_all();assert(!mrp_mode);
    puts("PASS V132 Settings route, stationary toggle, no VCU command, reset OFF");
    return 0;
}
