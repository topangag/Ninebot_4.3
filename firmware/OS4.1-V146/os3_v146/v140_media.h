#pragma once
#if V140_PACE
/* GUI only. Keep a single completed READY frame, never touch the producer.
 * Ignore busy callbacks caused by our own hold when judging recovery. */
static struct {
    uint32_t window, last, busy;
    uint8_t tier, hot, calm, pressure;
} media;
static void media_reset(uint32_t now){
    media=(__typeof__(media)){.window=now,.tier=4};
}
static int media_due(uint32_t now){
    return media.tier==4 || now-media.last>=1000u/FPS_TIERS[media.tier];
}
static void media_complete(uint32_t now,uint32_t busy,int synced){
    unsigned dt=now-media.last;
    if(dt>1000u) media_reset(now);
    else if(!synced || (busy-media.busy>1u && dt>1000u/FPS_TIERS[media.tier]+10u))
        media.pressure=1;
    media.last=now;
    media.busy=busy;
    if(now-media.window<500u) return;
    media.window=now;
    if(media.pressure){
        media.calm=media.pressure=0;
        if(++media.hot>=3){
            media.hot=0;
            if(media.tier) --media.tier;
        }
    }else{
        media.hot=0;
        if(++media.calm>=8){
            media.calm=0;
            if(media.tier<4) ++media.tier;
        }
    }
}
#endif
