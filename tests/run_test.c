/* SPDX-License-Identifier: GPL-3.0-only */
#include "../core/wind.h"
#include <assert.h>
#include <stdio.h>

/* Compare the module's block API with the single-sample reference.
 * Uneven calls put control changes on both sides of the half-rate clock. */
static bg_wind block,scalar;
static bg_space room[2];
static void start(bg_wind *w,bg_space *r,unsigned m,const bg_panel *p){
    assert(bg_wind_init(w,BG_WIND_RATE));
    bg_space_init(r);
    w->space=r;
    bg_wind_panel(w,p);
    assert(bg_wind_select(w,m));
    bg_space_set(r,12000,9000,8000,12000);
    assert(bg_wind_note(w,bg_wind_info(m)->pitch_millihz));
}
int main(void){
    static const unsigned sizes[]={1,63,64,65,127,2,129,31};
    bg_frame samples[129];
    for(unsigned m=0;m<BG_ALL_MODELS;m++){
        bg_panel p;bg_panel_center(&p);p.alive=1;
        start(&block,&room[0],m,&p);start(&scalar,&room[1],m,&p);
        for(unsigned j=0;j<320;j++){
            const unsigned n=sizes[j%8];
            p.knob[BG_KNOB_TIMBRE]=(int16_t)((j*371u)&32767u);
            p.knob[BG_KNOB_MORPH]=(int16_t)((j*151u)&32767u);
            p.knob[BG_KNOB_BITE]=(int16_t)((int32_t)((j*997u)&65535u)-32768);
            p.level=(int16_t)(19000+(j*191u)%13768);
            bg_wind_panel(&block,&p);bg_wind_panel(&scalar,&p);
            if(j==81) {bg_wind_retrigger(&block);bg_wind_retrigger(&scalar);}
            if(j==148||j==156)block.thrift=scalar.thrift=j==148;
            if(j==240){
                bg_wind_controls(&block,0,16384,0);
                bg_wind_controls(&scalar,0,16384,0);
            }
            bg_wind_run(&block,samples,n);
            for(unsigned i=0;i<n;i++){
                const bg_frame f=bg_wind_tick(&scalar);
                if(f.out1!=samples[i].out1||f.out2!=samples[i].out2){
                    fprintf(stderr,"%s diverged in block %u at %u\n",bg_wind_info(m)->name,j,i);
                    return 1;
                }
            }
#ifdef BG_CAPTURE
            assert(fwrite(samples,sizeof *samples,n,stdout)==n);
#endif
        }
    }
#ifndef BG_CAPTURE
    puts("Block and scalar outputs match across all models.");
#endif
    return 0;
}
