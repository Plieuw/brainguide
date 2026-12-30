/* SPDX-License-Identifier: GPL-3.0-only
 * Host only: what a quickly turned knob adds. Every model and knob, once turned to and
 * fro three times a second and then at five places standing still. Models argv[1] up to
 * argv[2], to stdout at 48 kHz. Read by tweak.py. */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include "core/wind.h"
static bg_wind w;static int16_t x[24576];
int main(int c,char**v){
    (void)c;
    for(int m=atoi(v[1]);m<atoi(v[2]);m++)for(int k=0;k<4;k++)for(int s=0;s<6;s++){
        bg_wind_init(&w,96000);bg_panel p;bg_panel_center(&p);p.alive=1;bg_wind_select(&w,m);
        double y=s?(s-3)*.35:0;int n=0;
        for(int i=-4800;i<24576;i++){
            if(!(i%32)){
                if(!s)y=.7*sin(6.2831853*3*i/48000.);
                p.knob[k]=(int16_t)(k==3?y*32767:16384+y*16383);bg_wind_panel(&w,&p);
                if(n++==0&&!bg_wind_note(&w,293665))return 3;
            }
            const int a=bg_wind_tick(&w).out1,b=bg_wind_tick(&w).out1;if(i>=0)x[i]=(int16_t)((a+b)/2);
        }
        fwrite(x,2,24576,stdout);
    }
    return 0;
}
