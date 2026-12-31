#pragma once
/* Only relax the hidden direct path with no pending render or decoder work. */
static inline unsigned cp_poll_delay(unsigned now,unsigned last,int steady,int pending){
    if(!steady || pending || !last) return 1u;
    unsigned age=now-last;

    /* Stay responsive across the next 60 Hz boundary. */
    if(age>=11u && age<20u)return 1u;
    return age<30u ? 3u : (age<36u ? 2u : 4u);
}
