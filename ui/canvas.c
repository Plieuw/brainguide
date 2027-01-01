/* SPDX-License-Identifier: GPL-3.0-only */
#ifdef __arm__
#pragma GCC optimize("Os","no-unroll-loops","no-peel-loops","no-tree-loop-im","no-move-loop-invariants","no-schedule-insns2")
#endif
#include "canvas.h"
uint8_t *bg_cover;
void bg_dot(uint8_t *f,int32_t x,int32_t y,int on){
    if((uint32_t)x>127u||(uint32_t)y>63u)return;
    uint8_t *const at=&f[(y>>3)*128+x];const uint8_t bit=(uint8_t)(1u<<(y&7));
    if(bg_cover)bg_cover[at-f]|=bit;
    *at=on?(uint8_t)(*at|bit):(uint8_t)(*at&~bit);
}
void bg_line(uint8_t *f,int32_t x,int32_t y,int32_t x1,int32_t y1){
    const int32_t dx=mag(x1-x),dy=mag(y1-y),n=dx>dy?dx:dy;
    if(!n)bg_dot(f,x,y,1);
    else for(int32_t i=0;i<=n;++i)bg_dot(f,x+((x1-x)*i*2+(x1<x?-n:n))/(2*n),y+((y1-y)*i*2+(y1<y?-n:n))/(2*n),1);
}
void bg_disc(uint8_t *f,int32_t x,int32_t y,int32_t r,int fill){
    for(int32_t j=-r;j<=r;++j)for(int32_t i=-r;i<=r;++i){
        const int32_t d=i*i+j*j;
        if(d<=r*r+r/2+(r<3))bg_dot(f,x+i,y+j,fill||d>(r-1)*(r-1)+(r-1)/2+(r<4));
    }
}
void bg_ink(uint8_t *f,int32_t x,int32_t y,int32_t shade){bg_dot(f,x,y,shade>bg_raster(x,y));}
