/* SPDX-License-Identifier: GPL-3.0-only
 * Cross modulation of what is plucked or struck: FM opens and closes it, it
 * fades with the note, and the note stays where it is. */
#include "../core/wind.h"
#include "../core/sine.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define N 48000
static bg_cross c;static double x[N];
static double at(double f){double a=0,b=0;for(int i=0;i<N;++i){const double h=.5-.5*cos(6.283185307*i/N),p=6.283185307*f*i/96000;a+=h*x[i]*cos(p);b+=h*x[i]*sin(p);}return sqrt(a*a+b*b)*4/N;}
/* A plain sine of the given height goes in. Sidebands against the note: */
static double clang(double height,int depth,uint32_t ratio,double *moved){
    const double f=220;const uint32_t step=(uint32_t)(f/96000*4294967296.);uint32_t phase=0;
    bg_cross_clear(&c);
    for(int i=0;i<N*2;++i){
        int32_t io[2];io[0]=io[1]=(int32_t)(bg_sine_q15(phase)*height);phase+=step;
        bg_cross_tick(&c,step,ratio,depth,io);if(i>=N)x[i-N]=io[0];
    }
    double best=0,where=0,all=0;
    for(double g=f-6;g<=f+6;g+=.5){const double v=at(g);if(v>best){best=v;where=g;}}
    for(int i=0;i<N;++i)all+=x[i]*x[i];
    *moved=where-f;return sqrt(all*2/N-best*best>0?all*2/N-best*best:0)/best;
}
int main(void){
    static bg_wind w;double m;
    const double off=clang(.6,0,9211,&m);assert(off<.01&&m==0);
    const double loud=clang(.6,14000,9211,&m);assert(m==0);
    const double soft=clang(.02,14000,9211,&m);assert(m==0);
    const double most=clang(.6,32767,9211,&m);
    printf("beside the note: closed %.3f, soft %.3f, loud %.3f, wide open %.3f\n",off,soft,loud,most);
    assert(loud>.15&&soft<loud/3&&most>loud*1.5);
    /* Full scale, every ratio and pitch, with jumps: within range. */
    for(unsigned r=1000;r<60000;r+=7001)for(uint32_t step=1u<<19;step<1u<<31;step*=3){
        for(int i=0;i<4000;++i){int32_t io[2]={i%90<45?400000:-400000,i%70<35?-400000:400000};bg_cross_tick(&c,step,r,i&2048?32767:0,io);assert(io[0]<=65536&&io[0]>=-65536&&io[1]<=65536&&io[1]>=-65536);}
        if(step>1u<<29)break;
    }
    /* In the models: the FM knob reaches it. */
    unsigned crossed=0;
    for(unsigned k=0;k<BG_ALL_MODELS;++k){
        assert(bg_wind_init(&w,96000)&&bg_wind_select(&w,k));if(!w.cross_depth)continue;
        ++crossed;const int32_t rest=w.cross_depth;
        for(int end=-1;end<2;end+=2){
            bg_panel p;bg_panel_center(&p);p.knob[BG_KNOB_BITE]=(int16_t)(end*32767);bg_wind_panel(&w,&p);
            for(int i=0;i<2000;++i)(void)bg_wind_tick(&w);
            assert(end<0?w.cross_depth<10:abs(w.cross_depth-2*rest)<20);
        }
        bg_panel p;bg_panel_center(&p);bg_wind_panel(&w,&p);for(int i=0;i<2000;++i)(void)bg_wind_tick(&w);
        assert(w.cross_depth==rest);printf("%s ",bg_wind_info(k)->name);
    }
    puts("");assert(crossed==2);return 0;
}
