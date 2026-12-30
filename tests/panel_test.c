/* SPDX-License-Identifier: GPL-3.0-only
 * Per-model knob macros: neutral centre, real range, stable pitch, headroom. */
#include "../core/wind.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define N 48000u
static bg_wind w,plain;
static int16_t x[N],reference[N];
static void setting(bg_panel *p,unsigned knob,int high){
    bg_panel_center(p);
    p->knob[knob]=(int16_t)(high?32767:knob==BG_KNOB_BITE?-32767:0);
}
/* Between noon and the end: at the end itself many amounts are used up. */
static int16_t halfway(unsigned knob){return knob==BG_KNOB_BITE?16384:24576;}
static void record(unsigned m,const bg_panel *p,int16_t *to){
    assert(bg_wind_init(&w,BG_WIND_RATE));bg_wind_panel(&w,p);assert(bg_wind_select(&w,m));
    for(unsigned n=0;n<N;++n){to[n]=bg_wind_tick(&w).out1;assert(abs(to[n])<=16383);}
}
static double bin(double f){
    double a=0,b=0;
    for(unsigned i=0;i<N;++i){
        const double t=6.283185307179586*f*i/BG_WIND_RATE,h=.5-.5*cos(6.283185307179586*i/N);
        a+=x[i]*h*cos(t);b+=x[i]*h*sin(t);
    }
    return hypot(a,b);
}
/* Offset of the strongest peak near the note. A short thud has a broad one: when
 * the note itself has nine tenths of it, that is the note. */
