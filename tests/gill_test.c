/* SPDX-License-Identifier: GPL-3.0-only
 * The organ in the feedback of the lighter creatures: silent at noon, heard once
 * the network runs, never louder than bounded, and dead after letting go. */
#include "../core/wind.h"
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
int main(void){
    unsigned organs=0;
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
    assert(organs==14u);puts("Gill tests passed.");
}
