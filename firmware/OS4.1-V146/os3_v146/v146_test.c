#define N3_THEME_HOST_TEST 1
#include <assert.h>
#include <stdio.h>
#include "theme_engine.h"
#include "ride.h"
#include "fps_governor.h"
#include "boot_timeline.h"
int main(int argc,char **argv){
 for(int r=0;r<2;r++)for(int p=0;p<2;p++)for(int stopped=0;stopped<2;stopped++)
 for(int a=-1;a<=2;a++)for(int g=0;g<7;g++){
    unsigned id=mios_gear(g,r,p,stopped,a);
    if(r)assert(id==7);
    else if(p)assert(id==6);
    else if(stopped && a==1)assert(id==9);
    else assert(id==(g==6?8:g));
 }
 unsigned n=0,held=0;
 for(unsigned t=0;t<3200;t+=5){
    int k=boot_next(t,t-held,(int)n-1,36,20);
    if(k==-2)break;
    if(k>=0){assert(k==n);held=t;n++;}
 }
 assert(n==36);
 for(unsigned t=10;t<=3000;t+=10)fps_gov_tick(t,t%500==210?60:6,0,1,0);
 assert(fps_gov_effective(60,0)==60);
 for(unsigned t=3010;t<=4500;t+=10)fps_gov_tick(t,31,0,1,0);
 assert(fps_gov_effective(60,0)==45 && fps_gov_effective(24,0)==24);
 puts("PASS 224 gear combinations, boot timeline, isolated stall, sustained load, cap");
 if(argc==2){
   unsigned char b[4096];FILE *f=fopen(argv[1],"rb");assert(f&&fread(b,1,4096,f)==4096);fclose(f);
   assert(theme_apply_ram(b,4096)==TLOAD_OK);index_rules(theme_hdr(),theme_rules());
   for(int i=0;i<2;i++)for(int j=0;j<2;j++){
     int32_t props[TPROP_COUNT]={0};props[TPROP_GEAR]=i?9:7;
     int w=j?36:7;ThemeResolvedState s;
     theme_resolve_widget(theme_hdr(),&theme_widgets()[w],w,theme_rules(),props,100,&s);
     printf("gear=%d widget=%d visible=%d alpha=%d asset=%d\n",props[2],w,s.vis,s.opa,s.asset);
     assert(s.vis&&s.opa&&s.asset==(i?252:246)+j);
   }
 }
 return 0;
}
