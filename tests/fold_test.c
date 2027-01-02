/* SPDX-License-Identifier: GPL-3.0-only
 * Folds inside one cycle: a held note keeps its period, whatever the height; it is
 * never higher than what came in; closed it changes nothing. */
#include "../core/wind.h"
#include "../core/sine.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define P 400                                /* samples in a cycle: 240 Hz */
#define N 96000
static bg_fold f;static int32_t x[N];
/* A round wave with some partials. more: size of what changed against the plain one;
 * astray: what does not repeat; height: against the highest that came in. */
static void put(const bg_crease *how,double size,int depth,double *more,double *astray,double *height){
    const uint32_t note=(uint32_t)(4294967296./P+.5);double e=0,d=0,s=0,top=0,in=0;
    bg_fold_clear(&f,how);bg_fold_set(&f,depth,1);
    for(int i=0;i<N;++i){
        const double t=6.283185307179586*(i%P)/P,v=size*(sin(t)*.7+sin(2*t+1)*.25+sin(5*t)*.1);
        int32_t io[2];io[0]=io[1]=(int32_t)lrint(v);const int32_t was=io[0];
        if(f.running)bg_fold_tick(&f,note,io);
        assert(io[0]==io[1]);x[i]=io[0];
        if(i>=N-40*P){
            if(fabs(v)>in)in=fabs(v);
            if(abs(io[0])>top)top=abs(io[0]);
            e+=v*v;d+=((double)io[0]-was)*((double)io[0]-was);
            s+=((double)x[i]-x[i-P])*((double)x[i]-x[i-P]);
        }
    }
    *more=sqrt(d/e);*astray=sqrt(s/e);*height=top/in;
}
int main(void){
    static const int8_t turns[4]={-7,-1,2,9};
    for(unsigned t=0;t<4u;++t)for(unsigned kind=BG_FOLD_CREASE;kind<=BG_FOLD_SELF;++kind){
        const bg_crease how={(uint8_t)kind,0,0,2,0,0,turns[t],(uint8_t)(t+1u),(int8_t)(t*25),(uint8_t)t,(uint8_t)(t*2)};double more,astray,height,first=0;
        put(&how,12000,0,&more,&astray,&height);assert(more==0&&!f.running);
        for(double size=2500;size<200000;size*=3){
            if(kind>BG_FOLD_PULSE&&size>60000)break;           /* its line holds 17 bits */
            put(&how,size,24000,&more,&astray,&height);
            if(first==0)first=more;
            fflush(stdout);printf("kind %u, turn %d, height %6.0f: changed %.2f, astray %.4f, highest %.2f\n",kind,turns[t],size,more,astray,height);
            assert(more>.3&&fabs(more-first)<.1&&astray<(t==3u?.05:.01)&&height<1.6); /* the last is more than any creature has */  /* the same shape, soft or loud */
        }
        put(&how,40,32767,&more,&astray,&height);assert(more<.05);          /* silence is left alone */
        /* Anything at all, with jumps in pitch, stays within what came in. */
        bg_fold_clear(&f,&how);bg_fold_set(&f,32767,-1);uint32_t seed=1;
        for(uint32_t note=1u<<19;note<1u<<30;note*=3)for(int i=0;i<6000;++i){
            seed=seed*1664525u+1013904223u;int32_t io[2]={(int32_t)seed>>13,i%90<45?260000:-260000};
            bg_fold_tick(&f,note,io);assert(abs(io[0])<2400000&&abs(io[1])<2400000);
        }
    }
    /* A pulse: how much of the cycle it is up, at both ends of the knob. */
    double up[2];
    for(int side=-1;side<2;side+=2){
        static const bg_crease how={BG_FOLD_PULSE,0,0,0,0,0,2,1,0,BG_PUSH_NONE,0};
        bg_crest c;bg_crest_clear(&c);c.goal=24000;c.side=(int8_t)side;int high=0,edge=0;
        for(int i=0;i<N;++i){
            const int32_t v=(int32_t)lrint(12000*sin(6.283185307179586*(i%P)/P));
            if(!(i&15))bg_crest_slow(&c,(uint32_t)(4294967296./P),&how);
            bg_crest_step(&c,(uint32_t)(4294967296./P),v);const int before=c.was;(void)bg_crest_fold(&c,v);
            if(i>=N/2){high+=c.was>0;edge+=(before>0)!=(c.was>0);}
        }
        up[side>0]=high/(N/2.);printf("pulse to the %s: up for %.0f%% of the cycle, %.1f edges\n",side<0?"left":"right",up[side>0]*100,edge/(N/2./P));
        assert(edge<=N/2/P*2+2);
    }
    assert(up[0]>.1&&up[0]<.35&&up[1]>.65&&up[1]<.9);
    /* The second output: as loud as it was however the wave turns it, elsewhere in time, and shut it is the same. */
    for(int open=0;open<2;++open){
        static const bg_crease how={BG_FOLD_CREASE,0,0,0,0,0,2,2,30,BG_PUSH_FM,2};
        bg_crest c;bg_ear ear;memset(&ear,0,sizeof ear);bg_crest_clear(&c);c.goal=open?27000:0;double in=0,out=0,off=0;
        for(int i=0;i<N;++i){
            const int32_t v=(int32_t)lrint(12000*sin(6.283185307179586*(i%P)/P));
            if(!(i&15))bg_crest_slow(&c,(uint32_t)(4294967296./P),&how);
            bg_crest_step(&c,(uint32_t)(4294967296./P),v);(void)bg_crest_fold(&c,v);
            const int32_t y=bg_ear_tick(&ear,&c,v);
            if(i>N/2){in+=(double)v*v;out+=(double)y*y;off+=((double)y-v)*((double)y-v);}
        }
        printf("second output %s: loudness %.3f, moved %.2f\n",open?"open":"shut",sqrt(out/in),sqrt(off/in));
        assert(fabs(sqrt(out/in)-1)<.02&&(open?off/in>.5:off/in<.0001));
    }
    static bg_wind w;unsigned front=0,inside=0;
    for(unsigned m=0;m<BG_ALL_MODELS;++m){
        int32_t most=0;double e=0;
        for(int end=-1;end<2;++end)for(unsigned k=0;k<BG_KNOBS;++k){
            bg_panel p;bg_panel_center(&p);p.knob[k]=(int16_t)(k==BG_KNOB_BITE?end*32767:end<0?0:end?32767:16384);
            memset(&w,0,sizeof w);assert(bg_wind_init(&w,96000));bg_wind_panel(&w,&p);assert(bg_wind_select(&w,m));
            for(int i=0;i<24000;++i){const int v=bg_wind_tick(&w).out1;assert(abs(v)<=16383);e+=(double)v*v;}
            if(!end)assert(!bg_wind_fold(&w));                             /* noon is the plain instrument */
            if(bg_wind_fold(&w)>most)most=bg_wind_fold(&w);
            assert(e>0);
        }
        if(most){printf("%s %d%%  ",bg_wind_info(m)->name,most*100/32767);if(w.own.fold.how)++front;else ++inside;}
    }
    printf("\n%u in front of the network, %u inside it. Fold tests passed.\n",front,inside);assert(front==11u&&inside==9u);
}
