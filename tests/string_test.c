/* SPDX-License-Identifier: GPL-3.0-only */
#include "../core/wind.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
static bg_wind w;
static int16_t samples[192000];
static int bowed(unsigned m){
    return m==BG_VIOLIN||m==BG_CELLO||m==BG_CONTRABASS||m==BG_VIOLA;
}
static double amplitude(double f){
    double x=0,y=0;
    for(unsigned n=4800;n<28800;++n){
        double t=6.283185307179586*f*n/BG_WIND_RATE;
        x+=samples[n]*cos(t);y+=samples[n]*sin(t);
    }
    return hypot(x,y)/12000;
}
static double window(unsigned n){
    double e=0;
    for(unsigned i=0;i<n;++i){bg_frame f=bg_wind_tick(&w);assert(abs(f.out1)<=16383&&abs(f.out2)<=32767);e+=(double)f.out1*f.out1;}
    return sqrt(e/n);
}
int main(void){
    assert(bg_wind_init(&w,BG_WIND_RATE));
    assert(!bg_wind_select(&w,BG_ALL_MODELS));
    for(unsigned m=BG_WIND_MODELS;m<BG_MODEL_COUNT;++m){
        const bg_wind_preset *p=bg_wind_info(m);assert(p&&bg_wind_select(&w,m));
        bg_wind_controls(&w,23500,16384,1);
        double e[4]={0},wet=0;int peak=0,different=0;
        for(unsigned n=0;n<192000;++n){
            bg_frame f=bg_wind_tick(&w);samples[n]=f.out1;
            e[n/48000]+=(double)f.out1*f.out1;
            if(n<48000)wet+=(double)f.out2*f.out2;
            if(abs(f.out1)>peak)peak=abs(f.out1);
            different+=f.out1!=f.out2;
        }
        const double a=sqrt(e[0]/48000),tail=sqrt(e[3]/48000);
        const double f=p->pitch_millihz*.001;
        /* Real oscillation, headroom and phase-only stereo. */
        assert(a>700&&peak<16000&&different>12000);
        assert(fabs(sqrt(wet/e[0])-1)<(w.open.count?.1:.025)); /* open strings lean to one side each */
        assert(amplitude(f)>500);
        if(m==BG_HOLLYWOOD_BOOMBASS)assert(amplitude(f/2)>500);
        if(m==BG_GRAVITY_HARP)assert(amplitude(f*2/3)>200);
        if(bowed(m)){
            {const double own=tail*268435456./w.trim;assert(own>2500&&own<7500);} /* before the last gain, that evens the models */
            bg_wind_controls(&w,23500,16384,0);
            (void)window(96000);assert(window(48000)<(w.open.count?300:100)); /* those ring on for a while */
        }else{
            /* The bowl must keep ringing; plucked strings must have decayed. */
            if(m==BG_SINGING_BOWL)assert(tail>a*.2&&tail<a);
            else assert(tail<a*.16);
            bg_wind_retrigger(&w);assert(window(24000)>700);
        }
        printf("%-20s %.2f Hz RMS %.0f -> %.0f, peak %d, AP %.4f\n",p->name,f,a,tail,peak,sqrt(wet/e[0]));
        /* Design-range controls, pitches and closed/open gate transitions. */
        for(unsigned j=0;j<3;++j){
            assert(bg_wind_pitch(&w,(uint32_t[]){110000,880000,4000000}[j]));
            bg_wind_controls(&w,32767,32767,1);bg_wind_retrigger(&w);(void)window(24000);
            bg_wind_controls(&w,0,0,0);(void)window(4800);
        }
        assert(!bg_wind_pitch(&w,0)&&!bg_wind_pitch(&w,4000001));
    }
    printf("String bank: 10 models, excitation, decay, pitch energy, phase path and control range passed (%zu bytes model state).\n",sizeof w);
}
