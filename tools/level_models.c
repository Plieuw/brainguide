/* SPDX-License-Identifier: GPL-3.0-only
 * Host only: one second of every model at C1 to C7, 16-bit mono, to stdout.
 * Unused notes (outside a model's range) are silent. See level_models.py. */
#include "../core/wind.h"
#include <stdio.h>
static bg_wind w;
int main(void){
    for(unsigned m=0;m<BG_ALL_MODELS;++m)for(unsigned k=0;k<7u;++k){
        const uint32_t f=32703u<<k;
        bg_wind_init(&w,48000);bg_wind_select(&w,m);
        const int ok=bg_wind_fits(&w,f)&&bg_wind_note(&w,f)&&w.pitch_millihz==f;
        for(unsigned i=0;i<48000u;++i){const int16_t x=ok?bg_wind_tick(&w).out1:0;fwrite(&x,2,1,stdout);}
    }
    return 0;
}
