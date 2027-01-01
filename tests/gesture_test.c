/* SPDX-License-Identifier: GPL-3.0-only */
#include "../core/wind.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static bg_wind w;
static bg_panel p;
static void run(unsigned ticks){
    bg_wind_panel(&w,&p);
    for(unsigned n=0;n<64*ticks;n++){
        const bg_frame f=bg_wind_tick(&w);
        assert(abs(f.out1)<=16383&&abs(f.out2)<=16383);
    }
}
static void start(unsigned model){
    bg_panel_center(&p);p.alive=1;
    assert(bg_wind_init(&w,BG_WIND_RATE));
    bg_wind_panel(&w,&p);
    assert(bg_wind_select(&w,model));
    assert(!w.motion.ready);
    assert(bg_wind_note(&w,bg_wind_info(model)->pitch_millihz));
    run(8);
    assert(w.motion.ready&&!w.motion.edge&&!w.motion.body);
}
int main(void){
    for(unsigned i=0;i<BG_ALL_MODELS;i++){
        start(i);
        const uint32_t step=w.step;
        p.knob[BG_KNOB_TIMBRE]+=40;run(1);
        assert(!w.motion.edge);
        p.knob[BG_KNOB_TIMBRE]+=5000;run(1);
        assert(w.motion.edge>25000);
        p.knob[BG_KNOB_TIMBRE]-=10000;run(1);
        assert(w.motion.edge<0);
        p.patched=1<<BG_KNOB_HARMONICS;run(1); /* plugged in: not a gesture yet */
        for(int j=0;j<80;j++){
            p.cv[BG_KNOB_HARMONICS]=j%2?-31000:31000;
            run(1);
            assert(w.step==step&&(j%2?w.motion.body<0:w.motion.body>0));
        }
        p.level=29900;run(1);assert(w.motion.pressed);
        p.level=(i>=BG_MODEL_COUNT?28000:i==BG_SITAR?25000:26700);
        run(1);assert(w.motion.pressed);
        p.level=22000;run(1);assert(!w.motion.pressed);
        bg_wind_controls(&w,0,16384,0);run(4);
        assert(!w.motion.ready&&!w.motion.edge&&!w.motion.body&&!w.gate);
        assert(bg_wind_select(&w,(i+1)%BG_ALL_MODELS));
        assert(!w.motion.ready);
    }
    start(BG_MANDOLIN);
    p.knob[BG_KNOB_BITE]=32767;
    const int32_t first=w.stroke;
    run(90);assert(w.stroke==-first&&w.tremolo<10);
    const int32_t weak=w.pluck_level;
    run(90);assert(w.stroke==first&&w.pluck_level>weak);
    bg_wind_controls(&w,0,16384,0);run(100);
    assert(!w.tremolo&&w.stroke==first);
    start(BG_RECORDER);
    /* Even with cancelling positions, fast CV and slower hand travel
     * have independent histories. */
    p.knob[BG_KNOB_HARMONICS]+=5000;
    p.cv[BG_KNOB_HARMONICS]=-7662; /* this share of the way left down is as far as the knob went up */
    run(1);assert(abs(bg_wind_knob_value(&w,BG_KNOB_HARMONICS))<4);
    assert(w.motion.body>0&&w.motion.cv[BG_KNOB_HARMONICS]==-7662);
    start(BG_VIOLIN);
    p.level=13000;run(700);
    assert(w.contact<1000);
    p.level=BG_NATURAL;run(1);
    assert(!w.motion.armed&&w.contact>16000&&w.onset>0&&!w.pluck_pending);
    run(40);assert(w.motion.armed);
    assert(bg_wind_glide(&w,550000,100));
    run(75);assert(w.motion.body>0);
    run(100);assert(w.pitch_millihz==550000);
    p.alive=0;run(1);assert(!w.motion.ready);
    /* Jerks: noise and a steady sweep are none, a start and a turn are, whoever makes
     * them; hand and cable against each other do not cancel; a plug is no gesture. */
    for(unsigned i=0;i<BG_ALL_MODELS;i+=3){
        start(i);run(1600);
        for(int j=0;j<300;j++){p.knob[BG_KNOB_TIMBRE]=(int16_t)(16384+rand()%60-30);p.cv[BG_KNOB_HARMONICS]=(int16_t)(rand()%80-40);run(1);assert(w.contact<700);}
        for(int j=0;j<400;j++){p.knob[BG_KNOB_TIMBRE]+=30;run(1);if(j>300)assert(w.contact<700);}
        int32_t top=0;
        for(int j=0;j<20;j++){p.knob[BG_KNOB_TIMBRE]-=900;run(1);if(w.contact>top)top=w.contact;}
        assert(top>4000);
        p.cv[BG_KNOB_HARMONICS]=0;run(1600);
        for(int j=0;j<20;j++){p.knob[BG_KNOB_HARMONICS]+=700;p.cv[BG_KNOB_HARMONICS]-=700;run(1);if(!j)top=0;if(w.contact>top)top=w.contact;}
        assert(top>4000);
        p.knob[BG_KNOB_HARMONICS]=16384;p.cv[BG_KNOB_HARMONICS]=0;run(1600);
        p.cv[BG_KNOB_MORPH]=20000;p.morph_amount=32767;p.patched|=1u<<BG_KNOB_MORPH;run(1);
        assert(w.contact<700);
    }
    start(BG_SITAR);
    run(500);p.level=32000;run(1);
    assert(!w.contact&&!w.pluck_pending);
    puts("Gesture response passed");
    return 0;
}
