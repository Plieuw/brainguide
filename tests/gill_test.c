/* SPDX-License-Identifier: GPL-3.0-only
 * The organ in the feedback of the lighter creatures: silent at noon, heard once
 * the network runs, never louder than bounded, and dead after letting go. */
#include "../core/wind.h"
#include "../dsp/warp.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define N 96000
static bg_wind w;static int16_t with[N],without[N];
static int32_t least,most;
static double play(unsigned m,int bare,int turn,int16_t *to){
    static const bg_gill none={0,0,0,0,0,0,0,0,0};
    bg_panel p;bg_panel_center(&p);double e=0;
    for(unsigned k=0;k<3u;++k)p.knob[k]=(int16_t)(16384+turn);
    memset(&w,0,sizeof w);assert(bg_wind_init(&w,96000)&&bg_wind_select(&w,m));bg_wind_panel(&w,&p);least=most=0;
    for(int n=0;n<N;++n){
        if(bare&&w.warp.gill)w.warp.gill=&none;
        const int x=bg_wind_tick(&w).out1;assert(abs(x)<=16383);to[n]=(int16_t)x;e+=(double)x*x;
        const int32_t g=bg_wind_gill(&w);if(g<least)least=g;
        if(g>most)most=g;
    }
    return sqrt(e/N);
}
/* Lamprey at every note with FM fully up: struck with noise through the filter, then silence.
 * The circuit may ring, but it may not sing by itself. */
static void screams(void){
    for(uint32_t note=20000;note<=2400000;note=note*3/2){
        bg_panel p;bg_panel_center(&p);p.knob[BG_KNOB_BITE]=32767;p.knob[BG_KNOB_TIMBRE]=32767;
        memset(&w,0,sizeof w);assert(bg_wind_init(&w,96000)&&bg_wind_select(&w,BG_BRASS_REED));bg_wind_panel(&w,&p);
        (void)bg_wind_note(&w,note);
        for(int n=0;n<N/2;++n)assert(abs(bg_wind_tick(&w).out1)<=16383);
        w.warp.near=3000000;w.warp.band=-3000000;
        for(int n=0;n<N/2;++n)assert(abs(bg_wind_tick(&w).out1)<=16383);
        bg_panel_center(&p);bg_wind_panel(&w,&p);bg_wind_controls(&w,23500,16384,0);
        for(int n=0;n<N;++n)(void)bg_wind_tick(&w);
        assert(!w.warp.running);
    }
}
/* Stress the actual outer return, including models without a gill.
 * Both polarities should remain bounded even with the controls left up. */
static void returns(void){
    for(unsigned m=0;m<BG_ALL_MODELS;++m){
        bg_panel p;bg_panel_center(&p);p.alive=1;p.level=30000;
        p.knob[0]=31000;p.knob[1]=30000;p.knob[2]=31000;p.knob[3]=30000;
        assert(bg_wind_init(&w,N)&&bg_wind_select(&w,m));
        bg_wind_panel(&w,&p);
        assert(bg_wind_note(&w,bg_wind_info(m)->pitch_millihz));
        unsigned active=0;
        for(int n=0;n<N;++n){
            if(n==N/4){p.knob[0]=1500;p.knob[3]=-30000;bg_wind_panel(&w,&p);}
            if(n==N/2)bg_wind_controls(&w,0,16384,0);
            const bg_frame f=bg_wind_tick(&w);
            assert(abs(f.out1)<=16383&&abs(f.out2)<=16383);
            if(!w.warp.running)continue;
            assert(w.warp.drive>0&&w.warp.drive<=26&&w.warp.soft<=1);
            assert(abs(w.warp.returned)<=(16384>>w.warp.soft));
            active+=w.warp.returned!=0;
        }
        assert(active);
        if(bg_wind_struck(m))assert(!w.warp.back_goal&&abs(w.warp.back)<16);
    }
}
int main(void){
    returns();
    unsigned organs=0;screams();
    for(unsigned m=0;m<BG_ALL_MODELS;++m){
        (void)play(m,0,0,with);assert(!least&&!most&&!w.warp.running);      /* noon stays plain */
        double heard=0,level=0;int32_t moves=0;
        for(int turn=-11000;turn<12000;turn+=22000){
            const double a=play(m,0,turn,with);const int32_t far=most-least;const double b=play(m,1,turn,without);double d=0;
            for(int n=0;n<N;++n)d+=((double)with[n]-without[n])*((double)with[n]-without[n]);
            d=sqrt(d/N)/(b+1);if(d>heard)heard=d;
            if(fabs(20*log10(a/b))>level)level=fabs(20*log10(a/b));
            if(far>moves)moves=far;
        }
        if(!moves){if(heard>1e-9)fprintf(stderr,"%s differs %g\n",bg_wind_info(m)->name,heard);assert(heard<1e-9);continue;}                             /* no organ */
        ++organs;printf("%-12s heard %.2f, level %.1f dB, drawn over %d%%\n",bg_wind_info(m)->name,heard,level,moves*100/65534);
        assert(heard>.05&&level<4&&moves>4000);
        /* Let go and back to noon: nothing keeps ringing. */
        (void)play(m,0,16000,with);bg_panel p;bg_panel_center(&p);bg_wind_panel(&w,&p);bg_wind_controls(&w,23500,16384,0);
        for(int n=0;n<N;++n)(void)bg_wind_tick(&w);
        assert(!w.warp.running&&!bg_wind_gill(&w));
    }
    assert(organs==17u);puts("Gill tests passed.");
}
