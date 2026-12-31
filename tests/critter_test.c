/* SPDX-License-Identifier: GPL-3.0-only
 * The creatures: on the clock of the display, never out of tune, about as loud. */
#include "../ui/vector_display.h"
#include "../core/wind.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static bg_wind w;static bg_ui ui;
static double play(unsigned m,int alive,double *change){
    static float level[2][60];double sum=0;
    bg_panel p;bg_panel_center(&p);p.alive=(uint8_t)alive;
    assert(bg_wind_init(&w,96000)&&bg_wind_select(&w,m));bg_wind_panel(&w,&p);w.gate=1;assert(bg_wind_note(&w,146832));
    const uint32_t step=w.step;
    for(unsigned n=0;n<60;++n){
        double e=0,edge=0,was=0;
        for(unsigned i=0;i<4800;++i){const double x=bg_wind_tick(&w).out1;assert(fabs(x)<=16400);e+=x*x;edge+=(x-was)*(x-was);was=x;}
        assert(w.step==step);sum+=e;level[alive][n]=(float)(log2(e+1e4)+log2(edge+1e4));
    }
    *change=0;if(alive)for(unsigned n=0;n<60;++n)*change+=fabs((double)(level[1][n]-level[0][n]))/60;
    return 10*log10(sum);
}
int main(void){
    for(unsigned m=0;m<BG_ALL_MODELS;++m){
        for(unsigned i=0;i<BG_MOVES;++i){ /* nothing here may bend a note */
            const bg_move *v=&bg_critters[m].move[i];if(v->kind==BG_STILL||v->target==BG_LOUD)continue;
            if(m>=BG_MODEL_COUNT)assert(v->target<BG_S_COUNT&&v->target!=BG_S_GLIDE&&v->target!=BG_S_STIFF&&v->target!=BG_S_LOAD);
            else assert(v->target<=BG_P_CHIFF&&v->target!=BG_P_STIFF&&v->target!=BG_P_ALLOY&&v->target!=BG_P_PD&&(v->target!=BG_P_SPLIT||m==BG_SINGING_BOWL));
        }
        double none,change;const double bare=play(m,0,&none),alive=play(m,1,&change);
        printf("%-12s %+.1f dB, moves %.2f\n",bg_wind_info(m)->name,alive-bare,change);
        assert(fabs(alive-bare)<4&&change>.03);
    }
    /* The clock of the drawings: silent, and as loud as it gets. */
    for(unsigned m=0;m<BG_ALL_MODELS;++m)for(unsigned loud=0;loud<2;++loud){
        if(bg_tempo[m][0]<=BG_PLANT)continue;        /* a plant only sounds as if it moves */
        bg_ui_input in;memset(&in,0,sizeof in);in.model=(uint8_t)m;in.energy=loud?16384:0;bg_ui_init(&ui);
        bg_critter c;bg_critter_clear(&c);
        for(unsigned n=0;n<60;++n){bg_ui_begin(&ui,&in,32);for(unsigned i=0;i<48;++i)(void)bg_critter_step(&c,m,loud?8192:0);}
        const double a=ui.turn,off=(int16_t)((c.clock>>16)-ui.turn); /* the clock starts again after a turn */
        printf("%s: display %.0f, clock %+.0f\n",bg_wind_info(m)->name,a,off);assert(fabs(off)<a*.06);
    }
    /* A heart answers itself once, sooner when it is played faster. */
    int before=0;
    for(unsigned gap=3000;gap>=300;gap/=3){
        bg_critter c;bg_critter_clear(&c);int beats=0,when=0;
        for(unsigned k=0;k<3;++k){bg_critter_touch(&c,BG_MODEL_COUNT,24000);beats=0;
            for(unsigned i=0;i<gap;++i){const int32_t f=bg_critter_step(&c,BG_MODEL_COUNT,4000);if(f){++beats;when=(int)i;assert(f<24000&&f>8000);}}}
        printf("heart every %u ms: dub after %d ms\n",gap*2/3,when*2/3);assert(beats==1&&(!before||when<before));before=when;
    }
    return 0;
}
