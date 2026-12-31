/* SPDX-License-Identifier: GPL-3.0-only */
#include "../core/wind.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static bg_wind w;
static bg_panel p;
static void play(unsigned ticks){
    bg_wind_panel(&w,&p);
    for(unsigned n=0;n<ticks*64;n++){
        const bg_frame f=bg_wind_tick(&w);
        assert(abs(f.out1)<=16383&&abs(f.out2)<=16383);
    }
}
int main(void){
    for(unsigned m=0;m<BG_ALL_MODELS;m++){
        assert(bg_wind_init(&w,BG_WIND_RATE));
        bg_panel_center(&p);p.alive=1;p.knob[BG_KNOB_MORPH]=0;
        bg_wind_panel(&w,&p);
        assert(bg_wind_select(&w,m));
        assert(bg_wind_note(&w,bg_wind_info(m)->pitch_millihz));
        play(120);assert(!w.section.active);
        const uint32_t lead=w.step;
        p.knob[BG_KNOB_MORPH]=32767;play(240);
        assert(w.step==lead);
        if(m!=BG_FLUGELHORN&&m!=BG_PANFLUTE&&m!=BG_VIOLA&&m!=BG_SINGING_BOWL){
            assert(!w.section.active);continue;
        }
        const bg_player *v=w.section.player;
        assert(w.section.active&&v[0].level&&v[1].level);
        assert((v[2].level!=0)==(m!=BG_FLUGELHORN));
        assert(v[0].step!=v[1].step&&v[0].phase!=v[1].phase);
        assert(w.section.out[0]!=w.section.out[1]);
        if(m!=BG_SINGING_BOWL){
            assert(bg_wind_glide(&w,w.pitch_millihz*3/2,120));
            play(90);assert(w.section.pitch<w.step);
        }
        w.thrift=1;play(2);assert(!w.section.active);
        w.thrift=0;play(20);assert(w.section.active);
        assert(bg_wind_select(&w,BG_TRUMPET));assert(!w.section.active);
    }
    puts("Section controls passed");
    return 0;
}
