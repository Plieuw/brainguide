/* SPDX-License-Identifier: GPL-3.0-only */
#include "../dsp/space.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
static bg_space s;static uint32_t seed=1;
static int noise(void){seed=seed*1664525u+1013904223u;return (int)(seed>>18)-8192;}
static double run(unsigned n,int loud){
    double e=0;
    for(unsigned i=0;i<n;++i){const int x=loud?noise():0;int32_t io[2]={x,x};bg_space_tick(&s,io);assert(abs(io[0])<200000&&abs(io[1])<200000);e+=(double)io[0]*io[0]+(double)io[1]*io[1];}
    return sqrt(e/n/2);
}
/* Seconds for 60 dB, from the fall after half a second of noise. */
static double t60(int size,int decay,int tone,double *level){
    bg_space_init(&s);bg_space_set(&s,size,decay,tone,32767);run(192000,0);
    run(192000,1);*level=run(48000,1);
    const double a=run(4800,0);unsigned n=0;double b=a;
    while(b>a*.1&&n<200){b=run(4800,0);++n;}
    return b<a?60*n*.05/(20*log10(a/b)):999;
}
int main(void){
    /* Bypass is bit exact. */
    bg_space_init(&s);for(int i=0;i<1000;++i){int32_t io[2]={i*7,-i*3};bg_space_tick(&s,io);assert(io[0]==i*7&&io[1]==-i*3);}
    double last=0,level,lo=1e9,hi=0;
    static const int set[6][2]={{0,1500},{5000,7000},{12000,12000},{22000,18000},{32767,24000},{32767,29000}};
    for(unsigned k=0;k<6;++k){
        const double t=t60(set[k][0],set[k][1],48000,&level);
        printf("size %5d decay %5d: %.2f s, level %.0f\n",set[k][0],set[k][1],t,level);
        assert(t>last);last=t;if(level<lo)lo=level;if(level>hi)hi=level;
        if(!k)assert(t<.25);
        if(k<4){run(96000*12,0);assert(run(9600,0)<3);}  /* and then real silence */
    }
    assert(last>12&&hi/lo<2.2);
    /* Past unity it swells by itself but never runs away. */
    bg_space_init(&s);bg_space_set(&s,32767,32767,30000,32767);run(96000,1);run(96000*20,0);const double on=run(96000,0);assert(on>500&&on<60000);
    for(unsigned room=BG_WOOD;room<=BG_TIDE;++room){
        bg_space_init(&s);s.room=(uint8_t)room;
        bg_space_set(&s,32767,32767,30000,32767);run(96000,1);run(96000*20,0);
        const double tail=run(96000,0);
        printf("Room %u: endless %.0f, knee %d\n",room,tail,s.knee);
        assert(tail>500&&tail<60000);
        assert(s.colour==(room==BG_WOOD?-1024:1024));
        assert(s.knee>0&&s.knee<5000);
        s.room=BG_AIR;
        assert(run(1920,0)>100&&s.colour!=0);
        bg_space_set(&s,32767,1500,30000,32767);
        run(96000*3,0);assert(s.colour==0&&run(9600,0)<3);
    }
    /* The choir: it sings the note and nothing an octave up, from ooh to aah, goes on a little, and then is silent. */
    double dark=0;
    for(unsigned aah=0;aah<2;++aah){
        bg_space_init(&s);s.room=BG_CHOIR;bg_choir_note(&s.choir,880000);bg_space_set(&s,20000,15000,aah?31000:1000,32767);
        run(96000*2,1);run(28800,0);double on=0,off=0,high=0,all=0,c[3]={0},d[3]={0},was=0;
        for(unsigned i=0;i<96000;++i){
            int32_t io[2]={0,0};bg_space_tick(&s,io);const double y=io[0],t=2*3.14159265358979*i/96000;
            static const double f[3]={440,880,560};
            for(unsigned k=0;k<3;++k){c[k]+=y*cos(t*f[k]);d[k]+=y*sin(t*f[k]);}
            all+=y*y;high+=(y-was)*(y-was);was=y;
        }
        on=hypot(c[0],d[0])+hypot(c[1],d[1]);off=hypot(c[2],d[2]);const double bright=sqrt(high/all)*96000/6.2831853;
        printf("Choir, %s: %.0f after the sound, %.0f times more on the note than beside it, around %.0f Hz\n",aah?"aah":"ooh",sqrt(all/96000),on/off,bright);
        assert(sqrt(all/96000)>150&&on>10*off&&bright<1900);if(aah)assert(bright>1.4*dark);else dark=bright;
        run(96000*12,0);assert(run(9600,0)<3);
    }
    bg_space_init(&s);s.room=BG_CHOIR;bg_choir_note(&s.choir,311000);bg_space_set(&s,32767,32767,30000,32767);run(96000,1);run(96000*20,0);
    {const double tail=run(96000,0);printf("Choir: endless %.0f\n",tail);assert(tail>500&&tail<60000);}
    /* Every setting, moving fast, at full level. */
    for(unsigned i=0;i<200;++i){bg_space_set(&s,rand()&32767,rand()&32767,rand()&32767,rand()&32767);run(2400,(int)(i%3u));}
    /* A block at a time or a sample at a time: the same. */
    static bg_space one;static int32_t x[64][2],y[64][2];bg_space_init(&s);bg_space_init(&one);
    for(unsigned i=0;i<4000;++i){
        if(i%100==0){s.room=one.room=(uint8_t)((i/100)%4);const int32_t a=rand()&32767,b=rand()&32767,c=rand()&32767,d=(rand()&32767)|1024;bg_space_set(&s,a,b,c,d);bg_space_set(&one,a,b,c,d);}
        for(unsigned k=0;k<64;++k)for(unsigned c=0;c<2;++c)x[k][c]=y[k][c]=i%50<20?rand()%40000-20000:0;
        bg_space_run(&s,x,64);for(unsigned k=0;k<64;++k)bg_space_tick(&one,y[k]);
        for(unsigned k=0;k<64;++k)assert(x[k][0]==y[k][0]&&x[k][1]==y[k][1]);
    }
    printf("Space tests passed: endless setting still at %.0f after 20 s; %zu bytes.\n",on,sizeof s);
}
