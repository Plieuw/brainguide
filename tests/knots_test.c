/* SPDX-License-Identifier: GPL-3.0-only
 * The feedback points inside each model: lossless filters whatever turns them,
 * closed for a single knob, open for pairs, bounded, and silent in the end. */
#include "../core/wind.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define N 96000u
static bg_wind w;static bg_panel p;static int16_t x[N],y[N];
static void knob(unsigned k,double v){p.knob[k]=(int16_t)(k==BG_KNOB_BITE?v*32767:16384+v*16383);}
static double play(unsigned m,int16_t *to,int closed){
    assert(bg_wind_init(&w,BG_WIND_RATE));bg_wind_panel(&w,&p);assert(bg_wind_select(&w,m)&&bg_wind_note(&w,bg_wind_info(m)->pitch_millihz));
    double e=0;
    for(unsigned n=0;n<N;++n){if(closed)w.knots.limit=0;to[n]=bg_wind_tick(&w).out1;assert(abs(to[n])<=16383);e+=(double)to[n]*to[n];}
    return sqrt(e/N);
}
int main(void){
    setvbuf(stdout,0,_IOLBF,0);
    /* The filters alone: any angle, any movement, never more out than in. */
    static bg_knots k;bg_knots_clear(&k);k.limit=0;double in=0,out=0;srand(1);
    for(unsigned n=0;n<200000;++n){
        if(!(n%500u))for(unsigned i=0;i<BG_KNOTS;++i)bg_knots_set(&k,i,20000,rand()%52000-26000,rand()%65535-32767,(unsigned)rand()%15u+1u);
        const int32_t a=rand()%20001-10000,feed[3]={a,-a,a/2};int32_t back[3];bg_knots_tick(&k,feed,back);
        assert(!back[0]&&!back[1]&&!back[2]);           /* limit zero: nothing comes back */
        in+=2.25*a*a;for(unsigned i=0;i<BG_KNOTS;++i)out+=(double)k.made[i]*k.made[i];
    }
    printf("Energy through moving filters: %.3f\n",out/in);assert(out<in*1.01&&out>in*.7);
    double least=99,most=0,far=0;
    for(unsigned m=0;m<BG_ALL_MODELS;++m){
        for(unsigned a=0;a<BG_KNOBS;++a){bg_panel_center(&p);knob(a,a&1u?1:-1);(void)play(m,x,0);assert(!w.knots.running);}
        printf("%-19s",bg_wind_info(m)->name);
        double best=0;
        for(unsigned a=0;a<BG_KNOBS;++a)for(unsigned b=a+1u;b<BG_KNOBS;++b){
            bg_panel_center(&p);knob(a,.7);knob(b,(a+b)&1u?.7:-.7);
            const double with=play(m,x,0),without=play(m,y,1);double d=0,r=0;
            for(unsigned n=0;n<N;++n){d+=((double)x[n]-y[n])*((double)x[n]-y[n]);r+=(double)y[n]*y[n];}
            const double change=sqrt(d/(r+1)),level=20*log10((with+1)/(without+1));
            printf(" %5.2f%+5.1f",change,level);if(change>best)best=change;if(fabs(level)>far)far=fabs(level);if(change>most)most=change;
        }
        if(best<least)least=best;
        /* Everything at the ends, then let go: it dies. */
        for(unsigned a=0;a<BG_KNOBS;++a)knob(a,a==BG_KNOB_MORPH?.2:1);
        (void)play(m,x,0);bg_panel_center(&p);bg_wind_panel(&w,&p);bg_wind_controls(&w,BG_NATURAL,16384,0);
        for(unsigned n=0;n<48000u;++n)(void)bg_wind_tick(&w);
        assert(!w.knots.running);puts("");
    }
    printf("Strongest pair per model changes at least %.2f; level moves up to %.1f dB\n",least,far);
    assert(least>.04&&far<12);
    puts("Knot tests passed.");
}
