/* SPDX-License-Identifier: GPL-3.0-only */
#include "../core/wind.h"
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
static bg_wind w, reference;
static uint32_t running_pitch(const bg_wind *a){
    return (uint32_t)(((uint64_t)a->step*a->rate*1000u+(UINT64_C(1)<<31))>>32);
}
static int is_pluck(unsigned m){
    return m==BG_GUITAR||m==BG_SITAR||m==BG_MANDOLIN||m==BG_HOLLYWOOD_BOOMBASS||m==BG_GRAVITY_HARP||m==BG_SINGING_BOWL;
}
static bg_frame tick(void){
    const uint32_t old_phase=w.phase;
    bg_frame r=bg_wind_tick(&w);
    assert(w.phase==old_phase+w.step);
    assert(abs(r.out1)<=16383&&abs(r.out2)<=32767);
    return r;
}
static void run(unsigned n){while(n--)(void)tick();}
static void glide(unsigned m,uint32_t rate){
    assert(bg_wind_select(&w,m)&&bg_wind_select(&reference,m));
    assert(bg_wind_pitch(&w,110000));
    bg_wind_controls(&w,23500,16384,1);run(rate/20);
    const uint32_t duration=240,total=(rate*duration+999)/1000;
    uint32_t prev=w.step,del=w.mesh.port[0].delay;
    uint16_t write=w.mesh.port[0].write;
    assert(bg_wind_glide(&w,440000,duration));
    assert(w.mesh.port[0].write==write&&w.step==prev);
    double dry=0,wet=0;uint32_t max_pitch_error=0,max_delay_error=0,max_second_error=0;
    for(unsigned n=0;n<total;++n){
        bg_frame f=tick();
        assert(w.step>=prev&&w.mesh.port[0].delay<=del);
        prev=w.step;del=w.mesh.port[0].delay;
        const uint32_t actual=running_pitch(&w),expected=110000u+330000u*(uint64_t)(n+1)/total;
        uint32_t error=actual>expected?actual-expected:expected-actual;
        if(error>max_pitch_error)max_pitch_error=error;
        if(n%16u==15u){
            assert(bg_wind_pitch(&reference,actual));
            uint32_t a=w.mesh.port[0].delay,b=reference.mesh.port[0].delay;
            error=a>b?a-b:b-a;
            if(error>max_delay_error)max_delay_error=error;
            for(unsigned i=1;i<w.mesh.count;++i){
                a=w.mesh.port[i].delay;b=reference.mesh.port[i].delay;
                error=a>b?a-b:b-a;
                if(error>max_second_error)max_second_error=error;
            }
        }
        if(is_pluck(m))assert(w.pluck_remaining[0]==0);
        dry+=(double)f.out1*f.out1;wet+=(double)f.out2*f.out2;
    }
    assert(w.glide.total==0&&w.pitch_millihz==440000&&running_pitch(&w)==440000);
    /* It moves every other sample: one step of 330000/total behind at most. */
    assert(max_pitch_error<=5+330000u/total+1u&&max_delay_error<32768&&max_second_error<32768);
    assert(dry>0&&fabs(sqrt(wet/dry)-1)<.06);
    /* Retarget partway through a control block with no phase or ring reset. */
    assert(bg_wind_glide(&w,220000,150));run(17);
    prev=w.step;const uint32_t phase=w.phase;
    assert(bg_wind_glide(&w,880000,120)&&w.step==prev&&w.phase==phase);
    run((rate*120u+999u)/1000u);
    assert(w.glide.total==0&&running_pitch(&w)==880000);
    assert(bg_wind_glide(&w,330000,25));run(10);
    prev=w.step;const uint32_t target=w.glide.target;
    assert(!bg_wind_glide(&w,0,50)&&!bg_wind_glide(&w,110000,2001));
    assert(w.step==prev&&w.glide.target==target&&w.glide.total);
    assert(bg_wind_pitch(&w,220000)&&w.glide.total==0&&running_pitch(&w)==220000);
    assert(bg_wind_glide(&w,330000,0)&&running_pitch(&w)==330000);
    assert(bg_wind_glide(&w,440000,1));
    run((rate+999u)/1000u);assert(running_pitch(&w)==440000&&w.glide.total==0);
    printf("%-20s %u Hz Fs: glide error %u mHz, delay error %.4f/%.4f samples, phase gain %.4f\n",
           bg_wind_info(m)->name,rate,max_pitch_error,max_delay_error/65536.0,max_second_error/65536.0,sqrt(wet/dry));
}
static uint16_t pluck(int16_t color){
    assert(bg_wind_select(&w,BG_GUITAR));
    bg_wind_controls(&w,23500,color,1);
    tick();return w.pluck_position[0];
}
int main(void){
    for(unsigned r=64000;r<=96000;r+=32000){
        assert(bg_wind_init(&w,r)&&bg_wind_init(&reference,r));
        for(unsigned m=0;m<BG_MODEL_COUNT;++m)glide(m,r);
    }
    assert(bg_wind_select(&w,BG_HOLLYWOOD_BOOMBASS));
    assert(!bg_wind_glide(&w,30000,200)); /* sub-octave delay would not fit */
    assert(!w.glide.total&&w.pitch_millihz==55000);
    uint16_t warm=pluck(0),bright=pluck(32767);
    assert(bright<warm);
    bg_wind_controls(&w,23500,0,1);
    /* Settle then sweep tone: no instant filter step or new pluck. */
    run(4800);assert(w.color_q8==0);
    bg_wind_controls(&w,23500,32767,1);
    int32_t prev=w.color_q8;
    for(unsigned n=0;n<4800;++n){
        tick();assert(w.color_q8>=prev&&w.color_q8<=32767*256);
        prev=w.color_q8;assert(w.pluck_remaining[0]==0);
    }
    assert(w.color_q8==32767*256);
    printf("Expressive controls: warm/bright pluck positions %u/%u samples; %zu bytes shared state.\n",warm,bright,sizeof w);
}
