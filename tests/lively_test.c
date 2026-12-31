/* SPDX-License-Identifier: GPL-3.0-only
 * Lips, bow hair and jet on their own, next to the textbook. */
#include "../dsp/lively.h"
#include "../core/wind.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define RATE 96000.
static uint32_t step(double hz){return (uint32_t)(hz/RATE*4294967296.);}
/* Turns per second of the lip when it is pushed at 220 Hz and itself wants 220*(1+off). */
static double lip_pitch(double off,int32_t push,double *size){
    bg_lip p;memset(&p,0,sizeof p);p.v=1<<20;bg_lip_set(&p,step(220*(1+off)),18000,push);
    int n=0,was=0;double first=0,last=0,top=0;
    for(int i=0;i<192000;i++){
        const int32_t x=bg_lip_tick(&p,(int32_t)(26000*sin(6.283185307*220*i/RATE)));
        assert(abs(x)<=32768);
        if(i>96000){if(abs(x)>top)top=abs(x);if(was<0&&x>=0){const double t=i-(double)x/(x-was);if(!n++)first=t;last=t;}}
        was=x;
    }
    *size=top;return (n-1)*RATE/(last-first);
}
static double lock_range(int32_t push){
    double lo=0,hi=.3,size;
    for(int i=0;i<10;i++){const double m=(lo+hi)/2;if(fabs(lip_pitch(m,push,&size)-220)<.05)lo=m;else hi=m;}
    return lo;
}
int main(void){
    setvbuf(stdout,0,_IONBF,0);
    double size;
    const double alone=lip_pitch(.05,0,&size);
    printf("lip alone: %.1f Hz, size %.2f\n",alone,size/32768);
    assert(size>20000&&fabs(alone/231-1)<.03);          /* swings by itself, close to its own pitch */
    double was=0;
    for(int32_t p=1000;p<=4000;p+=1000){
        const double r=lock_range(p),adler=p/32768.*26000/32768/(2*.89);
        printf("push %d: holds on within %.2f%%, Adler says %.2f%%\n",(int)p,r*100,adler*100);
        assert(r>was);was=r;
    }
    /* Hair: holds up to the limit, and is hard to catch again. */
    bg_grip g;memset(&g,0,sizeof g);int32_t up=0,down=0,f=0;
    for(int i=0;i<200;i++)f=bg_grip_tick(&g,3000,12000);
    assert(g.stuck&&abs(f-3000)<200);
    for(int32_t s=0;s<30000;s+=20){for(int i=0;i<4;i++)f=bg_grip_tick(&g,s,12000);if(!up&&!g.stuck)up=s;}
    assert(f<12000);
    for(int32_t s=30000;s>0;s-=20){for(int i=0;i<4;i++)(void)bg_grip_tick(&g,s,12000);if(!down&&g.stuck)down=s;}
    printf("hair lets go at %d, takes hold at %d\n",(int)up,(int)down);assert(up>2*down&&down>0);
    /* Bridge: takes, never gives, and gives less back on the way out. */
    double in=0,out=0;int32_t last=0;
    for(int i=0;i<4800;i++){
        const int32_t x=(int32_t)(20000*sin(6.283185307*220*i/RATE)),was=last,f0=bg_touch(x,5200,&last);
        assert(f0>=0&&f0<=(x>0?x:0)&&(x>5200||!f0));if(x>=was)in+=f0;else out+=f0;
    }
    printf("bridge: %.0f%% comes back\n",out/in*100);assert(out<in*.75);
    /* Jet: comes out when it was told to. */
    bg_jet j;memset(&j,0,sizeof j);j.goal=40*256+128;
    for(int i=0;i<2000;i++)(void)bg_jet_tick(&j,0);
    int32_t got[60];for(int i=0;i<60;i++)got[i]=bg_jet_tick(&j,i?0:20000);
    const double centre=(40.*got[40]+41.*got[41])/(got[40]+got[41]);printf("jet after %.2f samples\n",centre);assert(fabs(centre-j.late/256.)<.1&&centre>39);
    /* In the instruments: the lead keeps its pitch, and everything dies with the breath. */
    static bg_wind w;static const uint8_t who[]={BG_TRUMPET,BG_VIOLIN,BG_RECORDER,BG_SITAR,BG_MANDOLIN};
    for(unsigned k=0;k<5;k++)for(int force=6000;force<=32000;force+=13000)for(int knob=0;knob<3;knob++){
        assert(bg_wind_init(&w,96000));bg_panel p;bg_panel_center(&p);p.alive=1;p.level=(int16_t)force;p.knob[BG_KNOB_TIMBRE]=(int16_t)(knob*16383);
        bg_wind_panel(&w,&p);assert(bg_wind_select(&w,who[k])&&bg_wind_note(&w,220000));
        const uint32_t s=w.step;double re=0,im=0,all=0;
        for(int i=0;i<96000;i++){
            if(i%64==0)bg_wind_panel(&w,&p);
            const double x=bg_wind_tick(&w).out1;
            if(i>=48000){re+=x*cos(6.283185307*220*i/RATE);im+=x*sin(6.283185307*220*i/RATE);all+=x*x;}
        }
        assert(w.step==s&&w.woken==32767&&all>0);
        const double share=2*(re*re+im*im)/48000/all;printf("%-8s force %5d knob %d: %.0f%% in the fundamental\n",bg_wind_info(who[k])->name,force,knob,share*100);
        w.thrift=1;for(int i=0;i<9600;i++){if(i%64==0)bg_wind_panel(&w,&p);(void)bg_wind_tick(&w);}assert(!w.woken);
        w.thrift=0;p.level=0;bg_wind_controls(&w,23500,16384,0);int32_t left=0;
        for(int i=0;i<384000;i++){if(i%64==0)bg_wind_panel(&w,&p);const int32_t x=bg_wind_tick(&w).out1;if(i>383000&&abs(x)>left)left=abs(x);}
        assert(left<40); /* what the network around it keeps, 60 dB down */
    }
    /* Overload and back, at any moment, on any model, with everything turned at once. */
    assert(bg_wind_init(&w,96000));bg_panel p;bg_panel_center(&p);p.alive=1;srand(11);
    for(unsigned n=0;n<9000;n++){
        if(n%40==0)assert(bg_wind_select(&w,(unsigned)rand()%BG_ALL_MODELS));
        if(n%7==0)w.thrift=(uint8_t)(rand()%5?0:rand()%4);
        if(n%11==0)for(unsigned k=0;k<BG_KNOBS;k++){p.knob[k]=(int16_t)(k==BG_KNOB_BITE?rand()%65535-32767:rand()%32768);p.cv[k]=(int16_t)(rand()%65535-32767);}
        if(n%13==0){p.patched=(uint8_t)(rand()&15);p.level=(int16_t)(rand()%32768);p.sync=(int16_t)(rand()%3?0:rand()%8192);}
        if(n%5==0){bg_wind_controls(&w,(uint16_t)(rand()%32768),16384,rand()&1);if(rand()&1)(void)bg_wind_note(&w,30000u+(uint32_t)rand()%2000000u);}
        bg_wind_panel(&w,&p);
        for(int i=0;i<64;i++){const bg_frame f=bg_wind_tick(&w);assert(abs(f.out1)<=16383&&abs(f.out2)<=16383);}
        assert(w.woken>=0&&w.woken<=32767&&abs(w.overtone/16)<32768);
    }
    puts("Lively excitation passed");return 0;
}
