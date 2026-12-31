#define main prior_suite
#include "v132_decoder_test.c"
#undef main
int main(void){
    mrp_mode=1; mr_enable();
    uint32_t a=get(24576), b=get(40960), c=get(71616), d=get(81920), e=get(130816);
    mr_release(&a);
    uint32_t f=get(6112),h=get(24576);
    printf("fragment trace: static=%u borrowed=%u\n",mr_used-mr_borrow,mr_borrow);
#ifdef PREVIOUS
    assert(mr_borrow==24576);
#else
    assert(f==MR_ANIM+40960 && h==MR_SKIN && !mr_borrow);
#endif
    mr_release(&b);mr_release(&f);mr_release(&c);mr_release(&h);mr_release(&d);mr_release(&e);
    assert(!mr_used&&!mr_borrow);
    uint32_t v[128]={0},seed=42;
    for(unsigned i=0;i<20000;i++){
        seed=1664525*seed+1013904223;
        unsigned j=(seed>>16)%128;
        if(v[j])mr_release(&v[j]);
        else{
            unsigned n=((seed>>8)%96+1)*32;
            v[j]=get(n);
            assert(mr_contains(v[j],n));
            for(unsigned k=0;k<128;k++)if(k!=j&&v[k])assert(v[k]!=v[j]);
#ifndef PREVIOUS
            for(unsigned k=1;k<mr_count;k++)assert(mr_slots[k-1].addr+mr_slots[k-1].bytes<=mr_slots[k].addr);
#endif
        }
    }
    for(unsigned j=0;j<128;j++)mr_release(&v[j]);
    assert(!mr_used&&!mr_borrow&&md[RELEASED]==mr_hits);
    puts("PASS 20000 mixed operations, all released");
}
