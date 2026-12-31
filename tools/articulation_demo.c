/* SPDX-License-Identifier: GPL-3.0-only
 * One isolated stroke per model, stereo PCM16, 96 kHz, two seconds each.
 * Render with the same host driver on both revisions for comparison. */
#include "../core/wind.h"
#include <stdio.h>
static bg_wind w;
int main(void){
    for(unsigned m=0;m<BG_ALL_MODELS;m++){
        bg_panel p;
        bg_panel_center(&p);
        p.alive=1;
        if(!bg_wind_init(&w,BG_WIND_RATE))return 1;
        bg_wind_panel(&w,&p);
        if(!bg_wind_select(&w,m)||!bg_wind_note(&w,bg_wind_info(m)->pitch_millihz))return 2;
        for(unsigned n=0;n<2*BG_WIND_RATE;n++){
            if(n==BG_WIND_RATE*3/2)w.gate=0;
            const bg_frame f=bg_wind_tick(&w);
            fwrite(&f.out1,2,1,stdout);
            fwrite(&f.out2,2,1,stdout);
        }
    }
    return ferror(stdout);
}
