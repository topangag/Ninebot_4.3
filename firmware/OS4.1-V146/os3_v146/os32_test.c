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
#include "diagnostics.h"
static void press(int k){input(k,0);}
int main(void){
    reset_all();open_page(4);press(2);
    assert(cat==2&&rows()==4);
    press(1);press(1);press(2);
    assert(effects==1&&cursor==2&&pending_vcu_cmd==-1);
    press(9);press(1);press(2);press(2);assert(option_id==12);
    assert(rows()==6 && cursor==0);
    for(int i=1;i<=6;i++){cursor=i-1;press(2);assert(profile.opt[2]==i);press(2);assert(cursor==i-1);}
    for(int i=0;i<18;i++){next_wallpaper();assert(profile.opt[2]==1+i%6);}
    press(9);press(9);press(1);press(1);press(2);cursor=5;
    input(2,1);assert(depth==1);press(2);assert(depth==7);press(9);assert(cursor==5&&depth==1);
    for(int i=0;i<OS2_ITEMS;i++)for(int j=i+1;j<OS2_ITEMS;j++)assert(items[i]!=items[j]);
    open_page(4);cursor=2;press(2);assert(rows()==4 && cat==3 && !radar_ui_enabled());
    /* Enable Radar UI toggle (item 33 at index 2) -> reveals Radar options (16,17 in cat 3; 20 in cat 4) */
    cursor=2;
    press(2);assert(depth==1 && cursor==2 && radar_ui_enabled() && rows()==6 && cat_vis_count(4)==9);
    press(2);assert(depth==1 && cursor==2 && !radar_ui_enabled() && rows()==4 && cat_vis_count(4)==8);
    for(int i=0;i<OS2_ITEMS;i++){
        int n=items[i];
        if(item_limits[n]!=2 || n==ITEM_GE2D)continue;
        option_set(ITEM_RADAR_UI,1);
        for(cat=4;cat>0 && cat_start[cat]>i;cat--){}
        cursor=i-cat_start[cat];
        int v=option_get(n), row=cursor;
        input(2,1);assert(depth==1 && option_get(n)==v);
        press(2);
        if(n==16){assert(depth==OPTION_PICKER && option_id==16);press(9);continue;}
        assert(depth==1 && cursor==row && option_get(n)==!v);
        press(2);assert(depth==1 && cursor==row && option_get(n)==v && pending_vcu_cmd==-1);
    }
    cat=3;option_set(ITEM_RADAR_UI,0);
    /* GE2D picker is at index 3 (last visible item when Radar UI hidden); V126 defaults ON */
    cursor=0;press(0);assert(cursor==3 && ge_requested==1);
    press(2);assert(depth==OPTION_PICKER && option_id==ITEM_GE2D && rows()==2 && cursor==1);
    press(0);input(2,1);assert(ge_requested==1);press(9);assert(ge_requested==1 && cursor==3);
    press(2);press(0);press(2);assert(!ge_requested && depth==1 && cursor==3 && pending_vcu_cmd==-1);
    press(2);assert(cursor==0);press(1);press(2);assert(ge_requested==1);
    option_set(ITEM_GE2D,0);reset_all();assert(ge_requested==1);
    puts("PASS V126 GE2D default-ON picker, motion lock, cancel, disable, enable, reset");
    for(int i=0;i<9;i++){open_page(4);cursor=4;press(2);cursor=i;press(2);assert(pending_vcu_cmd==i);}
    for(int i=1;i<=70000;i++){
        diag_write(i*30000u,120,73,-234,2,0x21,60,-1);
        assert(size[0]+size[1]<=2097152);
    }
    assert(size[0]==1048576&&size[1]==(70000-65536)*32);
    unsigned n=0,all=0,record[512];
    for(unsigned f=0;f<2;f++)for(unsigned off=0;off<(unsigned)size[f];off+=2048){
        int bytes=diag_read(f,off,(uint8_t*)record,&n);
        assert(n==(unsigned)size[f]&&bytes>0&&bytes<=2048);
        for(int j=0;j<bytes/4;j+=8){
            assert(record[j]==0x32474f4c&&record[j+1]==(32769+all)*30000u);
            assert(theme_crc32((const uint8_t*)(record+j),28)==record[j+7]);all++;
        }
    }
    assert(all==70000-32768);
    assert(diag_read(2,0,(uint8_t*)record,&n)<0&&diag_read(0,3,(uint8_t*)record,&n)<0);
    partial=1;diag_write(2100030000,0,0,0,0,0,0,0);assert(size[1]%32==7);
    partial=0;diag_write(2100060000,0,0,0,0,0,0,0);assert(size[1]%32==0);
    bad=1;diag_write(2100090000,0,0,0,0,0,0,0);assert(diag_errors==2);
    puts("PASS menu routing, movement lock, TCS isolation, slots A/B/C, vehicle IDs, 70000 records, two rotations, CRC, short writes, IO errors");
}
