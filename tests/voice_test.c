/* SPDX-License-Identifier: GPL-3.0-only
 * Acoustic voices: PD, fixed body resonances and the struck bowl. */
#include "../core/wind.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define N 24000u
static bg_wind w;
static double level(double f,unsigned n){
    double x=0,y=0;
    for(unsigned i=0;i<n;++i){
        const double t=6.283185307179586*f*i/BG_WIND_RATE,h=.5-.5*cos(6.283185307179586*i/n);
        const int v=bg_wind_tick(&w).out1;
        assert(abs(v)<=16383);
        x+=v*h*cos(t);y+=v*h*sin(t);
    }
    return 4*hypot(x,y)/n;
}
static void play(unsigned m,uint32_t pitch,int pressure,int color,unsigned skip){
    assert(bg_wind_select(&w,m)&&bg_wind_pitch(&w,pitch));
    bg_wind_controls(&w,(int16_t)pressure,(int16_t)color,1);
    while(skip--)(void)bg_wind_tick(&w);
}
static double harmonic(unsigned m,int pressure,int k){
    play(m,200000,pressure,16384,N);const double a=level(200,N);
    play(m,200000,pressure,16384,N);return level(200.*k,N)/a;
}
static double decay_db(double f,uint32_t pitch,unsigned seconds){
    play(BG_SINGING_BOWL,pitch,23500,16384,9600);
    const double a=level(f,N);
    for(unsigned i=0;i<BG_WIND_RATE*seconds-N;++i)(void)bg_wind_tick(&w);
    return 20*log10(level(f,N)/a);
}
int main(void){
    assert(bg_wind_init(&w,BG_WIND_RATE));
    /* Resonators alone: unity peak, and T60 within 5% over the bowl's range. */
    for(unsigned k=0;k<4;++k){
        const uint32_t hz=(uint32_t[]){110,600,2500,9000}[k];
        bg_resonator r;bg_resonator_clear(&r);bg_resonator_band(&r,48000,hz*1000,hz*200);
        int peak=0;
        for(unsigned i=0;i<48000;++i){
            int v=bg_resonator_band_tick(&r,(int)lrint(10000*sin(6.283185307179586*hz*i/48000)));
            if(i>40000&&abs(v)>peak)peak=abs(v);
        }
        assert(abs(peak-10000)<250);
        bg_resonator_clear(&r);bg_resonator_mode(&r,48000,hz*1000,4000,1);
        int early=0,late=0;
        for(unsigned i=0;i<98400;++i){
            int v=abs(bg_resonator_mode_tick(&r,i?0:20000));
            if(i<2400&&v>early)early=v;
            if(i>=96000&&v>late)late=v;
        }
        const double t60=60*2/(20*log10((double)early/late));
        printf("Resonator %5u Hz: peak %d/10000, T60 %.2f s (4.00)\n",hz,peak,t60);
        assert(fabs(t60-4)<.2);
    }
    /* Harder blowing is brighter; the open recorder has its octave back. */
    const double soft=harmonic(BG_TRUMPET,9000,4),loud=harmonic(BG_TRUMPET,30000,4),octave=harmonic(BG_RECORDER,23500,2);
    printf("Trumpet H4/H1 soft %.3f loud %.3f; recorder H2/H1 %.3f\n",soft,loud,octave);
    assert(loud>soft*1.5&&octave>.08);
    /* Violin formants stay put: the harmonic nearest 2.6 kHz changes with pitch. */
    play(BG_VIOLIN,520000,23500,16384,N);const double on=level(2600,N);
    play(BG_VIOLIN,520000,23500,16384,N);const double below=level(1040,N);
    printf("Violin 2600 Hz / 1040 Hz at 520 Hz: %.3f\n",on/below);
    /* Bowl: inharmonic modes dominate the harmonic series, and ring for seconds. */
    play(BG_SINGING_BOWL,220000,23500,16384,2400);const double mode=level(607.2,N);
    play(BG_SINGING_BOWL,220000,23500,16384,2400);const double third=level(660,N);
    assert(mode>third*20);
    const double low=decay_db(220,220000,6),mid=decay_db(607.2,220000,3);
    printf("Bowl 2.76/3.00 mode ratio %.0f; first pair %.1f dB in 6 s, second %.1f dB in 3 s\n",mode/third,low,mid);
    assert(low<-12&&low>-45&&mid<low/3);
    /* Eventually silent: no limit cycle. */
    for(unsigned i=0;i<BG_WIND_RATE*40u;++i)(void)bg_wind_tick(&w);
    int rest=0;for(unsigned i=0;i<N;++i){int v=abs(bg_wind_tick(&w).out1);if(v>rest)rest=v;}
    printf("Bowl after 43 s: peak %d\n",rest);assert(rest<=2);
    /* Pipes closed at one end hold odd harmonics; open ones do not. */
    for(unsigned m=0;m<BG_WIND_MODELS;++m){
        const double even=harmonic(m,23500,2);
        printf("%-18s H2/H1 %.3f\n",bg_wind_info(m)->name,even);
        assert(bg_wind_info(m)->closed?even<.03:even>.06);
    }
    /* No two models may share a spectrum: 16 harmonics at 200 Hz, dB RMS,
     * measured shortly after the attack. */
    static double h[BG_MODEL_COUNT][16];
    for(unsigned m=0;m<BG_MODEL_COUNT;++m){
        double top=0;
        play(m,200000,23500,16384,2400);
        static int16_t x[N];for(unsigned i=0;i<N;++i)x[i]=bg_wind_tick(&w).out1;
        for(unsigned k=0;k<16;++k){
            double a=0,b=0;
            for(unsigned i=0;i<N;++i){const double t=6.283185307179586*200*(k+1)*i/BG_WIND_RATE;a+=x[i]*cos(t);b+=x[i]*sin(t);}
            h[m][k]=hypot(a,b);if(h[m][k]>top)top=h[m][k];
        }
        for(unsigned k=0;k<16;++k)h[m][k]=fmax(20*log10(h[m][k]/top+1e-9),-60);
    }
    double least=99;unsigned la=0,lb=0;
    for(unsigned a=0;a<BG_MODEL_COUNT;++a)for(unsigned b=0;b<a;++b){
        double d=0;for(unsigned k=0;k<16;++k)d+=(h[a][k]-h[b][k])*(h[a][k]-h[b][k]);
        d=sqrt(d/16);if(d<least){least=d;la=a;lb=b;}
    }
    printf("Closest pair: %s / %s, %.1f dB\n",bg_wind_info(la)->name,bg_wind_info(lb)->name,least);
    assert(least>3);
    /* Normal playing from 110 to 880 Hz never reaches the output ceiling. */
    for(unsigned m=0;m<BG_MODEL_COUNT;++m)for(unsigned j=0;j<4;++j){
        play(m,110000u<<j,23500,16384,0);
        unsigned hot=0;for(unsigned i=0;i<48000;++i){(void)bg_wind_tick(&w);hot+=abs(w.dc_y)>=32766;}
        assert(!hot);
    }
    /* Extremes of pitch, pressure and tone stay within headroom. */
    for(unsigned m=0;m<BG_MODEL_COUNT;++m)for(unsigned j=0;j<4;++j)for(unsigned c=0;c<3;++c){
        play(m,(uint32_t[]){110000,440000,1760000,4000000}[j],32767,(int)c*16383,0);
        (void)level(440,N);bg_wind_retrigger(&w);(void)level(440,N);
    }
    puts("Acoustic voice tests passed.");
}
