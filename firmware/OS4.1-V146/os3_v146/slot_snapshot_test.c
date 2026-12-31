#include <assert.h>
#include <string.h>
#include "slot_snapshot.h"
static const char *a,*b;
static const char *get(const char *k){
    if(!strcmp(k,"osAB_now"))return a;
    if(!strcmp(k,"osAB_next"))return b;
    if(!strcmp(k,"bootcount"))return "0";
    assert(!strcmp(k,"bootlimit"));return "5";
}
int main(void){
    assert(!slot_snapshot.valid);
    a="A"; b="B";slot_sample("1",get);
    assert(slot_snapshot.valid==1 && slot_snapshot.now==1 && slot_snapshot.next==2);
    a="B";b="A";slot_sample("0",get);assert(slot_snapshot.valid==1);
    a=b="B";slot_sample("0",get);assert(slot_snapshot.valid==3 && slot_snapshot.limit==5);
    a="AB";b=0;slot_sample(0,get);assert(!slot_snapshot.now && !slot_snapshot.next && slot_snapshot.valid==1);
    assert(slot_number("1000")==0xffffffffu && slot_number("-1")==0xffffffffu);
}