static double cents(double f){
    double best=0,at=0;
    for(double c=-48;c<=48;c+=2){const double v=bin(f*pow(2,c/1200));if(v>best){best=v;at=c;}}
    return bin(f)>best*.9?0:at;
}
int main(void){
    bg_panel p;
    assert(!bg_wind_knob_name(BG_ALL_MODELS,0)&&!bg_wind_knob_name(0,BG_KNOBS));
    double worst=0,least=1e9;
    for(unsigned m=0;m<BG_ALL_MODELS;++m){
        const double f=bg_wind_info(m)->pitch_millihz*.001;
        /* The centre is exactly the plain instrument. */
        bg_panel_center(&p);record(m,&p,reference);
        assert(bg_wind_init(&plain,BG_WIND_RATE)&&bg_wind_select(&plain,m));
        for(unsigned n=0;n<N;++n)assert(bg_wind_tick(&plain).out1==reference[n]);
        printf("%-19s",bg_wind_info(m)->name);
        for(unsigned k=0;k<BG_KNOBS;++k){
            const char *name=bg_wind_knob_name(m,k);
            assert(name&&*name&&strlen(name)<=10);
            for(unsigned j=0;j<k;++j)assert(strcmp(name,bg_wind_knob_name(m,j)));
            for(int high=0;high<2;++high){
                setting(&p,k,high);record(m,&p,x);
                double e=0,d=0,r=0;
                for(unsigned n=0;n<N;++n){e+=(double)x[n]*x[n];r+=(double)reference[n]*reference[n];d+=(double)(x[n]-reference[n])*(x[n]-reference[n]);}
                const double rms=sqrt(e/N),change=sqrt(d/r);
                if(rms<=150)printf("%s %d rms %.0f\n",name,high,rms);
                assert(rms>150);              /* never mute */
                if(change<least)least=change;
                assert(change>.08);           /* every end does something */
                /* Tune stays Tune up to halfway; the ends may lie in another world. */
            }
            for(int high=0;high<2;++high){
                bg_panel_center(&p);p.knob[k]=(int16_t)((k==BG_KNOB_BITE?0:16384)+(high?1:-1)*(k==BG_KNOB_BITE?16384:8192));
                record(m,&p,x);const double off=m<BG_MODEL_COUNT?fabs(cents(f)):0;
                if(off>12)printf("[%s %s %d: %.0f cent] ",bg_wind_info(m)->name,name,high,off);
                if(off>worst)worst=off;
            }
            printf(" %-10s",name);
        }
        puts("");
        /* All corners at full level stay bounded, also while moving. */
        assert(bg_wind_init(&w,BG_WIND_RATE));bg_panel_center(&p);bg_wind_panel(&w,&p);assert(bg_wind_select(&w,m));
        for(unsigned c=0;c<32u;++c){
            for(unsigned k=0;k<BG_KNOBS;++k)p.knob[k]=(int16_t)((c>>k)&1u?32767:k==BG_KNOB_BITE?-32767:0);
            p.timbre_amount=(int16_t)(c&1u?32767:-32767);p.morph_amount=(int16_t)-p.timbre_amount;
            p.cv[0]=p.cv[1]=p.cv[2]=p.cv[3]=(int16_t)(c&2u?32767:-32767);p.patched=(uint8_t)(c>>1);p.level=32767;
            bg_wind_panel(&w,&p);assert(bg_wind_note(&w,(uint32_t[]){110000,1760000,220000,4000000}[c%4u]));
            for(unsigned n=0;n<8000;++n)assert(abs(bg_wind_tick(&w).out1)<=16383);
        }
    }
    assert(worst<=25);
    /* The grids stay within their numbers at every pitch, plain and at both ends. */
    double farthest=0;
    for(unsigned m=BG_MODEL_COUNT;m<BG_ALL_MODELS;++m)for(int end=-1;end<2;++end)for(unsigned k=0;k<48u;++k){
        bg_panel_center(&p);if(end)for(unsigned i=0;i<BG_KNOBS;++i)p.knob[i]=(int16_t)(i==BG_KNOB_BITE?end*32767:end>0?32767:0);
        p.level=end?32767:23500;
        assert(bg_wind_init(&w,BG_WIND_RATE));bg_wind_panel(&w,&p);assert(bg_wind_select(&w,m));
        assert(bg_wind_note(&w,(uint32_t)(33000*pow(2,k/12.))));
        for(unsigned n=0;n<4000u;++n)(void)bg_wind_tick(&w);
        for(unsigned i=0;i<BG_SOLID_NODES;++i){const double u=fabs((double)w.solid.u[i])/2147483648.;if(u>farthest)farthest=u;if(u>.2){printf("%s %.0f Hz end %d: %.2f\n",bg_wind_info(m)->name,33*pow(2,k/12.),end,u);break;}}
    }
    printf("Farthest any grid moves: %.2f of its range\n",farthest);assert(farthest<.3);
    /* One whole: every pair of knobs does something neither does alone, and no
     * knob goes dead because the others are already far. */
    double dead=9;int least_pair=99999;
    for(unsigned m=0;m<BG_ALL_MODELS;++m){
        int16_t alone[BG_KNOBS][BG_MODS];
        for(unsigned k=0;k<BG_KNOBS;++k){
            setting(&p,k,1);p.knob[k]=halfway(k);assert(bg_wind_init(&w,BG_WIND_RATE));bg_wind_panel(&w,&p);assert(bg_wind_select(&w,m));
            memcpy(alone[k],w.mod,sizeof w.mod);
        }
        for(unsigned a=0;a<BG_KNOBS;++a)for(unsigned b=a+1;b<BG_KNOBS;++b){
            setting(&p,a,1);p.knob[a]=halfway(a);p.knob[b]=halfway(b);assert(bg_wind_init(&w,BG_WIND_RATE));bg_wind_panel(&w,&p);assert(bg_wind_select(&w,m));
            int most=0;for(unsigned i=0;i<BG_MODS;++i){const int d=abs(w.mod[i]-abs(alone[a][i]>32767-alone[b][i]?32767:alone[a][i]+alone[b][i]));if(d>most)most=d;}
            if(most<least_pair)least_pair=most;
        }
        for(unsigned k=0;k<BG_KNOBS;++k){
            for(unsigned j=0;j<BG_KNOBS;++j)p.knob[j]=32767;
            record(m,&p,reference);p.knob[k]=(int16_t)(k==BG_KNOB_BITE?16384:24576);record(m,&p,x);
            double d=0,r=0;for(unsigned n=0;n<N;++n){r+=(double)reference[n]*reference[n];d+=(double)(x[n]-reference[n])*(x[n]-reference[n]);}
            if(sqrt(d/r)<dead)dead=sqrt(d/r);
        }
    }
    printf("Weakest pair of knobs: %d of 32767\n",least_pair);assert(least_pair>300);
    printf("Least change by one knob with all others at the end: %.2f\n",dead);assert(dead>.1);
    /* Unpatched attenuverter: the envelope starts at the extreme and returns. */
    bg_panel_center(&p);p.timbre_amount=32767;
    assert(bg_wind_init(&w,BG_WIND_RATE));bg_wind_panel(&w,&p);assert(bg_wind_select(&w,BG_CONTRABASS)&&bg_wind_note(&w,130813));
    int peak=0;for(unsigned n=0;n<19200;++n){(void)bg_wind_tick(&w);for(unsigned i=0;i<BG_MODS;++i)if(abs(w.mod[i])>peak)peak=abs(w.mod[i]);}
    for(unsigned n=0;n<BG_WIND_RATE*4u;++n)(void)bg_wind_tick(&w);
    int rest=0;for(unsigned i=0;i<BG_MODS;++i)if(abs(w.mod[i])>rest)rest=abs(w.mod[i]);
    assert(peak>15000&&rest<600);
    printf("Largest pitch offset %.0f cent, smallest change %.2f, envelope %d -> %d. Panel tests passed.\n",worst,least,peak,rest);
}
