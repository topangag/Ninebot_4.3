#pragma once
/* A smaller wallpaper uses a centered even-size destination. Equal
   dimensions imply equal offsets. Zoom-in crops use a different mapping. */
static inline int hge_same_geometry(int a,int b){
    if(a==b)return 1;
    if(a<942 || b<942 || a>=1024 || b>=1024)return 0;
    return (480*a>>11)==(480*b>>11) && (272*a>>11)==(272*b>>11);
}
