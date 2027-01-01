/* SPDX-License-Identifier: GPL-3.0-only
 * Compare the same gestures across builds, including the first second
 * after gate-off. See docs/feedback-038.md for the build command. */
#include "core/wind.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static bg_wind w;
int main(void){
    const int rate=BG_WIND_RATE;
    puts("model,return_rms,output_rms,return_peak,output_rail_samples,tail_rms");
    for(unsigned m=0;m<BG_ALL_MODELS;++m){
        double output=0,feedback=0,tail=0;
        int peak=0,rails=0;
        for(unsigned j=0;j<2;j++){
            bg_panel p;bg_panel_center(&p);p.alive=1;p.level=30000;
            p.knob[0]=j?31000:1500;p.knob[1]=30000;
            p.knob[2]=31000;p.knob[3]=j?30000:-30000;
            assert(bg_wind_init(&w,rate)&&bg_wind_select(&w,m));
            bg_wind_panel(&w,&p);
            assert(bg_wind_note(&w,bg_wind_info(m)->pitch_millihz));
            for(int n=0;n<2*rate;n++){
                if(n==rate)bg_wind_controls(&w,0,16384,0);
                const bg_frame f=bg_wind_tick(&w);
                const int a=abs(f.out1),b=abs(w.warp.returned);
                assert(a<=16383&&abs(f.out2)<=16383);
                if(n<rate){
                    feedback+=(double)b*b;output+=(double)a*a;
                    if(b>peak)peak=b;
                    if(a==16383)++rails;
                }
                if(n>=2*rate-rate/10)tail+=(double)a*a;
            }
        }
        printf("%s,%.2f,%.2f,%d,%d,%.2f\n",bg_wind_info(m)->name,
               sqrt(feedback/(2*rate)),sqrt(output/(2*rate)),peak,rails,sqrt(tail/(rate/5)));
    }
}
