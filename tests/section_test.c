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
static void interactions(void){
    static const unsigned models[]={BG_TRUMPET,BG_FLUGELHORN,BG_TUBA,BG_CONTRABASS,
        BG_VIOLIN,BG_VIOLA,BG_RECORDER,BG_PANFLUTE,BG_TAM_TAM,BG_SITAR,BG_MANDOLIN,BG_GRAVITY_HARP};
    for(unsigned i=0;i<sizeof models/sizeof *models;i++){
        const unsigned m=models[i];
        assert(bg_wind_init(&w,BG_WIND_RATE));
        bg_panel_center(&p);p.alive=1;p.level=29000;
        p.knob[BG_KNOB_TIMBRE]=26000;
        bg_wind_panel(&w,&p);
        assert(bg_wind_select(&w,m));
        assert(bg_wind_note(&w,bg_wind_info(m)->pitch_millihz));
        const uint32_t step=w.step;
        int moved=0;
        for(unsigned j=0;j<320;j++){
            play(1);
            assert(w.step==step);
            if(i<6)moved|=w.pull!=0;
            else moved|=w.exchange!=0;
        }
        if(!moved)fprintf(stderr,"No interaction on %s\n",bg_wind_info(m)->name);
        assert(moved);
        w.thrift=1;play(3);
        assert(!w.exchange&&!w.pull);
        w.thrift=0;play(40);
        assert(bg_wind_select(&w,BG_TOM));
        assert(!w.exchange&&!w.pull);
    }
}
int main(void){
    interactions();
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
        if(m==BG_TUBA){
            assert(w.throat);
            /* a1^2 / a2 is proportional to cos^2(theta), independent of
             * bandwidth. The two lowest formants must move in opposite directions. */
            p.knob[BG_KNOB_TIMBRE]=0;play(420);
            const bg_resonator first=w.body[0],second=w.body[1];
            p.knob[BG_KNOB_TIMBRE]=32767;play(420);
            assert((int64_t)first.a1*first.a1/first.a2>
                   (int64_t)w.body[0].a1*w.body[0].a1/w.body[0].a2);
            assert((int64_t)second.a1*second.a1/second.a2<
                   (int64_t)w.body[1].a1*w.body[1].a1/w.body[1].a2);
        }
        if(m==BG_MANDOLIN||m==BG_VIOLIN||m==BG_CELLO||m==BG_CONTRABASS){
            const int32_t direction=w.stroke;
            assert(direction!=0&&bg_wind_note(&w,w.pitch_millihz));
            play(1);assert(w.stroke==-direction);
            if(m==BG_MANDOLIN)assert(w.pluck_remaining[0]>w.pluck_remaining[1]);
        }
        if(m==BG_CONTRABASS||m==BG_MANDOLIN||m==BG_STEEL_SHEET){
            const bg_player *v=w.section.player;
            if(m==BG_STEEL_SHEET)assert(bg_wind_note(&w,w.pitch_millihz));
            play(60);
            assert(w.section.active&&v[0].level);
            if(m==BG_CONTRABASS)assert(v[0].step!=w.step*2u&&!v[1].level);
            else{
                assert(v[1].level&&v[2].level&&v[1].step!=v[2].step);
                if(m==BG_MANDOLIN)assert(v[0].beat!=v[1].beat);
            }
            w.thrift=1;play(2);assert(!w.section.active);
            continue;
        }
        if(m!=BG_FLUGELHORN&&m!=BG_PANFLUTE&&m!=BG_VIOLA&&m!=BG_SINGING_BOWL){
            assert(!w.section.active);continue;
        }
        const bg_player *v=w.section.player;
        assert(w.section.active&&v[0].level&&v[1].level);
        assert((v[2].level!=0)==(m!=BG_FLUGELHORN));
        assert(v[0].step!=v[1].step);
        if(m==BG_SINGING_BOWL){
            assert(v[0].y!=v[1].y&&v[0].cosine!=v[1].cosine);
            /* Isolate a single mode. Neighbours must acquire energy without
             * a new excitation, then all three must die away. */
            w.section.player[0].x=1000000;
            w.section.player[1].x=w.section.player[1].y=0;
            w.section.player[2].x=w.section.player[2].y=0;
            play(3);assert(v[1].level>0);
            play(6000);assert(!w.section.active);
            assert(bg_wind_note(&w,bg_wind_info(m)->pitch_millihz));
            play(40);assert(w.section.active);
        }else assert(v[0].phase!=v[1].phase);
        assert(w.section.out[0]!=w.section.out[1]);
        if(m!=BG_SINGING_BOWL){
            assert(bg_wind_glide(&w,w.pitch_millihz*3/2,120));
            play(90);assert(w.section.pitch<w.step);
        }
        if(m!=BG_SINGING_BOWL){
            /* Everybody comes in and leaves alone: once the lead is gone they still sound,
             * each for a time of its own, and then it is quiet. */
            bg_wind_controls(&w,BG_NATURAL,16384,0);play(130);
            assert(w.section.active&&v[0].level&&v[1].level>v[0].level/2&&v[0].impulse<v[1].impulse);
            play(3600);assert(!w.section.active);
            bg_wind_controls(&w,BG_NATURAL,16384,1);assert(bg_wind_note(&w,w.pitch_millihz));play(260);
        }
        w.thrift=1;play(2);assert(!w.section.active);
        w.thrift=0;play(m==BG_SINGING_BOWL?20:200);assert(w.section.active);
        assert(bg_wind_select(&w,BG_TRUMPET));assert(!w.section.active);
    }
    puts("Section controls passed");
    return 0;
}
