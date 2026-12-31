#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#define GLOW_RENDER_ONLY
#include "mios_glow.h"
int main(int argc,char **argv){
    uint16_t data[7682]={0};
    FILE *out=argc>1?fopen(argv[1],"wb"):NULL;
    if(argc>1)assert(out);
    for(unsigned i=0;i<24;i++){
        glow_render(data+1,i);
        assert(!data[0]&&!data[7681]);
        for(unsigned y=0;y<48;y++)
            for(unsigned x=0;x<80;x++)assert(data[1+y*160+x]==data[160+y*160-x]);
        if(out)assert(fwrite(data+1,2,7680,out)==7680);
    }
    if(out)fclose(out);
    return 0;
}
