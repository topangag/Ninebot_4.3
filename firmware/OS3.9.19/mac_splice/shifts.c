typedef unsigned int u32;
typedef unsigned long long u64;
typedef union { u64 all; struct { u32 lo, hi; } s; } dw;

u64 __ashldi3(u64 a, int b) {
    dw x, r;
    x.all = a;
    if (b & 32) { r.s.lo = 0; r.s.hi = x.s.lo << (b & 31); }
    else if (b == 0) return a;
    else { r.s.lo = x.s.lo << b; r.s.hi = (x.s.hi << b) | (x.s.lo >> (32 - b)); }
    return r.all;
}

u64 __lshrdi3(u64 a, int b) {
    dw x, r;
    x.all = a;
    if (b & 32) { r.s.hi = 0; r.s.lo = x.s.hi >> (b & 31); }
    else if (b == 0) return a;
    else { r.s.hi = x.s.hi >> b; r.s.lo = (x.s.lo >> b) | (x.s.hi << (32 - b)); }
    return r.all;
}
