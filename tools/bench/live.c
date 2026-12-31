/* SPDX-License-Identifier: GPL-3.0-only
 * Host only: every model played, the live panel on, seven gestures of 1.4 s each,
 * averaged to 48 kHz, to stdout. Models argv[1] up to argv[2]. Read by live.py.
 * 0 long note, 1 the same with the added players away (MORPH left), 2 glissando of an
 * octave, 3 pressure up and down, 4 MORPH up and down, 5 TIMBRE to and fro and turning
 * round halfway, 6 two short notes. The gate falls after 0.9 s. */
#include <stdio.h>
#include <stdlib.h>
#include "core/wind.h"
enum { FRAMES=67200,OFF=43200 };
static bg_wind w;static int16_t x[FRAMES];
int main(int c,char **v){
    (void)c;
    for(int m=atoi(v[1]);m<atoi(v[2]);m++)for(int g=0;g<7;g++){
        bg_wind_init(&w,96000);bg_panel p;bg_panel_center(&p);p.alive=1;
        if(g==1)p.knob[BG_KNOB_MORPH]=0;
        else p.knob[BG_KNOB_MORPH]=g==4?0:26000;
        bg_wind_panel(&w,&p);bg_wind_select(&w,(unsigned)m);
        if(!bg_wind_note(&w,220000))return 3;
        for(int i=0;i<FRAMES;i++){
            if(!(i%32)){
                const int t=i<OFF?i:OFF,up=t<OFF/2?t:OFF-t;    /* there and back */
                if(g==3)p.level=(int16_t)(8000+(int64_t)up*24000*2/OFF);
                if(g==4)p.knob[BG_KNOB_MORPH]=(int16_t)((int64_t)up*32767*2/OFF);
                if(g==5){const int s=i%9600;p.knob[BG_KNOB_TIMBRE]=(int16_t)((s<4800?s:9600-s)*32767/4800);}
                bg_wind_panel(&w,&p);
            }
            if(g==2&&i==9600)bg_wind_glide(&w,440000,400);
            if(i==OFF||(g==6&&i==14400))bg_wind_controls(&w,23500,16384,0);
            if(g==6&&i==21600&&!bg_wind_note(&w,220000))return 3;
            const int a=bg_wind_tick(&w).out1;x[i]=(int16_t)((a+bg_wind_tick(&w).out1)/2);
        }
        fwrite(x,2,FRAMES,stdout);
    }
    return 0;
}
