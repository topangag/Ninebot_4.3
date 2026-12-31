/* Three separated taps per column. V3: full 60 FPS home wallpaper & ring animation cadence. */
static unsigned wallpaper_limit;
static uint32_t home_rate=60;
static uint32_t decode_rate_card(const volatile uint16_t *fb) {
    uint32_t word=0;
    for (unsigned i=0; i<32; i++) {
        unsigned bit=0;
        for (unsigned y=200; y<=248; y+=24) {
            unsigned g=(fb[y*480+i*15+7]>>5)&63u;
            if (g>16 && g<42) return 0;
            if (y!=200 && bit!=(g>=42)) return 0;
            bit=(g>=42);
        }
        word=(word<<1)|bit;
        if (i==15 && word!=0x4e33u && word!=0x5233u) return 0;
    }
    unsigned fps=(word>>8)&255u;
    if ((word>>16)==0x5233u)
        return (word&255u) && (fps==16 || fps==20 || fps==24 || fps==30 || fps==60) ? word : 0;
    return (word&255u) && (fps==12 || fps==16 || fps==20 || fps==24 || fps==30 || fps==60) ? word : 0;
}
/* Independent ring animation clock (60 FPS / 16.67ms budget, no catch-up bursts). */
static uint32_t ring_rate=60, ring_last, ring_credit, rate_candidate, rate_ts;
static int ring_due(uint32_t now, int start){
    uint32_t dt=now-ring_last;
    ring_last=now;
    if(start || dt>=1000u){ ring_credit=0; return 1; }
    ring_credit+=dt*ring_rate;
    if(ring_credit<1000u)return 0;
    ring_credit%=1000u;
    return 1;
}
static int rate_pair(uint32_t word,uint32_t ts,int parked){
    if(!parked){rate_candidate=0;return 0;}
    if(ts==rate_ts && rate_candidate)return 0;
    int ok=word && word==rate_candidate && ts-rate_ts<500u;
    rate_ts=ts;
    rate_candidate=word;
    return ok;
}
