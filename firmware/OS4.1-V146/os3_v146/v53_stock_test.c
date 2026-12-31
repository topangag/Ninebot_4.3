#include <assert.h>
#include <stdio.h>
#define GE2D_HOST_TEST 1
#include "ge2d_accel.h"
#include "intro_policy.h"
#include "theme_index.h"
#define PFX ""
static const char *aos_pfx(const char *rel){return rel;}
static char *put_str(char *p,const char *s){while(*s)*p++=*s++;return p;}
static char *put_uint(char *p,unsigned v){char t[10];int n=0;do{t[n++]=(char)('0'+(v%10u));v/=10u;}while(v&&n<10);while(n>0)*p++=t[--n];return p;}
#include "live_sprites.h"
int main(void){
    for(unsigned i=0;i<sizeof(v_runs)/sizeof(*v_runs);i++){
        for(unsigned j=0;j<v_runs[i].count;j++) puts(v_path(v_runs[i].start+j));
    }
    for(unsigned i=16;i<=2097152-48;i+=16){
        unsigned p=theme_index_pack(i,16,2097152,0);
        assert(theme_index_off(p)==i && theme_index_bytes(p)==16);
    }
    assert(!theme_index_pack(3,12,200,0) && !theme_index_pack(2097152,1,2097152,1));
    assert(!theme_index_bytes(theme_index_pack(48,32768,200000,0)));
    assert(!theme_index_bytes(theme_index_pack(48,16385,200000,1)));
    assert(theme_index_bytes(theme_index_pack(48,28672,200000,0))==28672);
    assert(!theme_index_bytes(theme_index_pack(48,32,111,0)));
    static volatile uint32_t dev[18];
    /* GCC 4.9.2 -O2 misfolds consecutive inlined volatile probes. */
    unsigned (*volatile probe_device)(const volatile uint8_t *)=ge_device_mask;
    assert(!probe_device((const volatile uint8_t*)dev));
    dev[0]=0x6567;
    assert(probe_device((const volatile uint8_t*)dev)==64);
    dev[16]=1; dev[17]=1;
    assert(probe_device((const volatile uint8_t*)dev)==112);
    AsukaGeData g={0};
    g.ready_list.prev=g.ready_list.next=&g.ready_list;
    g.client_list.prev=g.client_list.next=&g.client_list;
    g.lock=&g;g.wait_event=&g.ready_list;g.ge_mode=1;
    g.cmd_phys=0x406ff880;g.base_phys=0x406ff850;g.dither_phys=0x40700080;
    g.total_size=g.empty_size=1920;
    assert(!ge_queue_observe(0) && ge_queue_observe(&g)==1);
    g.hw_running=1;assert(ge_queue_observe(&g)==3);g.hw_running=0;
    g.cur_batch=(void*)&g;assert(ge_queue_observe(&g)==3);g.cur_batch=0;
    g.ready_list.prev=0;assert(ge_queue_observe(&g)==5);g.ready_list.prev=&g.ready_list;
    g.empty_size=1888;assert(ge_queue_observe(&g)==9);g.empty_size=1920;
    g.client_list.next=0;assert(ge_queue_observe(&g)==17);g.client_list.next=&g.client_list;
    g.lock=0;assert(ge_queue_observe(&g)==33);
    assert(!boot_ride_edge(0,3,0,0,0,0,0));
    assert(boot_ride_edge(3,1,0,0,0,0,0));
    assert(!boot_ride_edge(3,1,0,0,0,0,1));
    assert(!boot_ride_edge(1,1,0,0,0,0,0));
    assert(boot_ride_edge(4,1,1,0,0,0,0));
    assert(boot_ride_edge(2,1,0,0,1,0,0));
    assert(!asuka_ge2d_stage3_ready());
    puts("PASS stock idle, irq in progress, queue, active client, missing lock, ride edges");
}
