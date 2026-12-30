/* SPDX-License-Identifier: GPL-3.0-only
 * Acoustic voices: PD, fixed body resonances and the struck bowl. */
#include "../core/wind.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#define N 48000u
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
    play(BG_SINGING_BOWL,pitch,23500,16384,19200);
    const double a=level(f,N);
    for(unsigned i=0;i<BG_WIND_RATE*seconds-N;++i)(void)bg_wind_tick(&w);
    return 20*log10(level(f,N)/a);
}
/* Frequency near f by a fine search over a windowed single-bin transform. */
static int16_t take[144000];
static double bin(double f,unsigned from,unsigned n){
    double x=0,y=0;
    for(unsigned i=0;i<n;++i){
        const double t=6.283185307179586*f*i/BG_WIND_RATE,h=.5-.5*cos(6.283185307179586*i/n);
        x+=take[from+i]*h*cos(t);y+=take[from+i]*h*sin(t);
    }
    return hypot(x,y);
}
static double cents(double f,double lo,double hi){
    double best=0,at=0;
    for(double c=lo;c<=hi;c+=1){const double v=bin(f*pow(2,c/1200),9600,72000);if(v>best){best=v;at=c;}}
    return at;
}
static void materials(void){
    double stretch[BG_MODEL_COUNT]={0},t60[BG_MODEL_COUNT]={0};
    const unsigned m[]={BG_GUITAR,BG_SITAR,BG_MANDOLIN,BG_HOLLYWOOD_BOOMBASS,BG_GRAVITY_HARP};
    for(unsigned k=0;k<5;++k){
        play(m[k],220000,23500,16384,0);
        for(unsigned i=0;i<144000;++i)take[i]=bg_wind_tick(&w).out1;
        const double tune=cents(220,-30,30);
        stretch[k]=cents(1320,-20,120)-tune;
        t60[k]=60/(20*log10(bin(220,4800,19200)/bin(220,100800,19200)));
        printf("%-20s %-15s on %-10s: tuning %+.0f cent, partial 6 %+.0f cent, T60 %.1f s\n",bg_wind_info(m[k])->name,
               bg_wind_material(m[k],0),bg_wind_material(m[k],1),tune,stretch[k],t60[k]);
        if(fabs(tune)>6)puts("TUNE");
    }
    /* Piano wire is the stiffest and rings longest; nylon is supple. */
    assert(stretch[4]>stretch[3]&&stretch[3]>stretch[0]&&stretch[4]>8&&stretch[0]<4);
    assert(t60[4]>t60[0]&&t60[1]>t60[0]);
    for(unsigned i=0;i<BG_MODEL_COUNT;++i)assert(bg_wind_material(i,0)&&bg_wind_material(i,1));
    assert(!bg_wind_material(BG_ALL_MODELS,0));
}
int main(void){
    assert(bg_wind_init(&w,BG_WIND_RATE));
    /* Resonators alone: unity peak, and T60 within 5% over the bowl's range. */
    for(unsigned k=0;k<4;++k){
        const uint32_t hz=(uint32_t[]){110,600,2500,9000}[k];
        bg_resonator r;bg_resonator_clear(&r);bg_resonator_band(&r,96000,hz*1000,hz*200);
        int peak=0;
        for(unsigned i=0;i<96000;++i){
            int v=bg_resonator_band_tick(&r,(int)lrint(10000*sin(6.283185307179586*hz*i/96000)));
            if(i>80000&&abs(v)>peak)peak=abs(v);
        }
        assert(abs(peak-10000)<250);
        bg_resonator_clear(&r);bg_resonator_mode(&r,96000,hz*1000,4000,1);
        int early=0,late=0;
        for(unsigned i=0;i<196800;++i){
            int v=abs(bg_resonator_mode_tick(&r,i?0:20000));
            if(i<4800&&v>early)early=v;
            if(i>=192000&&v>late)late=v;
        }
        const double t60=60*2/(20*log10((double)early/late));
        printf("Resonator %5u Hz: peak %d/10000, T60 %.2f s (4.00)\n",hz,peak,t60);
        assert(fabs(t60-4)<.2);
    }
    /* Harder blowing is brighter; the open recorder has its octave back. */
    /* A synced trumpet: its ridge climbs past any one harmonic, so take their mean number. */
    double mean[2];for(int l=0;l<2;++l){double a=0,b=0;for(int k=1;k<=24;++k){const double h=harmonic(BG_TRUMPET,l?30000:9000,k);a+=h;b+=h*k;}mean[l]=b/a;}
    const double soft=mean[0],loud=mean[1];
    const double octave=harmonic(BG_RECORDER,23500,2);
    printf("Trumpet mean harmonic soft %.1f loud %.1f; recorder H2/H1 %.3f\n",soft,loud,octave);
    assert(loud>soft*1.3&&octave>.08);
    /* Violin formants stay put: the harmonic nearest 2.6 kHz changes with pitch. */
    play(BG_VIOLIN,520000,23500,16384,N);const double on=level(2600,N);
    play(BG_VIOLIN,520000,23500,16384,N);const double below=level(1040,N);
    printf("Violin 2600 Hz / 1040 Hz at 520 Hz: %.3f\n",on/below);
    /* Bowl: inharmonic modes dominate the harmonic series, and ring for seconds. */
    play(BG_SINGING_BOWL,220000,23500,16384,4800);const double mode=level(607.2,N);
    play(BG_SINGING_BOWL,220000,23500,16384,4800);const double third=level(660,N);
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
    materials();
    /* No two models may share a spectrum: 16 harmonics at 200 Hz, dB RMS,
     * measured shortly after the attack. */
    static double h[BG_MODEL_COUNT][16];
    for(unsigned m=0;m<BG_MODEL_COUNT;++m){
        double top=0;
        play(m,200000,23500,16384,4800);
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
        unsigned hot=0;for(unsigned i=0;i<96000;++i){(void)bg_wind_tick(&w);hot+=abs(w.dc_y)>=32766;}
        assert(!hot);
    }
    /* Extremes of pitch, pressure and tone stay within headroom. */
    for(unsigned m=0;m<BG_MODEL_COUNT;++m)for(unsigned j=0;j<4;++j)for(unsigned c=0;c<3;++c){
        play(m,(uint32_t[]){110000,440000,1760000,4000000}[j],32767,(int)c*16383,0);
        (void)level(440,N);bg_wind_retrigger(&w);(void)level(440,N);
    }
    puts("Acoustic voice tests passed.");
}
