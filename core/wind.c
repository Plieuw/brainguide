/* SPDX-License-Identifier: GPL-3.0-only
 * Compact original, driven digital waveguides. One shared excitation/return
 * path. Brass/lip, beating reed and air-jet families; a second pipe is optional.
 * These are deliberately reduced models, not measured acoustic instruments. */
#include "wind.h"
#define MASK (BG_WIND_CAPACITY-1u)
#define Q 32768
enum { LIP, REED, JET, LIP_REED, JET_REED };
/* Exciter, bore closure, second bore, loop loss, reflection, drive, lip/jet
 * nonlinearity, turbulence, bell radiation, cross-coupling, second length ratio.
 * All gains Q15, ratio Q12. Closed bore uses an inverted half-period return. */
static const bg_wind_preset presets[BG_WIND_MODELS] = {
 /* name              mHz  type closed second loss  refl  drive pulse noise rad  couple ratio */
 {"Trumpet",          233082,LIP,  0,0, 4200,27800,11500,25500, 380,18500,   0,4096,8,9,15178},
 {"Trombone",         116541,LIP,  0,0, 6800,28600, 8500,20200, 450,11000,   0,4096,9,10,17037},
 {"Flugelhorn",        174614,LIP,  0,0,13500,28200,10100,12200, 640, 4500,   0,4096,9,10,16117},
 {"Tuba",               58270,LIP,  0,0,15100,28900, 9600, 8500, 580, 3200,   0,4096,10,11,18487},
 {"Recorder flute",   523251,JET,  0,0, 6000,27600,10500,16500, 850, 3000,   0,4096,7,9,16600},
 {"Panflute",         392000,JET,  1,0,12500,28000, 9200, 9200,3200, 1800,   0,4096,9,10,21627},
 {"Clarinet",         220000,REED, 1,0, 3600,28500, 9700,24000, 400, 6500,   0,4096,8,9,17348},
 {"Transverse flute", 440000,JET,  0,0, 7600,28300, 8500, 6500,2100, 2100,   0,4096,9,10,16539},
 {"Brass Reed",       164814,LIP_REED,1,1,8500,26900,9800,22000,950,11000,3200,6144,10,10,32767},
 {"Breath Prism",     261626,JET_REED,0,1,5600,26600,9800,16000,2200,8000,4000,3072,9,11,28696}
};
static int32_t clip(int32_t v,int32_t lo,int32_t hi) {return v<lo?lo:v>hi?hi:v;}
static int16_t sample(int32_t v) {return (int16_t)clip(v,-32767,32767);}
static int32_t mul(int32_t a,int32_t b) {return (a*b)/Q;}
static int32_t mix(int32_t a,int32_t b,int32_t t) {return a+mul(b-a,t);}
const bg_wind_preset *bg_wind_info(unsigned model) {return model<BG_WIND_MODELS?&presets[model]:0;}
static void clear_bore(bg_wind_bore *b) {
    for(unsigned i=0;i<BG_WIND_CAPACITY;++i)b->ring[i]=0;
    b->write=0;b->previous=0;b->filtered=0;
}
static uint32_t delay_for(uint32_t rate,uint32_t pitch,int closed,uint16_t ratio,int16_t loss){
    uint64_t period=((uint64_t)rate*1000u<<16)/(pitch*(closed?2u:1u));
    period=(period*ratio+2048u)>>12;
    /* One-pole convex return smoothing contributes a fractional delay. */
    const uint32_t correction=(uint32_t)loss*2u;
    if(period>correction)period-=correction;
    if(period<(2u<<16))period=2u<<16;
    if(period>((BG_WIND_CAPACITY-3u)<<16))period=(BG_WIND_CAPACITY-3u)<<16;
    return (uint32_t)period;
}
int bg_wind_pitch(bg_wind *w,uint32_t pitch){
    if(w->rate<32000u||w->rate>48000u||pitch<30000u||pitch>4000000u)return 0;
    const bg_wind_preset *p=&presets[w->model];
    /* Do not silently clamp the requested fundamental of either active bore. */
    uint64_t period=((uint64_t)w->rate*1000u<<16)/(pitch*(p->closed?2u:1u));
    if(period>((BG_WIND_CAPACITY-3u)<<16))return 0;
    if(p->secondary && (period*p->ratio_q12>>12)>((BG_WIND_CAPACITY-3u)<<16))return 0;
    w->pitch_millihz=pitch;
    w->step=(uint32_t)((((uint64_t)pitch<<32)+(uint64_t)w->rate*500u)/((uint64_t)w->rate*1000u));
    w->bore[0].delay_q16=delay_for(w->rate,pitch,p->closed,4096,p->loss);
    w->bore[1].delay_q16=delay_for(w->rate,pitch,p->closed,p->ratio_q12,p->loss);
    return 1;
}
int bg_wind_select(bg_wind *w,unsigned m){
    if(m>=BG_WIND_MODELS||w->rate<32000u||w->rate>48000u)return 0;
    w->model=(uint8_t)m;w->phase=0;w->breath_q8=0;w->exc_x=0;w->exc_y=0;w->dc_x=0;w->dc_y=0;w->previous_out=0;w->jet=0;
    w->rng=UINT32_C(0xb61d2349)^(m*UINT32_C(0x9e3779b9));
    clear_bore(&w->bore[0]);clear_bore(&w->bore[1]);bg_allpass_clear(&w->spatial);
    return bg_wind_pitch(w,presets[m].pitch_millihz);
}
int bg_wind_init(bg_wind *w,uint32_t rate){
    w->rate=rate;w->pressure=23500;w->color=16384;w->gate=1;
    if(rate<32000u||rate>48000u||!bg_allpass_init(&w->spatial,rate,BG_DEFAULT_PHASE_CORNER_MILLIHZ))return 0;
    return bg_wind_select(w,BG_TRUMPET);
}
void bg_wind_controls(bg_wind *w,int16_t pressure,int16_t color,int gate){
    w->pressure=(int16_t)clip(pressure,0,32767);w->color=(int16_t)clip(color,0,32767);w->gate=(uint8_t)!!gate;
}
static int32_t read_bore(const bg_wind_bore *b){
    uint32_t d=b->delay_q16>>16,frac=b->delay_q16&65535u;
    int32_t a=b->ring[(b->write-d)&MASK],c=b->ring[(b->write-d-1u)&MASK];
    /* Difference limited to +/-65534, use half-resolution fraction to avoid overflow. */
    return a+(int32_t)((c-a)*(int32_t)(frac>>1)/Q);
}
static int32_t reflect(bg_wind_bore *b,int32_t returned,int32_t loss){
    int32_t v=mix(returned,b->previous,loss);
    b->previous=(int16_t)returned;b->filtered=(int16_t)v;return v;
}
static void write_bore(bg_wind_bore *b,int32_t value){
    b->ring[b->write]=sample(value);b->write=(uint16_t)((b->write+1u)&MASK);
}
static int32_t noise(bg_wind *w){
    uint32_t x=w->rng;x^=x<<13;x^=x>>17;x^=x<<5;w->rng=x;
    return (int32_t)(x>>16)-32768;
}
/* Nonlinear, pressure-dependent boundary drive. Remove DC at injection
 * and radiation. A shared phase seed keeps
 * the pitch predictable at this early stage instead of pretending that lip
 * and jet frequencies have been acoustically calibrated. */
