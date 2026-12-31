#include <assert.h>
#define V140_PACE 1
#include "fps_governor.h"
#include "v140_media.h"
int main(void) {
    media_reset(0);
    for(unsigned i=1;i<=30;i++) media_complete(i*50,i*3,1);
    assert(media.tier==3 && !media_due(1510) && media_due(1522));
    for(unsigned t=1525;t<=5500;t+=25) media_complete(t,90,1);
    assert(media.tier==4);
    media_complete(7300,400,1);
    assert(!media.pressure && media.tier==4);
    media.last=0xfffffff8u; media.tier=0;
    assert(!media_due(3) && media_due(70));
    fps_gov_tick(500,3,1,0,0);
    assert(fps_gov_effective(60,0)==30);
    for(unsigned i=2;i<=9;i++) fps_gov_tick(i*500,3,0,1,0);
    assert(fps_gov_effective(60,0)==45 && fps_gov_effective(24,0)==24);
    return 0;
}
