/* SPDX-License-Identifier: GPL-3.0-only
 * What LEVEL and TRIG force do to the engine, from a touch to far past natural. */
#include "../core/wind.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define N 48000
static bg_wind w;static bg_panel p;static double x[N];
static void force(int v){p.level=(int16_t)v;bg_wind_panel(&w,&p);}
static double run(int n){double e=0;for(int i=0;i<n;++i){const int v=bg_wind_tick(&w).out1;assert(abs(v)<=16383);if(i>=n-N)x[i-(n-N)]=v;e+=(double)v*v;}return sqrt(e/n);}
static void start(unsigned m,uint32_t f,int v){bg_wind_init(&w,96000);bg_panel_center(&p);force(v);assert(bg_wind_select(&w,m)&&bg_wind_note(&w,f));}
static double at(double hz){double a=0,b=0;for(int i=0;i<N;++i){const double h=.5-.5*cos(2*3.141592653589793*i/N),t=2*3.141592653589793*hz*i/96000;a+=x[i]*h*cos(t);b+=x[i]*h*sin(t);}return sqrt(a*a+b*b)*4/N;}
int main(void){
    setvbuf(stdout,0,_IONBF,0);
    const double f=130.813;
    /* Pipes break into a higher register late and fall back early. */
    for(unsigned m=0;m<BG_WIND_MODELS;++m){
        start(m,130813,BG_NATURAL);run(96000);assert(!w.step_up&&w.effort==0);
        int up=0,down=0;
        for(int v=BG_NATURAL;v<=32767;v+=60){force(v);run(800);if(w.step_up&&!up)up=v;}
        assert(w.step_up==2&&up);run(120000);
        const int n=w.partial;assert(n>=3&&w.split>25000);
        const double top=at(f*n),base=at(f);
        printf("%-18s breaks at %.2f, ends on partial %d (%.0f against %.0f)\n",bg_wind_info(m)->name,(up-BG_NATURAL)/9267.,n,top,base);
        assert(top>base*1.2);
        for(int v=32767;v>=BG_NATURAL;v-=60){force(v);run(800);if(!w.step_up&&!down)down=v;}
        assert(down&&down<up-600);run(96000);assert(!w.split&&at(f)>at(f*n)*.2);
    }
    /* A bow that is far too heavy growls below the note. */
    for(unsigned m=BG_VIOLIN;m<=BG_VIOLA;++m){
        if(bg_wind_struck(m))continue;
        const int n=m==BG_VIOLA||m==BG_CONTRABASS?3:2;const double g=2*f;
        start(m,261626,BG_NATURAL);run(120000);const double plain=at(g/n)/at(g);
        force(32767);run(120000);const double heavy=at(g/n)/at(g);
        printf("%-18s below the note: %.3f natural, %.3f heavy\n",bg_wind_info(m)->name,plain,heavy);
        assert(heavy>.04&&heavy>plain*8);
    }
    /* Strings: a hard pluck starts sharp and settles; held, it sings on by
     * feedback; let go, it dies. */
    for(unsigned m=BG_GUITAR;m<=BG_GRAVITY_HARP;++m){
        if(!bg_wind_struck(m))continue;
        start(m,130813,BG_NATURAL);const double calm=(run(96000),run(384000));
        start(m,130813,32767);run(480000);const double held=run(N);
        bg_wind_controls(&w,32767,16384,0);run(864000);const double after=run(N);
        printf("%-18s after 5 s held: %.0f, natural %.0f, let go %.0f\n",bg_wind_info(m)->name,held,calm,after);
        assert(held>900&&after<held*.55);
    }
    /* Solids stay within bounds however hard and long, and stop feeding back. */
    for(unsigned m=BG_MODEL_COUNT;m<BG_ALL_MODELS;++m){
        start(m,bg_wind_info(m)->pitch_millihz,32767);run(480000);const double held=run(N);
        force(BG_NATURAL);run(864000);const double after=run(N);
        printf("%-18s after 5 s held: %.0f, back to natural %.0f\n",bg_wind_info(m)->name,held,after);
        assert(after<held*.6+5);
    }
    /* Force is loudness and more: soft is much quieter, and nothing at zero. */
    for(unsigned m=0;m<BG_ALL_MODELS;++m){
        const uint32_t q=m<BG_MODEL_COUNT?261626u:bg_wind_info(m)->pitch_millihz;
        start(m,q,0);assert(run(48000)<12);start(m,q,5000);const double a=run(48000);start(m,q,BG_NATURAL);const double b=run(48000);if(b<=a*2.5)printf("%s soft %.0f natural %.0f\n",bg_wind_info(m)->name,a,b);assert(a>15&&b>a*1.9);
    }
    /* Any force, any knob corner, changing all the time. */
    srand(3);
    for(unsigned m=0;m<BG_ALL_MODELS;++m){start(m,m<BG_MODEL_COUNT?98000u:bg_wind_info(m)->pitch_millihz,BG_NATURAL);
        for(unsigned i=0;i<150;++i){for(unsigned k=0;k<BG_KNOBS;++k)p.knob[k]=(int16_t)(rand()%3*16383);p.knob[BG_KNOB_BITE]=(int16_t)((rand()%3-1)*32767);
            force(rand()%2?32767:rand()%32768);if(rand()%2)(void)bg_wind_note(&w,30000u+(uint32_t)rand()%900000u);run(1000);}}
    puts("Force tests passed.");
}
