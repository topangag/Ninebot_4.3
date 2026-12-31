#include <stdint.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "theme_crc.h"
#include "motion_clock.h"
static uint8_t data[2097152],buf[4112];
static unsigned cursor,reads,stop;
static struct { int stage_fd; uint8_t *pkt_buf; unsigned stage_written,stage_total,stage_run_crc; } g_tnet;
static int n3_posix_read(int fd,void *dst,unsigned n){
    assert(fd==7 && n<=4096 && ++reads<=8);
    if(cursor>=stop)return 0;
    if(n>stop-cursor)n=stop-cursor;
    memcpy(dst,data+cursor,n);cursor+=n;return n;
}
#include "theme_verify.h"
static int verify(unsigned size,unsigned limit){
    cursor=0;stop=limit;
    g_tnet.stage_fd=7;g_tnet.stage_written=0;g_tnet.pkt_buf=buf;
    g_tnet.stage_total=size;g_tnet.stage_run_crc=~0u;
    int r,passes=0;
    do{
        reads=0;r=theme_verify_slice();++passes;
        for(int j=0;j<16;j++)assert(buf[j]==0x51);
    }while(!r);
    return r<0?-1:passes;
}
int main(void){
    memset(buf,0x51,16);
    for(unsigned i=0;i<sizeof(data);i++)data[i]=(uint8_t)(i*7u);
    unsigned expected=theme_crc32(data,sizeof(data));
    assert(verify(sizeof(data),sizeof(data))==64 && ~g_tnet.stage_run_crc==expected);
    data[70123]^=1;
    assert(verify(sizeof(data),sizeof(data))==64 && ~g_tnet.stage_run_crc!=expected);
    assert(verify(65537,65537)==3 && verify(65537,65536)<0);
    for(unsigned i=0;i<320;i++)assert(idle_cap(i)>=1 && idle_cap(i)<=12 && (i>=301 || idle_cap(i)+i<=301));
    puts("PASS commit header, 2MiB/64 slices, CRC mismatch, truncation, poll deadline");
}
