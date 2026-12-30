/* SPDX-License-Identifier: GPL-3.0-only */
#include "knots.h"
#include "fixed.h"
static int32_t lim(int32_t v,int32_t lo,int32_t hi){return v<lo?lo:v>hi?hi:v;}
void bg_knots_clear(bg_knots *k){
    bg_word *p=(bg_word *)(void *)k;for(unsigned long i=0;i<sizeof *k/4u;++i)p[i]=0;
    for(unsigned i=0;i<BG_KNOTS;++i)k->stretch[i]=1;
}
void bg_knots_set(bg_knots *k,unsigned i,int32_t depth,int32_t angle,int32_t fold,unsigned stretch){
    if(!k->running){
        if(!depth)return;
        const int32_t keep=k->limit;bg_knots_clear(k);k->limit=keep;k->running=1;
    }
    k->goal[i]=lim(depth,-32767,32767);k->angle[i]=lim(angle,-26000,26000);k->fold[i]=lim(fold,-32767,32767);
    k->stretch[i]=(uint8_t)lim((int32_t)stretch,1,15);
}
void bg_knots_tick(bg_knots *k,const int32_t in[BG_KNOTS],int32_t out[BG_KNOTS]){
    out[0]=out[1]=out[2]=0;
    if(!k->running)return;
    const unsigned at=k->at=(uint8_t)((k->at+1u)&15u);
    if(!(at&7u)){
        int32_t any=0;
        for(unsigned i=0;i<BG_KNOTS;++i){
            const int32_t d=k->goal[i]-k->depth[i];
            k->depth[i]+=d/16+(d>0)-(d<0);any|=k->depth[i]|k->goal[i];
        }
        if(!any){k->running=0;return;}
    }
    int32_t turn=k->made[BG_KNOTS-1u];
#pragma GCC unroll 3
    for(unsigned i=0;i<BG_KNOTS;++i){
        const int32_t u=bg_sat(in[i]);
        k->dc[i]+=(u*64-k->dc[i])>>10;       /* a constant push would carry a loose object away */
        int32_t x=bg_sat(u-(k->dc[i]>>6));
        /* sine and cosine of the angle; this cosine is never too large, by at most 2% too small */
        const int32_t s=lim(k->angle[i]+((turn*k->fold[i])>>15),-26000,26000);
        const int32_t q=(s*s)>>15,c=32767-(q>>1)-(((q*q)>>15)*6700>>15);
        const unsigned from=(at-k->stretch[i])&15u;
        int16_t *const one=k->cell[i][0],*const two=k->cell[i][1];
        const int32_t old=one[from],mid=(s*x+c*old+16384)>>15,last=two[from];
        one[at]=(int16_t)bg_sat((c*x-s*old+16384)>>15);
        x=bg_sat(mid);
        const int32_t y=bg_sat((c*last-s*x+16384)>>15);
        two[at]=(int16_t)bg_sat((c*x+s*last+16384)>>15);
        k->made[i]=turn=y;
        const int32_t size=y<0?-y:y;
        k->heard[i]+=size>k->heard[i]?(size-k->heard[i])>>3:-((k->heard[i]>>10)+(k->heard[i]>0));
        /* It can sing, but not run away. */
        const int32_t room=lim(k->limit-k->heard[i],0,8191)*4;
        out[i]=(((y*k->depth[i])>>15)*room)>>15;
    }
}
