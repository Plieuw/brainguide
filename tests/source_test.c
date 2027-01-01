/* SPDX-License-Identifier: GPL-3.0-only
 * What the TIMBRE, MORPH and hidden HARMONICS attenuverters let in without a cable: audible in
 * every model, in both directions, in balance, and gone when closed or patched. */
#include "../core/wind.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define N 144000u
static bg_wind w;
static int16_t plain[N],x[N];
static void play(unsigned m,int timbre,int morph,int harmonics,unsigned patched,int16_t *to){
    bg_panel p;bg_panel_center(&p);p.timbre_amount=(int16_t)timbre;p.morph_amount=(int16_t)morph;p.harmonics_amount=(int16_t)harmonics;p.patched=(uint8_t)patched;
    assert(bg_wind_init(&w,BG_WIND_RATE));bg_wind_panel(&w,&p);assert(bg_wind_select(&w,m));
    const uint32_t f=bg_wind_info(m)->pitch_millihz;
    for(unsigned n=0;n<N;++n){if(!(n%48000u))assert(bg_wind_note(&w,f));to[n]=bg_wind_tick(&w).out1;assert(abs(to[n])<=16383);}
}
static double level(const int16_t *y){double e=0;for(unsigned n=0;n<N;++n)e+=(double)y[n]*y[n];return 10*log10(e/N+1);}
static double change(void){double d=0,r=0;for(unsigned n=0;n<N;++n){r+=(double)plain[n]*plain[n];d+=((double)x[n]-plain[n])*((double)x[n]-plain[n]);}return sqrt(d/r);}
int main(void){
    setvbuf(stdout,0,_IOLBF,0);
    double least=99,far=0;unsigned kinds=0;
    assert(!bg_wind_source_name(BG_ALL_MODELS,0)&&!bg_wind_source_name(0,3));
    for(unsigned m=0;m<BG_ALL_MODELS;++m){
        play(m,0,0,0,0,plain);const double base=level(plain);
        printf("%-19s",bg_wind_info(m)->name);
        for(unsigned i=0;i<3u;++i){
            const char *name=bg_wind_source_name(m,i);assert(name&&*name);
            for(unsigned c=0;c<9u;++c)kinds|=!strcmp(name,(const char *const[]){"Env","LFO","Drift","Dice","Noise","Ring mod","Shift","Phase","Osc"}[c])?1u<<c:0u;
            printf(" %-8s",name);
            for(int up=1;up>=-1;up-=2){
                play(m,i==0?up*32767:0,i==1?up*32767:0,i==2?up*32767:0,0,x);
                const double d=change(),l=level(x)-base;
                printf(" %4.2f %+5.1f",d,l);
                if(d<least)least=d;
                if(fabs(l)>far)far=fabs(l);
            }
            printf(" |");
            /* A cable takes the place of the source. */
            if(i<2u){play(m,i?0:32767,i?32767:0,0,i?1u<<BG_KNOB_MORPH:1u<<BG_KNOB_TIMBRE,x);assert(!memcmp(x,plain,sizeof x));}
        }
        puts("");
        /* Closing it again ends in the plain instrument's network: nothing keeps running. */
        bg_panel p;bg_panel_center(&p);bg_wind_panel(&w,&p);for(unsigned n=0;n<48000u;++n)(void)bg_wind_tick(&w);
        assert(!w.twist.running);
        for(unsigned i=0;i<BG_MODS;++i)assert(abs(w.mod[i])<=48);
    }
    printf("Least change %.2f, largest level difference %.1f dB\n",least,far);
    assert(kinds==511u&&least>.05&&far<12);
    puts("Source tests passed.");
}
