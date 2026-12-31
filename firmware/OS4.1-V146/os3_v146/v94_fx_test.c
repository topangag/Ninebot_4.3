/* Replay actual packed sprites through the existing GE register model. */
#define main foundation
#include "v68_ge_foundation_test.c"
#undef main
#include "theme_crc.h"
#define FX_TEST
#define ASUKA_ROMFS_FILE "build/asuka-os3-v113/asuka_os26.rfs"
#define N3_O_RDONLY 0
static FILE *file;
static int low,freed,corrupt;
static int pp_info(int ignored,uint32_t *q){q[2]=q[3]=low?0:1048576;return 1;}
static uint8_t pool[300000];
static unsigned allocated,capacity;
static uintptr_t test_alloc(unsigned n){
    assert(allocated==freed && n+32<sizeof pool);
    allocated++;capacity=n;
    memset(pool+n,0xA5,32);
    return (uintptr_t)pool;
}
static void test_free(uintptr_t ptr){
    assert(ptr==(uintptr_t)pool && freed+1==allocated);
    for(int i=0;i<32;i++)assert(pool[capacity+i]==0xA5);
    ++freed;
}
#define PP_MALLOC(n) test_alloc(n)
#define PP_FREE(p) test_free(p)
static int n3_posix_open(const char *p,int f,int m){file=fopen(p,"rb");return file?1:-1;}
static int n3_posix_lseek(int fd,int off,int w){return fseek(file,off,w)?-1:off;}
static int n3_posix_read(int fd,void *p,int n){int got=fread(p,1,n,file);if(corrupt)((char*)p)[0]^=1;return got;}
#define n3_posix_close(fd) fclose(file)
typedef struct {int x,y;const void *src;} lv_obj_t;
typedef struct {unsigned fmt;uint16_t w,h,stride,pad;unsigned size;const void *p,*extra;} LvImgDsc;
static void place(lv_obj_t *o,int x,int y){o->x=x;o->y=y;}
#define lv_image_set_src(o,s) ((o)->src=(s))
#define lv_image_get_src(o) ((o)->src)
#define lv_image_cache_drop(p) ((void)0)
#define lv_obj_invalidate(o) ((void)0)
#define DE_CLOSED 0
static unsigned fx_ok[6],fx_err,fx_skip,g_was_proj,g_ota_visible,critical_hot;
#define de_state() 0
static struct {void *cover_rgb565;} g_meta;
#include "fx.h"
int main(void){
    AsukaGeData ge={0};
    int lock=0;
    ge.lock=ge.wait_event=&lock;ge.ge_mode=1;ge.empty_size=ge.total_size=1920;
    ge.cmd_phys=0x40410000;ge.base_phys=0x40420000;ge.dither_phys=0x40430000;
    sim_ge_ptr=&ge;sim_hi_mask=(uintptr_t)pool&~(uintptr_t)0xffffffffu;
    g_ge2d.stage1.stage1_ready=g_ge2d.hw_ready=1;
    g_ge2d.stage1.dither_phys=ge.dither_phys;
    g_ge2d.stage1.ge_ptr=(uint32_t)(uintptr_t)&ge;
    g_ge2d.stage2.roi_passed=g_ge2d.stage2.blend_passed=g_ge2d.stage2.scale_passed=1;
    g_ge2d.stage2.passed=g_ge2d.stage2.psram_probe_status=1;
    lv_obj_t o[FX_COUNT]={0};
    for(int i=0;i<FX_COUNT;i++)fx_obj[i]=&o[i];
    ge_requested=0; assert(!fx_draw(COVER,0,0,0,0)&&!fx);
    ge_requested=1;low=1;assert(!fx_draw(COVER,0,0,0,0)&&!fx);low=0;
    corrupt=1;assert(!fx_draw(COVER,0,0,0,0)&&!fx&&fx_err==32);corrupt=fx_err=0;
    g_was_proj=1;assert(!fx_draw(QUICK,0,0,0,0)&&!fx);g_was_proj=0;
    g_ota_visible=1;assert(!fx_draw(EQ,0,0,0,0)&&!fx);g_ota_visible=0;
    unsigned count[]={8,45,4,1,7,6,1};
    for(int i=0;i<FX_COUNT;i++)for(unsigned f=0;f<count[i];f++){
        int ok=fx_draw(i,f,1,2,i==QUICK?0x123456:0);
        if(!ok)fprintf(stderr,"id=%d err=%u\n",i,fx_err);
        assert(ok&&o[i].src&&o[i].x==1);
        LvImgDsc *d=&fx->slot[i].d;
        unsigned off[]={4*(8-f),14976+4*(44-f),58496+1344*f,0,1152*f,8064+5472*f,0};
        unsigned pitch[]={288,640,96,0,96,152,0};
        for(int y=0;y<d->h;y++){
            const unsigned char *row=(const unsigned char*)d->p+(i==QUICK?64:0)+y*d->stride;
            if(pitch[i])assert(!memcmp(row,fx->data+off[i]+y*pitch[i],d->stride));
            else for(int x=0;x<d->stride;x++)assert(!row[x]);
        }
    }
    uint16_t live[51*51]={0};live[2600]=0xf800;g_meta.cover_rgb565=live;
    assert(fx_draw(COVER,7,0,0,1)&&((FxMusic*)fx->data)->cover[50*64+57]==0xffff0000);
    /* Frame/content dedup checks: vertical-only cover move, static quick bar, quick accent-only update, sliding EQ */
    unsigned blits_before=g_ge2d.blit_ok, cov_before=fx_ok[COVER], quick_before=fx_ok[QUICK], eq_before=fx_ok[EQ];
    assert(fx_draw(COVER,7,0,12,1) && o[COVER].y==12 && g_ge2d.blit_ok==blits_before && fx_ok[COVER]==cov_before);
    assert(fx_draw(EQ,3,156,86,0));
    eq_before=fx_ok[EQ];blits_before=g_ge2d.blit_ok;
    assert(fx_draw(EQ,3,156,86,0) && o[EQ].x==156 && o[EQ].y==86 && g_ge2d.blit_ok==blits_before && fx_ok[EQ]==eq_before);
    /* Switching back to default cover (color 0) must re-blit from atlas */
    assert(fx_draw(COVER,7,0,12,0) && g_ge2d.blit_ok==blits_before+1 && fx_ok[COVER]==cov_before+1);
    assert(fx_draw(QUICK,5,8,99,0x123456) && !o[EQ].src && !o[COVER].src);
    quick_before=fx_ok[QUICK];blits_before=g_ge2d.blit_ok;
    assert(fx_draw(QUICK,5,8,99,0x123456) && o[QUICK].y==99 && g_ge2d.blit_ok==blits_before && fx_ok[QUICK]==quick_before);
    assert(fx_draw(QUICK,5,8,100,0x654321) && ((FxMenu*)fx->data)->plate[2]==0xff654321u && g_ge2d.blit_ok==blits_before && fx_ok[QUICK]==quick_before);
    assert(fx_draw(WAVE,0,10,49,0) && fx_draw(SPEED_BARS,0,10,52,0) && !o[QUICK].src);
    assert(!fx_ok[WAVE]);
    fx_bar_left=4;fx_bar_start=sim_now_ms;
    assert(fx_bar(((FxTrip*)fx->data)->bars,105,20,19,0xf032e892)==1);
    assert(((FxTrip*)fx->data)->bars[20*112+105]==0&&((FxTrip*)fx->data)->bars[21*112+105]==0xf032e892);
    assert(fx_bar(((FxTrip*)fx->data)->speed,0,0,22,0xffe6f6ff)==1);
    assert(!fx_bar(((FxTrip*)fx->data)->speed,7,0,22,0xffe6f6ff));
    /* Transient ASUKA_GE_ERR_BUSY in fx_bar must return -1 without poisoning fx_err */
    g_ge2d.sched_active_client=ASUKA_GE_CLIENT_CARPLAY;
    fx_bar_left=4;fx_bar_start=sim_now_ms;
    assert(fx_bar(((FxTrip*)fx->data)->bars,0,0,10,0xf032e892)==-1 && fx_err==0);
    g_ge2d.sched_active_client=ASUKA_GE_CLIENT_NONE;
    /* critical_hot blocks FX and hides slot */
    critical_hot=1;
    assert(!fx_draw(EQ,2,10,56,0) && o[EQ].x==500);
    critical_hot=0;
    for(int i=0;i<6;i++)assert(fx_ok[i]);
    printf("PASS six paths + dedup + busy/hot guards, pool=%u, copies=%u fills=%u\n",(unsigned)sizeof(FxPool),g_ge2d.blit_ok,g_ge2d.fill_ok);
    for(int i=0;i<100;i++){
        assert(fx_draw(COVER,1,0,0,0) && fx->scene==FX_MUSIC);
        assert(fx_draw(QUICK,2,0,0,1) && fx->scene==FX_MENU && !o[COVER].src);
        assert(fx_draw(WAVE,0,0,0,0) && fx->scene==FX_TRIP && !o[QUICK].src);
    }
    /* Scheduler preemption clears active FX client and invokes release callback */
    asuka_ge2d_sched_register_home_release(fx_release);
    g_ge2d.sched_active_client=ASUKA_GE_CLIENT_FX;
    asuka_ge2d_sched_preempt(ASUKA_GE_PREEMPT_CARPLAY);
    assert(g_ge2d.sched_active_client==ASUKA_GE_CLIENT_NONE && !fx && freed==allocated);
    for(int i=0;i<FX_COUNT;i++)assert(!o[i].src);
    /* Re-init after clean release works */
    assert(fx_draw(EQ,1,10,56,0) && fx && o[EQ].src);
    /* Timeout quarantine: detach, do NOT free, do NOT retry */
    sim_force_timeout=1;
    assert(!fx_draw(EQ,2,10,56,0)&&fx_err==ASUKA_GE_ERR_TIMEOUT);
    fx_release();assert(freed+1==allocated&&!fx_draw(EQ,2,10,56,0));
    puts("PASS timeout quarantine, detach and no retry");
}