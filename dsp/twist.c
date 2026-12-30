/* SPDX-License-Identifier: GPL-3.0-only */
#include "twist.h"
#include "../core/sine.h"
#include "fixed.h"
#include "blep.h"
#define MASK (BG_TWIST_LINE-1u)
static int32_t lim(int32_t v,int32_t lo,int32_t hi){return v<lo?lo:v>hi?hi:v;}
void bg_twist_clear(bg_twist *t){
    bg_word *p=(bg_word *)(void *)t;for(unsigned long i=0;i<sizeof *t/4u;++i)p[i]=0;
    t->seed=0x2f6b91d5u;t->every=1;t->half=1200<<12;t->inverse=(int32_t)((UINT64_C(1)<<35)/1200u);
}
void bg_twist_set(bg_twist *t,unsigned kind,int32_t depth,uint32_t ratio,uint32_t note){
    if(!depth&&!t->running)return;
    if(!t->running||t->kind!=kind){bg_twist_clear(t);t->running=1;t->kind=(uint8_t)kind;}
    t->goal=lim(depth,0,32767);if(!note)note=1;
    if(kind==BG_T_NOISE){t->every=(uint16_t)(ratio?ratio:1u);return;}
    t->square=(ratio&BG_T_SQUARE)!=0;ratio&=BG_T_SQUARE-1u;
    /* A partner above 30 kHz drops by octaves, so nothing folds back. */
    uint64_t step=((uint64_t)note*ratio)>>12;while(step>UINT32_MAX/16u*5u)step/=2u;
    t->step=(uint32_t)step;
    const uint32_t period=UINT32_MAX/note+1u;                   /* samples */
    if(kind==BG_T_SHIFT){
        /* The two heads stand whole periods apart, so they never cancel. */
        const uint32_t p=period<12u?12u:period,most=p>1900u?1900u:p*((1199u+p)/p);
        const int32_t now=(int32_t)(most>2000u?p:most);
        if(now<<12!=t->half){t->half=now<<12;t->inverse=(int32_t)((UINT64_C(1)<<35)/(uint32_t)now);if(t->place>=2*t->half)t->place%=2*t->half;}
        t->glide=4096-(int32_t)ratio;
    }else if(kind==BG_T_PHASE)t->swing=(int32_t)(period>4000u?1400u:period*7u/20u); /* index about 2.2 at the note itself */
}
static int32_t tap(const bg_twist *t,int32_t q12){
    const unsigned d=(unsigned)q12>>12;const int32_t f=q12&4095;
    const int32_t x=t->line[(t->at-d)&MASK],y=t->line[(t->at-d-1u)&MASK];
    return x+(((y-x)*f)>>12);
}
void bg_twist_tick(bg_twist *t,int32_t io[2]){
    if(!t->running)return;
    if(!(t->at&15u)){
        const int32_t d=t->goal-t->depth;
        t->depth+=d/16+(d>0)-(d<0);
        if(!t->depth&&!t->goal){t->running=0;return;}
    }
    const int32_t d=t->depth;
    if(t->kind==BG_T_OSC){
        ++t->at;t->phase+=t->step;
        const int32_t x=io[0]<0?-io[0]:io[0];
        t->heard+=x>t->heard?(x-t->heard)/16:-((t->heard>>12)+(t->heard>0));
        int32_t y=(int32_t)(t->phase>>16)-32768-bg_blep(t->phase,t->step);
        if(t->square){ /* two saws half a turn apart */
            const uint32_t half=t->phase+(UINT32_C(1)<<31);
            y-=(int32_t)(half>>16)-32768-bg_blep(half,t->step);
        }
        const int32_t wet=bg_hi(lim(t->heard,0,120000)*4,y*2*(d>>1)),stay=32767-d/2;
        for(unsigned i=0;i<2u;++i)io[i]=bg_scale(io[i],stay)+wet;
        return;
    }
    if(t->kind<BG_T_SHIFT){
        ++t->at;
        int32_t m;
        if(t->kind==BG_T_RING){t->phase+=t->step;m=bg_sine_q15(t->phase);}
        else{
            if(++t->count>=t->every){t->count=0;t->seed=t->seed*1664525u+1013904223u;t->noise=(int32_t)t->seed>>16;}
            m=t->noise;
        }
        /* About as loud as what it replaces: 1.4 for a sine, 1.7 for noise. */
        const int32_t factor=32767-d+((((m*d)>>15)*(t->kind==BG_T_RING?23170:28378))>>14);
        for(unsigned i=0;i<2u;++i)io[i]=bg_hi(lim(io[i],-250000,250000)*4,factor*32768); /* |factor| < 2^16 */
        return;
    }
    t->line[t->at&MASK]=(int16_t)lim((io[0]+io[1])/2,-32767,32767);
    if(t->kind==BG_T_SHIFT){
        t->place+=t->glide;
        const int32_t whole=2*t->half;
        if(t->place<0)t->place+=whole;else if(t->place>=whole)t->place-=whole;
        const int32_t other=t->place<t->half?t->place+t->half:t->place-t->half;
        const int32_t near=t->place<t->half?t->place:whole-t->place;
        const int32_t fade=lim(bg_hi(near,t->inverse),0,32767);
        const int32_t one=tap(t,t->place+(4<<12)),two=tap(t,other+(4<<12));
        const int32_t wet=bg_scale(two+bg_scale(one-two,fade),d),stay=32767-d*7/10;
        for(unsigned i=0;i<2u;++i)io[i]=bg_scale(io[i],stay)+wet;
    }else{
        t->phase+=t->step;
        const int32_t swing=((t->swing*d)>>5),move=bg_hi(swing*4,bg_sine_q15(t->phase)*32768); /* samples, Q10 */
        const int32_t mid=swing+(4<<10),mix=lim(d*4,0,32767);
        const int32_t wet[2]={tap(t,(mid+move)*4),tap(t,(mid-move)*4)};
        for(unsigned i=0;i<2u;++i)io[i]=bg_scale(io[i],32767-mix)+bg_scale(wet[i],mix);
    }
    ++t->at;
}
