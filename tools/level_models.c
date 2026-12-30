/* SPDX-License-Identifier: GPL-3.0-only
 * Host only: one second of every model at C1 to C7, 16-bit mono at 48 kHz, to stdout.
 * Arguments: first model, and the one after the last. Unused notes (outside a model's range) are silent. With a third argument: C3 and
 * C4 (solids: natural note, a fifth up) at natural force, halfway past it and
 * at the end. See level_models.py. */
#include "../core/wind.h"
#include <stdio.h>
#include <stdlib.h>
static bg_wind w;
static void write(int ok){ /* the mean of two samples; level_models.py works at half the rate */
    int x=0;for(unsigned i=0;ok&&i<2u;++i)x+=bg_wind_tick(&w).out1;
    const int16_t y=(int16_t)(x/2);fwrite(&y,2,1,stdout);
}
static void past(unsigned m,unsigned end){
    static const int16_t force[3]={BG_NATURAL,28133,32767};
    for(;m<end;++m)for(unsigned k=0;k<2u;++k)for(unsigned l=0;l<3u;++l){
        const uint32_t f=m<BG_MODEL_COUNT?(130813u<<k):bg_wind_info(m)->pitch_millihz*(2u+k)/2u;
        bg_panel p;bg_panel_center(&p);p.level=force[l];
        bg_wind_init(&w,BG_WIND_RATE);bg_wind_panel(&w,&p);bg_wind_select(&w,m);
        const int ok=bg_wind_fits(&w,f)&&bg_wind_note(&w,f);
        for(unsigned i=0;i<BG_WIND_RATE/2u;++i){write(ok);}
    }
}
int main(int argc,char **argv){
    if(argc<3)return 2;
    unsigned m=(unsigned)atoi(argv[1]);const unsigned end=(unsigned)atoi(argv[2]);
    if(end>BG_ALL_MODELS)return 2;
    if(argc>3){past(m,end);return 0;}
    for(;m<end;++m)for(unsigned k=0;k<7u;++k){
        const uint32_t f=32703u<<k;
        bg_wind_init(&w,BG_WIND_RATE);bg_wind_select(&w,m);
        const int ok=bg_wind_fits(&w,f)&&bg_wind_note(&w,f)&&w.pitch_millihz==f;
        for(unsigned i=0;i<BG_WIND_RATE/2u;++i){write(ok);}
    }
    return 0;
}
