/* SPDX-License-Identifier: GPL-3.0-only
 * Strings nobody plays: the right note wakes them, its neighbour does not, they
 * fall silent, and the other models do not have them. */
#include "../core/wind.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define RATE 96000
static bg_sympathy s;
static double swing(int from,int count){ /* rms of what is left without any input */
    double all=0;for(int i=0;i<from+count;++i){int32_t io[2]={0,0};bg_sympathy_tick(&s,io);if(i>=from)all+=(double)io[0]*io[0]+(double)io[1]*io[1];}
    return sqrt(all/count);
}
static double after(double note,double height){
    static const uint8_t scale[BG_SYMPATHY]={60,62,64,67,69};
    bg_sympathy_set(&s,RATE,scale,3000);assert(s.count==5);s.depth=s.goal=32767;
    const double f=440*pow(2,(note-69)/12);
    for(int i=0;i<RATE;++i){const int32_t x=(int32_t)(height*sin(6.283185307*f*i/RATE));int32_t io[2]={x,x};bg_sympathy_tick(&s,io);assert(abs(io[0])<140000&&abs(io[1])<140000);}
    return swing(0,9600);
}
int main(void){
    const double hit=after(64,8000),near=after(65,8000),far=after(72,8000);
    assert(hit>1000&&near<hit/8&&far<hit/20);
    assert(after(64.04,8000)>hit*.4);         /* a cable is never quite in tune */
    (void)after(64,32767);assert(swing(20*RATE,9600)==0); /* and they do end */
    printf("Its own note %.0f, half a tone away %.0f, far away %.0f\n",hit,near,far);
    static bg_wind w;unsigned have=0;
    for(unsigned m=0;m<BG_ALL_MODELS;++m){
        bg_panel p;bg_panel_center(&p);p.level=24000;
        assert(bg_wind_init(&w,RATE)&&bg_wind_select(&w,m));bg_wind_panel(&w,&p);
        assert(w.open.count<=5);if(!w.open.count){assert(!bg_wind_sympathy(&w));continue;}
        ++have;int32_t loud[3];
        for(int at=0;at<3;++at){
            for(unsigned k=0;k<BG_KNOBS;++k)p.knob[k]=(int16_t)(k==BG_KNOB_BITE?(at-1)*32767:at==2?32767:at*16384);
            bg_wind_panel(&w,&p);for(int i=0;i<RATE/2;++i)(void)bg_wind_tick(&w);
            loud[at]=bg_wind_sympathy(&w);
        }
        assert(loud[0]<40&&loud[1]>4000&&loud[2]>2*loud[1]);
        w.thrift=1;for(int i=0;i<RATE/2;++i)(void)bg_wind_tick(&w);
        assert(!bg_wind_sympathy(&w)&&w.open.depth<32);
        const uint32_t turn=w.open.turn;for(int i=0;i<64;++i)(void)bg_wind_tick(&w);assert(w.open.turn==turn); /* it costs nothing then */
    }
    assert(have==8);
    /* What the display sees of them: the string whose note is played, and only that one, until it has died away. */
    static const struct {uint32_t f;unsigned i;} play[3]={{146832,2},{195998,3},{246942,4}}; /* D3 G3 B3 */
    for(unsigned k=0;k<3;++k){
        bg_panel p;bg_panel_center(&p);assert(bg_wind_init(&w,RATE)&&bg_wind_select(&w,BG_GUITAR));bg_wind_panel(&w,&p);
        assert(bg_wind_note(&w,play[k].f));for(int i=0;i<RATE/3;++i)(void)bg_wind_tick(&w);
        for(unsigned i=0;i<5;++i)if(i!=play[k].i)assert(bg_wind_string(&w,play[k].i)>2*bg_wind_string(&w,i));
        assert(bg_wind_string(&w,play[k].i)>500&&bg_wind_string(&w,play[k].i)<32767&&!bg_wind_string(&w,5));
        /* It is how far it swings, not where it happens to be. */
        int32_t least=1<<20,most=0;for(int i=0;i<1400;++i){(void)bg_wind_tick(&w);const int32_t v=bg_wind_string(&w,play[k].i);if(v<least)least=v;if(v>most)most=v;}
        printf("string %u swings %d to %d\n",play[k].i,least,most);assert(least*10>most*8);
    }
    puts("Strings that ring along: tuned, quiet between, silent in the end. Passed.");return 0;
}
