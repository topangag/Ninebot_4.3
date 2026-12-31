#include "boot_timeline.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    assert(boot_next(499,0,-1,55,20)==0 && boot_next(500,0,-1,55,20)==-2);
    assert(boot_next(990,10,1,55,20)==-1 && boot_next(990,30,1,55,20)==2);
    assert(boot_next(4110,90,30,55,20)==-2);
    assert(boot_next(2910,5,54,55,20)==-1 && boot_next(2910,54,54,55,20)==-2);
    assert(boot_next(0,0,-1,0,0)==-2);
    const unsigned rates[]={15,20,24,30};
    for(int r=0;r<4;r++) for(int count=1;count<=60;count++){
        int shown=-1;unsigned last=0,ms=0;
        for(;ms<6000;ms+=10){
            int frame=boot_next(ms,ms-last,shown,count,rates[r]);
            if(frame==-2)break;
            if(frame>=0){assert(frame==shown+1);shown=frame;last=ms;}
        }
        assert(shown==count-1 && ms<6000);
        if(count==55 && rates[r]==20) assert(ms>=2910 && ms<=2930);
    }
    puts("PASS 240 boot schedules, 55@20, slow first frame, last frame hold and bounded stall");
}