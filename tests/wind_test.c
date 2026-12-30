#include "../core/wind.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
static bg_wind w;
int main(void){
    const double PI=3.14159265358979323846;
    assert(bg_wind_init(&w,BG_WIND_RATE));
    printf("Wind state %zu bytes; ten shared model presets.\n",sizeof w);
    double signatures[BG_WIND_MODELS];
    for(unsigned m=0;m<BG_WIND_MODELS;++m){
        const bg_wind_preset *p=bg_wind_info(m);assert(p);
        assert(bg_wind_select(&w,m));
        bg_wind_controls(&w,23500,16384,1);
        for(unsigned n=0;n<48000;++n)(void)bg_wind_tick(&w);
        double sq=0,sqwet=0,dc=0,c1=0,s1=0,c3=0,s3=0;
        int peak=0;unsigned distinct=0;
        for(unsigned n=0;n<96000;++n){
            bg_frame f=bg_wind_tick(&w);
            assert(abs((int)f.out1)<=16384);
            if(abs((int)f.out1)>peak)peak=abs((int)f.out1);
            distinct+=f.out1!=f.out2;
            sq+=(double)f.out1*f.out1;sqwet+=(double)f.out2*f.out2;dc+=f.out1;
            double t=2*PI*(p->pitch_millihz*.001)*n/96000;
            c1+=f.out1*cos(t);s1+=f.out1*sin(t);c3+=f.out1*cos(3*t);s3+=f.out1*sin(3*t);
        }
        double rms=sqrt(sq/96000),fundamental=hypot(c1,s1)/48000;
        double harmonic=hypot(c3,s3)/48000;
        double ratio=sqrt(sqwet/sq);
        /* Bright voices have a lower RMS at a higher crest factor. */
        assert(rms>2000 && rms<7500 && peak<=16300 && fabs(dc/96000)<rms*.05);
        assert(fundamental>rms*.3 && distinct>88000);
        assert(fabs(ratio-1)<.06); /* each output has its own ceiling */
        signatures[m]=harmonic/fundamental;
        printf("%2u %-18s %7.2f Hz RMS %7.1f peak %5d H3/H1 %.3f AP gain %.4f\n",m+1,p->name,p->pitch_millihz*.001,rms,peak,signatures[m],ratio);
        bg_wind_controls(&w,23500,16384,0);
        for(unsigned n=0;n<192000;++n)(void)bg_wind_tick(&w);
        double tail=0;for(unsigned n=0;n<9600;++n){bg_frame f=bg_wind_tick(&w);tail+=(double)f.out1*f.out1;}
        assert(sqrt(tail/9600)<rms*.025+10);
    }
    /* Distinct brass vs reeds vs air jet, and two explicitly coupled models. */
    assert(fabs(signatures[BG_TRUMPET]-signatures[BG_CLARINET])>.01);
    assert(bg_wind_info(BG_BRASS_REED)->secondary && bg_wind_info(BG_BREATH_PRISM)->secondary);
    assert(!bg_wind_select(&w,BG_ALL_MODELS));
    assert(!bg_wind_pitch(&w,0));assert(!bg_wind_pitch(&w,UINT32_MAX));
    for(unsigned m=0;m<BG_WIND_MODELS;++m){
        assert(bg_wind_select(&w,m));assert(bg_wind_pitch(&w,110000));bg_wind_controls(&w,32767,32767,1);
        for(unsigned n=0;n<96000;++n)(void)bg_wind_tick(&w);
        assert(bg_wind_pitch(&w,880000));bg_wind_controls(&w,32767,0,1);
        for(unsigned n=0;n<96000;++n)(void)bg_wind_tick(&w);
    }
    puts("Wind model tests passed.");
}
