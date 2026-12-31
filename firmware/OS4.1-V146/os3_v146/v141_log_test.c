#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "router.h"
#include "theme_crc.h"
#define N3_O_RDWR 2
#define N3_O_CREAT 4
#define N3_O_RDONLY 0
static uint8_t files[3][1048576];
static int size[3],pos,bad,partial;
static int idx(const char *p){return strstr(p,".rot")?2:!!strstr(p,".log");}
static int n3_posix_open(const char *path,int flags,int mode){
    (void)flags;(void)mode;pos=0;return (bad || (!size[idx(path)] && !(flags&N3_O_CREAT)))?-1:idx(path);
}
static int n3_posix_lseek(int fd,int off,int how){pos=how==2?size[fd]:off;return pos;}
static int n3_posix_write(int fd,const void *p,int n){
    if(partial)n=7;
    assert(pos>=0&&pos+n<=1048576);memcpy(files[fd]+pos,p,n);size[fd]=pos+n;return n;
}
static int n3_posix_read(int fd,void *p,int n){assert(pos+n<=size[fd]);memcpy(p,files[fd]+pos,n);return n;}
static int n3_posix_unlink(const char *p){assert(strstr(p,".rot"));size[2]=0;return 0;}
static int n3_posix_rename(const char *a,const char *b){
    int i=idx(a),j=idx(b);assert(size[i] && !size[j]);
    memcpy(files[j],files[i],size[i]);size[j]=size[i];size[i]=0;return 0;
}
static int n3_posix_close(int fd){(void)fd;return 0;}

#define MR_TEST 1
#define MR_SKIN  0x40462d60u
#define MR_ANIM  0x40429a20u
#define MR_TFTPL 0x40480920u
#define MR_UIBSS 0x403b0000u
#define MR_RELOC 0x40660000u
#define PP_MALLOC(n) 0
#define PP_FREE(p) ((void)0)
#define MR_STOCK(n) 0
#define MR_STOCK_FREE(a) ((void)0)
static unsigned g_ota_visible,g_offchg_active,g_was_proj;
static struct {unsigned cache_size_now,evict_cnt;}g_cgov={23600,123};
static int pp_info(int kind,uint32_t *q){
    q[0]=1500000;q[1]=600000;q[2]=900000-kind*100000;q[3]=300000;return 1;
}
#include "decoder_pool.h"
#include "diagnostics.h"

int main(int argc,char **argv){
    for(unsigned i=0;i<MR_COUNT;i++)md[i]=i+1;
    md[LAST_REASON]=LOW;md[LAST_N]=4096;md[HEAP_PEAK]=131072;
    md[RELEASE_BYTES]=0xfedcba98u;md[TRIM_BYTES]=0x89abcdefu;
    md[TFTPL_OK]=17u;md[UIBSS_OK]=23u;md[RELOC_OK]=31u;
    g_ext_inited=0x1Fu;mr_reloc_cleared=1u;
    diag_now=5432;size[1]=DIAG_LIMIT-128;
    mr_bad=(uint16_t)((5u<<13)|4u);
    diag_emit(245760,0,262144,dp8(202u,0x7Fu,mr_bad&255u,mr_bad>>8),0xfedcba98u);
    mr_snapshot(0x0501047Fu);
    /* V138 page 200: scene & reclaim telemetry */
    diag_emit(48000u, 172000u, dp8(0u, 3u, 1u, 0u), dp8(200u, 138u, 0x70u, 0x24u), dp16(5u, 12u));
    /* AMM pages (tag 138) */
    diag_emit(261120,94880,47072,dp8(199,138,6,0),261120);
    diag_emit(7,3,2,dp8(201,138,12,239),4);
    diag_emit(261120,0,1,dp8(203,138,234,0),5);
    diag_emit(210000,261120,8192,dp8(204,138,37,45),512);
    diag_emit(311111,522240,9012,dp8(206,138,42,17),3);
    diag_emit(0,0,9,dp8(207,138,55,1),1);
    /* V138 page 211: menu transition latency & display integrity */
    diag_emit(dp16(7u, 18u), dp16(20u, 32u), dp16(1u, 0u), dp8(211u, 138u, 0x48u, 0x10u), dp16(0u, 0u));

    diag_emit(15,3,7,dp8(187,141,2,1),4);
    assert(size[0]==DIAG_LIMIT && size[1]==480 && !bulk_buf && !queued);
    unsigned r[8],total;
    assert(diag_read(1,448,(uint8_t*)r,&total)==32);
    assert(r[0]==0x32474f4cu && r[7]==theme_crc32((const uint8_t*)r,28));
    assert(r[5]==(187u|(141u<<8)|(2u<<16)|(1u<<24)));
    assert(r[2]==15 && r[3]==3 && r[4]==7 && r[6]==4);
    diag_emit(2,47,31,dp8(188,141,1,0),3);
    assert(size[1]==512 && diag_read(1,480,(uint8_t*)r,&total)==32);
    assert(r[5]==(188u|(141u<<8)|(1u<<16)) && r[7]==theme_crc32((const uint8_t*)r,28));
    assert(r[2]==2 && r[3]==47 && r[4]==31 && r[6]==3);
    return 0;
}

