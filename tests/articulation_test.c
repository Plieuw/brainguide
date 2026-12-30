/* SPDX-License-Identifier: GPL-3.0-only */
#include "../core/wind.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

/* Replay the same deterministic stroke with just the two envelopes muted.
 * Reinitialize rather than copying pointers into the vector delay pool. */
static bg_wind w;
static int16_t dry[48000];
static long long play(unsigned model,int muted){
    bg_panel p;
    bg_panel_center(&p);
    p.alive=1;
    assert(bg_wind_init(&w,BG_WIND_RATE));
    bg_wind_panel(&w,&p);
    assert(bg_wind_select(&w,model));
    assert(!w.contact&&!w.residue);
    assert(bg_wind_note(&w,bg_wind_info(model)->pitch_millihz));
    const uint32_t step=w.step;
    long long delta=0;
    for(unsigned n=0;n<48000;n++){
        const bg_frame f=bg_wind_tick(&w);
        assert(w.step==step && abs(f.out1)<=16383 && abs(f.out2)<=16383);
        if(!n)assert(w.contact==BG_NATURAL&&w.residue==w.contact);
        if(muted){
            w.contact=w.residue=0;
            dry[n]=f.out1;
        }else{
            assert(w.residue>=w.contact&&w.contact>=0);
            delta+=abs(f.out1-dry[n]);
            if(n==4800)assert(w.residue>w.contact);
        }
    }
    assert(bg_wind_select(&w,(model+1)%BG_ALL_MODELS));
    assert(!w.contact&&!w.residue);
    return delta;
}
static void links(void){
    bg_panel p;
    bg_panel_center(&p);
    p.alive=1;
    unsigned count=0;
    for(unsigned m=0;m<BG_ALL_MODELS;m++){
        assert(bg_wind_init(&w,BG_WIND_RATE));
        bg_wind_panel(&w,&p);
        assert(bg_wind_select(&w,m));
        assert(!w.link_phase&&!w.link_step&&!w.link_depth);
        for(unsigned n=0;n<8192;n++)bg_wind_tick(&w);
        if(!w.link_depth)continue;
        ++count;
        const int32_t depth=w.link_depth;
        assert(depth>0&&depth<32768&&w.link_step);
        const uint32_t step=w.link_step,base=w.step;
        assert(bg_wind_glide(&w,w.pitch_millihz*3/2,50));
        for(unsigned n=0;n<8192;n++)bg_wind_tick(&w);
        assert(w.link_step>step);
        const uint32_t expected=(uint32_t)((uint64_t)step*w.step/base);
        assert(abs((int32_t)w.link_step-(int32_t)expected)<=2);
        w.thrift=2;
        for(unsigned n=0;n<8192;n++)bg_wind_tick(&w);
        assert(!w.link_depth);
        assert(bg_wind_select(&w,(m+1)%BG_ALL_MODELS));
        assert(!w.link_phase&&!w.link_step&&!w.link_depth);
    }
    assert(count==14);
}
int main(void){
    links();
    for(unsigned m=0;m<BG_ALL_MODELS;m++){
        play(m,1);
        const long long delta=play(m,0);
        printf("%s %lld\n",bg_wind_info(m)->name,delta);
        assert(delta>0);
    }
}