static int32_t lip(int32_t s,int32_t back,int32_t drive){
    int32_t x=clip(s+mul(back,3800),-32767,32767);
    int32_t opening=clip(x+mul(drive,11000),0,32767);
    int32_t pulse=mul(opening,opening);
    return mix(x,clip(2*pulse-9000,-32767,32767),drive);
}
static int32_t reed(int32_t s,int32_t back,int32_t drive){
    int32_t x=clip(s-mul(back,4200),-32767,32767);
    int32_t closure=clip(x+mul(x,drive),-28000,28000);
    return mix(x,closure,drive);
}
static int32_t jet(bg_wind *w,int32_t s,int32_t back,int32_t drive){
    int32_t x=clip(s+mul(back,4500),-32767,32767);
    /* Delayed jet-edge response; odd cubic saturation, pressure controls jet thickness. */
    int32_t cubic=mul(mul(x,x),x);
    int32_t v=x-mul(cubic,drive/2);
    w->jet=(int16_t)mix(w->jet,v,16500);
    return w->jet;
}
bg_frame bg_wind_tick(bg_wind *w){
    const bg_wind_preset *p=&presets[w->model];
    int32_t target=w->gate?(int32_t)w->pressure*256:0;
    int32_t diff=target-w->breath_q8;
    w->breath_q8+=diff>=0?(diff>>p->attack_shift):-((-diff)>>p->release_shift);
    if(!w->gate&&w->breath_q8<512)w->breath_q8=0;
    const int32_t breath=w->breath_q8/256;
    int32_t a=read_bore(&w->bore[0]),b=0;
    if(p->secondary)b=read_bore(&w->bore[1]);
    int32_t s=bg_sine_q15(w->phase);
    w->phase+=w->step;
    const int32_t drive=clip(p->pulse+(w->color-16384)/2+breath/8,1500,30000);
    int32_t exc;
    if(p->exciter==LIP)exc=lip(s,a,drive);
    else if(p->exciter==REED)exc=reed(s,a,drive);
    else if(p->exciter==JET)exc=jet(w,s,a,drive);
    else if(p->exciter==LIP_REED)exc=mix(lip(s,a,drive),reed(s,b,drive),14000);
    else exc=mix(jet(w,s,a,drive),reed(s,b,drive),11000);
    exc=clip(exc+mul(noise(w),p->noise),-32767,32767);
    /* Prevent DC from accumulating in the closed feedback path. */
    int32_t exc_ac=clip(exc-w->exc_x+mul(w->exc_y,32725),-32767,32767);
    w->exc_x=exc;w->exc_y=exc_ac;
    int32_t inject=mul(mul(exc_ac,breath),p->drive);
    int32_t loss=clip(p->loss-(w->color-16384)/4,1200,22000);
    int32_t ret=reflect(&w->bore[0],a,loss);
    int32_t feedback=mul(ret,p->reflection);
    if(p->closed)feedback=-feedback;
    write_bore(&w->bore[0],inject+feedback+mul(b,p->coupling));
    if(p->secondary){
        int32_t ret2=reflect(&w->bore[1],b,loss);
        int32_t fb2=mul(ret2,p->reflection-1600);
        if(p->closed)fb2=-fb2;
        write_bore(&w->bore[1],inject/3+fb2+mul(a,p->coupling));
    }
    /* Radiation is predominantly returned bore pressure; direct breath supplies
     * the attack and bell radiation emphasizes short-scale pressure changes. */
    int32_t bore=p->secondary?mix(a,b,9800):a;
    int32_t raw=mul(bore,22000)+mul(inject,10500)+mul(bore-w->previous_out,p->radiation);
    w->previous_out=(int16_t)bore;
    raw=clip(raw,-32767,32767);
    /* DC blocker 0.995; normalized headroom for the phase-only stereo path. */
    int32_t hp=clip(raw-w->dc_x+mul(w->dc_y,32604),-32767,32767);
    w->dc_x=raw;w->dc_y=hp;
    int16_t dry=(int16_t)(mul(hp,p->trim)/2);
    return (bg_frame){dry,bg_allpass_tick(&w->spatial,dry)};
}
