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

    /* Total 18 frames (576 B): 4 frames (128 B) in os32.old, 14 frames (448 B) in os32.log */
    assert(size[0]==DIAG_LIMIT && size[1]==448 && !bulk_buf && !queued);
    uint8_t raw[576];unsigned total;
    assert(diag_read(0,DIAG_LIMIT-128,raw,&total)==128);
    assert(diag_read(1,0,raw+128,&total)==448);
    for(int i=0;i<18;i++){
        unsigned r[8];memcpy(r,raw+i*32,32);
        assert(r[0]==0x32474f4cu && r[1]==5432 && r[7]==theme_crc32(raw+i*32,28));
        if(i && i<10){
            unsigned k=(unsigned)(i-1)*4u;
            assert(r[5]==(189u+(unsigned)i+(138u<<8)) && r[2]==md[k] && r[3]==md[k+1] && r[4]==md[k+2] && r[6]==md[k+3]);
        }
    }
    unsigned p200[8], p211[8];
    memcpy(p200, raw + 10*32, 32);
    memcpy(p211, raw + 17*32, 32);
    assert((p200[5] & 0xFFFFu) == (200u | (138u << 8)));
    assert((p211[5] & 0xFFFFu) == (211u | (138u << 8)));
    if(argc==2){FILE *f=fopen(argv[1],"wb");assert(f&&fwrite(raw,1,576,f)==576);fclose(f);}
    puts("PASS V138 18 LOG2 frames (202+190..198+200+AMM+211, tag 138), CRC and rotation");
    return 0;
}
