/* SPDX-License-Identifier: GPL-3.0-only */
#pragma GCC optimize("Os","no-unroll-loops","no-peel-loops") /* it has the time, not the room */
#include "choir.h"
#include "../core/sine.h"
#include "fixed.h"
/* Ooh, oh and aah of a high voice: hertz, and how loud, Q12. */
static const uint16_t mouth[3][BG_FORMANTS][2]={
    {{380,4096},{760,1500},{2700,1300},{3600,900}},
    {{500,4096},{900,2800},{2830,2100},{3700,1500}},
    {{820,4096},{1220,3400},{2900,3900},{3850,2900}}};
static const uint8_t wide[BG_FORMANTS]={90,110,160,200};           /* hertz */
/* Cents off, and the last two an octave lower. */
static const int8_t off[BG_SINGERS]={-4,5,-9,10,-6,7};
void bg_choir_note(bg_choir *c,uint32_t f){
    if(!f)return;
    while(f>440000u)f/=2u;                                         /* 220 to 440 Hz */
    while(f<220000u)f*=2u;
    c->note=(uint32_t)(((uint64_t)f<<32)/24000000u);
}
static void conduct(bg_choir *c,int32_t open,int32_t many,int32_t hold){
    c->clock+=715828u;                                             /* 1 Hz at 6000 a second */
    if(!c->sung)c->sung=c->note;
    c->sung+=(uint32_t)(((int32_t)c->note-(int32_t)c->sung)/512);  /* they slide to the next note, in a tenth of a second */
    /* No consonants: they swell in a fifth of a second and need one to five to let go. */
    const int32_t heard=lim(c->heard*64,0,60000*256);c->heard=0;
    c->breath+=heard>c->breath?(heard-c->breath)/16:-(c->breath/2048)-(c->breath>0);
    c->swell+=c->breath>c->swell?(c->breath-c->swell)/1200:-((c->swell-c->breath)/(2000+hold/3))-(c->swell>0);
    /* The mouth opens and closes slowly by itself, round where the tone has it. */
    const int32_t to=lim(open*2+bg_sine_q15(c->clock/9u)/3,0,65535);c->mouth+=(to-c->mouth)/256;
    const unsigned turn=(c->clock/715828u)%24u,k=turn%BG_FORMANTS,i=turn%BG_SINGERS;
    const int32_t m=lim(c->mouth,0,65535),v=m>>15,part=m&32767;
    const int32_t hz=mouth[v][k][0]+(((int32_t)mouth[v+1][k][0]-mouth[v][k][0])*part>>15);
    c->vowel[k].f=2*bg_sine_q15((uint32_t)hz*89478u);               /* 2 sin(pi f / 24000), Q15 */
    c->vowel[k].loud=mouth[v][k][1]+(((int32_t)mouth[v+1][k][1]-mouth[v][k][1])*part>>15);
    /* One singer at a time: a vibrato of about five a second that comes and goes, and each breathes in turn. */
    const int32_t shake=bg_sine_q15(c->clock*5u+(c->clock>>4)*(i*3u)+(i<<29)),sway=bg_sine_q15(c->clock/(5u+i*2u)+(i<<30));
    const int32_t cents=off[i]*(64+many/256)+(shake/256)*(20+sway/4096)*(128+many/256)/384;   /* 1/128 */
    const uint32_t step=c->sung>>(i>3u);
    c->singer[i].step=step+(uint32_t)((int32_t)(step>>16)*(cents*19/64)/8);                     /* 2^(1/1200) is 1 + 37.9 / 65536 */
    c->singer[i].loud=(i>3u?9000:13000)+sway/5;
}
void bg_choir_sing(bg_choir *c,int32_t *io,unsigned n,int fresh,int here,int32_t open,int32_t many,int32_t hold){
    if(fresh&&(here?c->level<1024:c->level>0)){
        if(here&&!c->level){const uint32_t note=c->note;bg_wipe(c,sizeof *c);c->note=note?note:39370534u;}
        c->level+=here?1:-1;                                       /* 170 ms */
    }
    if(!c->level)return;
    if(fresh)conduct(c,open,many,hold);
    const int32_t full=(int32_t)((int64_t)c->swell*c->level>>10);  /* Q8 */
    for(unsigned t=0;t<n;++t){
        c->heard+=lim(mag(io[t]),0,60000);
        int32_t x=0;
        for(unsigned i=0;i<BG_SINGERS;++i){                        /* their vocal cords: a saw with a rounded corner */
            const uint32_t step=c->singer[i].step,p=c->singer[i].phase+=step;
            int32_t y=(int32_t)(p>>16)-32768;
            if(p<step){const int32_t a=(int32_t)(((uint64_t)p<<15)/step);y+=32768-2*a+(a*a>>15);}
            else if(-p<step){const int32_t a=(int32_t)(((uint64_t)-p<<15)/step);y-=32768-2*a+(a*a>>15);}
            x+=bg_scale(y,c->singer[i].loud);
        }
        c->grain=c->grain*1664525u+1013904223u;
        x+=(int32_t)(c->grain>>19)-4096;                           /* and some air */
        c->throat+=(x-c->throat)/3;
        int32_t sum=0;
        for(unsigned k=0;k<BG_FORMANTS;++k){
            const int32_t f=c->vowel[k].f,q=(int32_t)wide[k]*65536/mouth[1][k][0];            /* Q16 */
            const int32_t low=c->vowel[k].low+(int32_t)((int64_t)f*c->vowel[k].band>>15);
            const int32_t high=c->throat*16-low-(int32_t)((int64_t)q*c->vowel[k].band>>16);
            const int32_t band=c->vowel[k].band+(int32_t)((int64_t)f*high>>15);
            c->vowel[k].low=low;c->vowel[k].band=band;
            sum+=(int32_t)(((int64_t)band*q>>16)*c->vowel[k].loud>>12)*(k&1u?-1:1);
        }
        /* They stand in front of what they listen to. */
        io[t]+=(int32_t)((int64_t)sum*full>>25)-io[t]/16*(c->level/103);
    }
}
