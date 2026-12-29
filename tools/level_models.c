/* SPDX-License-Identifier: GPL-3.0-only
 * Host only: one second of every model at C1 to C7, 16-bit mono, to stdout.
 * Unused notes (outside a model's range) are silent. With any argument: C3 and
 * C4 (solids: natural note, a fifth up) at natural force, halfway past it and
 * at the end. See level_models.py. */
#include "../core/wind.h"
#include <stdio.h>
static bg_wind w;
static void past(void){
    static const int16_t force[3]={BG_NATURAL,28133,32767};
    for(unsigned m=0;m<BG_ALL_MODELS;++m)for(unsigned k=0;k<2u;++k)for(unsigned l=0;l<3u;++l){
        const uint32_t f=m<BG_MODEL_COUNT?(130813u<<k):bg_wind_info(m)->pitch_millihz*(2u+k)/2u;
        bg_panel p;bg_panel_center(&p);p.level=force[l];
        bg_wind_init(&w,48000);bg_wind_panel(&w,&p);bg_wind_select(&w,m);
        const int ok=bg_wind_fits(&w,f)&&bg_wind_note(&w,f);
        for(unsigned i=0;i<48000u;++i){const int16_t x=ok?bg_wind_tick(&w).out1:0;fwrite(&x,2,1,stdout);}
    }
}
int main(int argc,char **argv){
    (void)argv;if(argc>1){past();return 0;}
    for(unsigned m=0;m<BG_ALL_MODELS;++m)for(unsigned k=0;k<7u;++k){
        const uint32_t f=32703u<<k;
        bg_wind_init(&w,48000);bg_wind_select(&w,m);
        const int ok=bg_wind_fits(&w,f)&&bg_wind_note(&w,f)&&w.pitch_millihz==f;
        for(unsigned i=0;i<48000u;++i){const int16_t x=ok?bg_wind_tick(&w).out1:0;fwrite(&x,2,1,stdout);}
    }
    return 0;
}
