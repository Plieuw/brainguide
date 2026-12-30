/* SPDX-License-Identifier: GPL-3.0-only
 * Up to five overlapping notes on the string bank. */
#include "../core/wind.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
static bg_wind w,plain;
static const uint32_t chord[6]={196000,246942,293665,369994,440000,587330};
static double level(double f,unsigned n){
    double x=0,y=0;
    for(unsigned i=0;i<n;++i){
        const double t=6.283185307179586*f*i/BG_WIND_RATE,h=.5-.5*cos(6.283185307179586*i/n);
        const int v=bg_wind_tick(&w).out1;assert(abs(v)<=16383);
        x+=v*h*cos(t);y+=v*h*sin(t);
    }
    return 4*hypot(x,y)/n;
}
static int bowed(unsigned m){return m==BG_VIOLIN||m==BG_VIOLA||m==BG_CELLO||m==BG_CONTRABASS;}
int main(void){
    assert(bg_wind_init(&w,BG_WIND_RATE)&&bg_wind_init(&plain,BG_WIND_RATE));
    /* Winds stay monophonic; a bad pitch changes nothing. */
    assert(bg_wind_note(&w,220000)&&bg_wind_note(&w,330000)&&bg_wind_notes(&w)==1);
    assert(!bg_wind_note(&w,0)&&w.pitch_millihz==330000);
    for(unsigned m=BG_WIND_MODELS;m<BG_MODEL_COUNT;++m){
        /* Handing over a ringing string must not change its sound. The next
         * stroke has zero strength, so only the old note is heard. */
        assert(bg_wind_select(&w,m)&&bg_wind_select(&plain,m));
        bg_wind_controls(&w,23500,16384,1);bg_wind_controls(&plain,23500,16384,1);
        assert(bg_wind_pitch(&w,chord[0])&&bg_wind_pitch(&plain,chord[0]));
        double error=0,energy=0;int step=0,usual=0,last=0;
        for(unsigned n=0;n<28800;++n){const int v=bg_wind_tick(&w).out1;(void)bg_wind_tick(&plain);if(n>19200&&abs(v-last)>usual)usual=abs(v-last);last=v;}
        bg_wind_controls(&w,0,16384,1);bg_wind_controls(&plain,0,16384,!bowed(m));
        assert(bg_wind_note(&w,chord[3])&&bg_wind_notes(&w)==2);
        for(unsigned n=0;n<19200;++n){
            const int a=bg_wind_tick(&w).out1,b=bg_wind_tick(&plain).out1;
            if(n<64&&abs(a-last)>step)step=abs(a-last);
            last=a;
            if(n>480){error+=(double)(a-b)*(a-b);energy+=(double)b*b;}
        }
        const double change=sqrt(error/energy);
        /* Five notes 120 ms apart, all present in the mix. */
        assert(bg_wind_select(&w,m));bg_wind_controls(&w,23500,16384,1);
        double least=1e9;
        for(unsigned k=0;k<5;++k){assert(bg_wind_note(&w,chord[k]));for(unsigned n=0;n<5760;++n)assert(abs(bg_wind_tick(&w).out1)<=16383);}
        const unsigned notes=bg_wind_notes(&w);
        const bg_wind keep=w;
        for(unsigned k=0;k<5;++k){w=keep;w.mesh.pool=w.arena;const double v=level(chord[k]*.001,19200);if(v<least)least=v;}
        assert(notes==5);
        /* A sixth note replaces the quietest. */
        assert(bg_wind_note(&w,chord[5])&&bg_wind_notes(&w)==5);
        if(bowed(m))bg_wind_controls(&w,23500,16384,0);
        for(unsigned n=0;n<BG_WIND_RATE*40u;++n)(void)bg_wind_tick(&w);
        int rest=0;for(unsigned n=0;n<9600;++n){const int v=abs(bg_wind_tick(&w).out1);if(v>rest)rest=v;}
        printf("%-20s hand-over change %.3f, step %d (usual %d), weakest of five %.0f, rest %d, notes left %u\n",
               bg_wind_info(m)->name,change,step,usual,least,rest,bg_wind_notes(&w));
        assert(step<=usual+usual/2&&least>100&&rest<=24&&bg_wind_notes(&w)==1);
        /* Bowed tails ring longer by design: the crossed string is left open. */
        /* The bowl keeps its modes, but its air cavity and level follow the new note. */
        /* Cross modulation has one partner for all notes, tuned to the newest. */
        assert(change<(bowed(m)?.7:m==BG_SINGING_BOWL?1.:m==BG_MANDOLIN?.6:.3));
    }
    printf("Overlap tests passed; %zu bytes of state.\n",sizeof w);
}
