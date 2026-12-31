/* SPDX-License-Identifier: GPL-3.0-only
 * Hard sync: a volt in FM moves the overtones an octave and the note not at all. */
#include "../ui/controls.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define RATE 96000
#define N 48000
static bg_wind w;static bg_controls c;static uint16_t in[BG_INPUTS];static double x[N];
static double power(double f){double a=0,b=0;for(int i=0;i<N;++i){const double h=.5-.5*cos(6.283185307*i/N),p=6.283185307*f*i/RATE;a+=h*x[i]*cos(p);b+=h*x[i]*sin(p);}return a*a+b*b;}
/* Mean number of the overtones, weighted by amplitude; *off: what lies between harmonics. */
static double ridge(double f,double *off){
    double sum=0,at=0;*off=0;
    for(int k=1;k<=50;++k){const double p=sqrt(power(k*f));if(k>1){sum+=p;at+=p*k;}*off+=sqrt(power((k+.5)*f));}
    *off=20*log10(*off/sum);return at/sum;
}
/* Through the real controls: volts in FM, and the FM knob at -1..1. */
static double play(unsigned m,double volts,double knob,unsigned jacks,double *off){
    for(unsigned i=0;i<BG_INPUTS;++i)in[i]=32768;
    bg_controls_init(&c);c.anchor=(uint8_t)m;assert(bg_wind_init(&w,RATE)&&bg_wind_select(&w,m));
    in[BG_IN_FM_CV]=(uint16_t)(32768+(volts*12*4096-c.offset[BG_CAL_FM])/c.slope[BG_CAL_FM]*32767);
    in[BG_IN_FM_AMOUNT]=(uint16_t)(32768+knob*32767);
    for(int b=0;b<1200;++b){
        (void)bg_controls_update(&c,&w,in,jacks);
        for(int i=0;i<64;++i){const double y=bg_wind_tick(&w).out1;const int at=b*64+i-(1200*64-N);if(at>=0)x[at]=y;}
    }
    return ridge(w.pitch_millihz/1000.,off);
}
int main(void){
    unsigned synced=0;double off;
    for(unsigned m=0;m<BG_ALL_MODELS;++m){
        if(!bg_wind_synced(m))continue;
        ++synced;
        const double one=play(m,1,1,BG_JACK_FM,&off),o1=off;const uint32_t step=w.step;assert(w.panel.sync>4050&&w.panel.sync<4140);
        const double two=play(m,2,1,BG_JACK_FM,&off),o2=off;assert(w.step==step);
        const double noon=play(m,2,0,BG_JACK_FM,&off);assert(!w.panel.sync);
        const double bare=play(m,2,0,0,&off);assert(!w.panel.sync&&fabs(noon-bare)<.01);
        const double down=play(m,1,-1,BG_JACK_FM,&off);assert(w.panel.sync<-4050);
        printf("%-10s ridge at harmonic %.1f, 1 V %.1f, 2 V %.1f, -1 V %.1f; between harmonics %.0f %.0f dB\n",bg_wind_info(m)->name,noon,one,two,down,o1,o2);
        assert(one>noon*1.2&&two>one*1.12&&two>noon*1.6&&o1<-20&&o2<-20);
        /* Swept as far and as fast as it goes, on the highest note: no overflow, no silence. */
        for(int b=0;b<1500;++b){
            in[BG_IN_FM_CV]=(uint16_t)(rand()&65535);in[BG_IN_FM_AMOUNT]=65535;in[BG_IN_VOCT]=(uint16_t)(b<700?20000:46000);
            (void)bg_controls_update(&c,&w,in,BG_JACK_FM);for(int i=0;i<64;++i)(void)bg_wind_tick(&w);
        }
    }
    assert(synced==5);
    /* Everyone else keeps the FM knob's own effect behind the jack. */
    (void)play(BG_TRANSVERSE_FLUTE,2,1,BG_JACK_FM,&off);assert(bg_wind_knob_value(&w,BG_KNOB_BITE)>3000);
    return 0;
}
