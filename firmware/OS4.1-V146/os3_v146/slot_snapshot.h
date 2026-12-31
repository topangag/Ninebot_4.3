#pragma once
/* Pre-commit boot environment, NOT proof of the executing image.
 * Only sample within the already-open stock env session. No flash IO APIs. */
typedef struct { unsigned now,next,trial,count,limit,valid; } SlotSnapshot;
static SlotSnapshot slot_snapshot;
static unsigned slot_letter(const char *s){
    return s && (s[0]=='A'||s[0]=='B') && !s[1] ? (unsigned)(s[0]-'A'+1) : 0;
}
static unsigned slot_number(const char *s){
    if(!s || !*s) return 0xffffffffu;
    unsigned v=0;
    for(unsigned i=0;i<4;i++){
        if(!s[i]) return v;
        if(i==3 || s[i]<'0' || s[i]>'9') break;
        v=v*10u+(unsigned)(s[i]-'0');
    }
    return 0xffffffffu;
}
static void slot_sample(const char *ua,const char *(*get)(const char *)){
    SlotSnapshot *s=&slot_snapshot;
    s->trial=slot_number(ua);
    s->now=slot_letter(get("osAB_now"));
    s->next=slot_letter(get("osAB_next"));
    s->count=slot_number(get("bootcount"));
    s->limit=slot_number(get("bootlimit"));
    s->valid=1u | ((s->now && s->next && s->now==s->next && !s->trial)?2u:0u);
}
