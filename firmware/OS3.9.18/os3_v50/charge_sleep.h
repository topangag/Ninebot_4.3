enum { CHARGE_ON, CHARGE_SLEEP, CHARGE_WAKE };
static int charge_sleep(uint32_t now, int eligible, int code, int status) {
    static uint32_t since;
    static int active, sleeping, previous;
    int key = code>0 && code<32 && (status==1 || status==2 || status==4) ? code : 0;
    if (!eligible) {
        active = sleeping = previous = 0;
        return CHARGE_ON;
    }
    if (!active) { active=1; since=now; }
    int edge = key && key != previous;
    previous=key;
    if (edge) {
        int wake=sleeping;
        sleeping=0;
        since=now;
        return wake ? CHARGE_WAKE : CHARGE_ON;
    }
    if (now-since >= 30000u) sleeping=1;
    return sleeping ? CHARGE_SLEEP : CHARGE_ON;
}
