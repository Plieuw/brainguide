/* SPDX-License-Identifier: GPL-3.0-only
 * Compact original, driven digital waveguides. Shared delay lines for pipe and string families; optional coupled resonator.
 * These are deliberately reduced models, not measured acoustic instruments. */
#include "wind.h"
#define MASK (BG_WIND_CAPACITY-1u)
#define Q 32768
enum { LIP, REED, JET, LIP_REED, JET_REED, PLUCK, BOW };
/* Exciter, bore closure, second bore, loop loss, reflection, drive, lip/jet
 * nonlinearity, turbulence, bell radiation, cross-coupling, second length ratio.
 * All gains Q15, ratio Q12. Closed bore uses an inverted half-period return. */
static const bg_wind_preset presets[BG_MODEL_COUNT] = {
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
 {"Breath Prism",     261626,JET_REED,0,1,5600,26600,9800,16000,2200,8000,4000,3072,9,11,28696},
 /* The string family uses a positive travelling-wave return, not pipe closure. */
 {"Guitar",           196000,PLUCK,0,0, 9000,32200,28000,  0,4500, 3200,   0,4096,7,10,32767},
 {"Violin",           440000,BOW,  0,0, 3800,29900, 3850,20500,600,15000,   0,4096,8,10,32767},
 {"Cello",            130813,BOW,  0,0, 9000,30300, 3800,18500,500, 4500,   0,4096,9,11,32767},
 {"Contrabass",        82407,BOW,  0,0,14000,30200, 4100,16000,450, 1800,   0,4096,10,11,32767},
 {"Sitar",            220000,PLUCK,0,1, 4200,31800,27000,  0,2500, 8000, 500,2731,7,10,32767},
 {"Mandolin",         391995,PLUCK,0,1, 4800,32000,27000,  0,6000, 8500, 320,4110,7,10,32767},
 {"Viola",            261626,BOW,  0,0, 6900,30100, 3900,19000,500, 7000,   0,4096,9,10,32767},
 {"Hollywood Boombass",55000,PLUCK,0,1,10500,31600,27500,  0,1800, 1200, 600,8192,8,11,32767},
 {"Glass Bow",        329628,BOW,  0,1, 4300,29800, 5400,22000,800,12500,1400,2731,9,10,32767},
 {"Gravity Harp",     146832,PLUCK,0,1, 5100,31900,28000,  0,3300, 4700, 700,6144,7,11,32767}
};
/* String pickup, pluck point, resonant body response and bridge nonlinearity.
 * Fractions Q15. Two extra single-pole bands shape the instrument radiation. */
typedef struct {int16_t pickup, pluck_pos, body_a, body_b, body_mix, buzz, second_mix, second_drive;} string_profile;
static const string_profile strings[BG_STRING_MODELS]={
    { 7300, 7600,  1800,  8200, 13000,     0,    0,    0}, /* guitar */
    { 3900, 5000,  2500, 11500,  7500,     0,    0,    0}, /* violin */
    { 5600, 7000,  1100,  6200, 14500,     0,    0,    0}, /* cello */
    { 7100, 9000,   650,  3700, 20500,     0,    0,    0}, /* contrabass */
    { 3900, 4700,  2700, 12500,  8000, 15500, 9500, 8000}, /* sitar */
    { 4100, 5000,  3400, 14500,  5800,     0,14500,26000}, /* mandolin */
    { 5000, 6500,  1600,  8500, 11000,     0,    0,    0}, /* viola */
    { 7500, 8500,   390,  2400, 21500,  2500,16500,26500}, /* cinematic sub */
    { 3800, 6100,  3100, 12500,  5500, 11000,10200, 8000}, /* glass bow */
    { 6800,11000,  1100,  6200, 15000,  6500,14000,24000}  /* gravity harp */
};
static int32_t clip(int32_t v,int32_t lo,int32_t hi) {return v<lo?lo:v>hi?hi:v;}
static int16_t sample(int32_t v) {return (int16_t)clip(v,-32767,32767);}
static int32_t mul(int32_t a,int32_t b) {return (a*b)/Q;}
static int32_t mix(int32_t a,int32_t b,int32_t t) {return a+mul(b-a,t);}
const bg_wind_preset *bg_wind_info(unsigned model) {return model<BG_MODEL_COUNT?&presets[model]:0;}
static void clear_bore(bg_wind_bore *b) {
    for(unsigned i=0;i<BG_WIND_CAPACITY;++i)b->ring[i]=0;
    b->write=0;b->previous=0;b->filtered=0;
}
static uint32_t delay_for(uint32_t rate,uint32_t pitch,int closed,uint16_t ratio,int16_t loss){
    uint64_t period=((uint64_t)rate*1000u<<16)/(pitch*(closed?2u:1u));
    period=(period*ratio+2048u)>>12;
    /* Two-tap convex return smoothing contributes a fractional delay. */
    const uint32_t correction=(uint32_t)loss*2u;
    if(period>correction)period-=correction;
    if(period<(2u<<16))period=2u<<16;
    if(period>((BG_WIND_CAPACITY-3u)<<16))period=(BG_WIND_CAPACITY-3u)<<16;
    return (uint32_t)period;
}
/* Control-rate tuning computation. The oscillator, both delays and string
 * pickup are calculated from the same pitch, never from unrelated glides. */
static int tuning(const bg_wind *w,uint32_t pitch,bg_wind_tuning *t){
    if(w->model>=BG_MODEL_COUNT||w->rate<32000u||w->rate>48000u||pitch<30000u||pitch>4000000u)return 0;
    const bg_wind_preset *p=&presets[w->model];
    uint64_t period=((uint64_t)w->rate*1000u<<16)/(pitch*(p->closed?2u:1u));
    if(period>((BG_WIND_CAPACITY-3u)<<16))return 0;
    if(p->secondary && (period*p->ratio_q12>>12)>((BG_WIND_CAPACITY-3u)<<16))return 0;
    t->step=(uint32_t)((((uint64_t)pitch<<32)+(uint64_t)w->rate*500u)/((uint64_t)w->rate*1000u));
    t->delay[0]=delay_for(w->rate,pitch,p->closed,4096,p->loss);
    t->delay[1]=delay_for(w->rate,pitch,p->closed,p->ratio_q12,p->loss);
    t->tap=1u<<16;
    t->gain[0]=t->gain[1]=0;
    if(w->model>=BG_WIND_MODELS){
        const string_profile *s=&strings[w->model-BG_WIND_MODELS];
        t->tap=(uint32_t)(((uint64_t)t->delay[0]*(uint16_t)s->pickup)>>15);
        if(t->tap<(1u<<16))t->tap=1u<<16;
        const int32_t loss=(int32_t)(((uint64_t)(32768-p->reflection)*p->pitch_millihz)/pitch);
        t->gain[0]=(int16_t)clip(32768-loss,23000,32740);
        t->gain[1]=(int16_t)clip(32768-(int32_t)(((uint64_t)loss*p->ratio_q12)>>12),22000,32740);
        if(p->secondary){
            if(t->gain[0]>32720-p->coupling)t->gain[0]=(int16_t)(32720-p->coupling);
            if(t->gain[1]>32720-p->coupling)t->gain[1]=(int16_t)(32720-p->coupling);
        }
    }
    return 1;
}
static void apply_tuning(bg_wind *w,const bg_wind_tuning *t){
    w->step=t->step;
    w->bore[0].delay_q16=t->delay[0];w->bore[1].delay_q16=t->delay[1];
    w->string_tap_delay_q16=t->tap;
    w->string_gain[0]=t->gain[0];w->string_gain[1]=t->gain[1];
}
int bg_wind_pitch(bg_wind *w,uint32_t pitch){
    bg_wind_tuning t;
    if(!tuning(w,pitch,&t))return 0;
    w->glide.total=0;w->glide.left=0;
    w->pitch_millihz=pitch;apply_tuning(w,&t);
    return 1;
}
int bg_wind_glide(bg_wind *w,uint32_t pitch,uint32_t duration_ms){
    bg_wind_tuning t;
    if(!duration_ms)return bg_wind_pitch(w,pitch);
    if(duration_ms>2000u||!tuning(w,pitch,&t))return 0;
    /* Retarget from the actual running phase increment, including mid-block,
     * so a new CV value never jumps back to an old endpoint. */
    bg_wind_glide_state *g=&w->glide;
    g->start=(uint32_t)(((uint64_t)w->step*w->rate*1000u+(UINT64_C(1)<<31))>>32);
    g->target=pitch;
    g->total=(w->rate*duration_ms+999u)/1000u;
    g->elapsed=0;g->left=0;
    return 1;
}
static void glide_tick(bg_wind *w){
    bg_wind_glide_state *g=&w->glide;
    if(!g->left){
        uint32_t n=g->total-g->elapsed;
        if(n>32u)n=32u;
        uint32_t e=g->elapsed+n;
        g->block_pitch=(uint32_t)((int64_t)g->start+
            ((int64_t)g->target-g->start)*e/g->total);
        if(!tuning(w,g->block_pitch,&g->next)){g->total=0;return;}
        const bg_wind_tuning *t=&g->next;
        g->delta[0]=((int32_t)t->step-(int32_t)w->step)/(int32_t)n;
        g->delta[1]=((int32_t)t->delay[0]-(int32_t)w->bore[0].delay_q16)/(int32_t)n;
        g->delta[2]=((int32_t)t->delay[1]-(int32_t)w->bore[1].delay_q16)/(int32_t)n;
        g->delta[3]=((int32_t)t->tap-(int32_t)w->string_tap_delay_q16)/(int32_t)n;
        g->delta[4]=((int32_t)t->gain[0]-w->string_gain[0])/(int32_t)n;
        g->delta[5]=((int32_t)t->gain[1]-w->string_gain[1])/(int32_t)n;
        g->left=(uint8_t)n;g->elapsed=e;
    }
    /* Every 32 samples the reciprocal delay is recalculated, but all paths
     * interpolate sample by sample. Rounding error at endpoints is <32 LSBs. */
    if(--g->left==0){
        apply_tuning(w,&g->next);w->pitch_millihz=g->block_pitch;
        if(g->elapsed==g->total)g->total=0;
    }else{
        w->step=(uint32_t)((int32_t)w->step+g->delta[0]);
        w->bore[0].delay_q16=(uint32_t)((int32_t)w->bore[0].delay_q16+g->delta[1]);
        w->bore[1].delay_q16=(uint32_t)((int32_t)w->bore[1].delay_q16+g->delta[2]);
        w->string_tap_delay_q16=(uint32_t)((int32_t)w->string_tap_delay_q16+g->delta[3]);
        w->string_gain[0]=(int16_t)(w->string_gain[0]+g->delta[4]);
        w->string_gain[1]=(int16_t)(w->string_gain[1]+g->delta[5]);
    }
}
int bg_wind_select(bg_wind *w,unsigned m){
    if(m>=BG_MODEL_COUNT||w->rate<32000u||w->rate>48000u)return 0;
    w->model=(uint8_t)m;w->color_q8=(int32_t)w->color*256;w->phase=0;w->breath_q8=0;w->exc_x=0;w->exc_y=0;w->dc_x=0;w->dc_y=0;w->previous_out=0;w->jet=0;
    w->body_low=0;w->body_mid=0;w->bridge_previous=0;for(unsigned c=0;c<2;++c){w->pluck_total[c]=0;w->pluck_remaining[c]=0;w->pluck_position[c]=0;}w->pluck_level=0;w->string_gate=0;w->pluck_pending=1;
    w->rng=UINT32_C(0xb61d2349)^(m*UINT32_C(0x9e3779b9));
    clear_bore(&w->bore[0]);clear_bore(&w->bore[1]);bg_allpass_clear(&w->spatial);
    return bg_wind_pitch(w,presets[m].pitch_millihz);
}
int bg_wind_init(bg_wind *w,uint32_t rate){
    w->rate=rate;w->pressure=23500;w->color=16384;w->gate=1;
    if(rate<32000u||rate>48000u||!bg_allpass_init(&w->spatial,rate,BG_DEFAULT_PHASE_CORNER_MILLIHZ))return 0;
    return bg_wind_select(w,BG_TRUMPET);
}
void bg_wind_retrigger(bg_wind *w){
    w->pluck_pending=1;
    if(w->model<BG_WIND_MODELS || presets[w->model].exciter==BOW)w->breath_q8=0;
}
void bg_wind_controls(bg_wind *w,int16_t pressure,int16_t color,int gate){
    w->pressure=(int16_t)clip(pressure,0,32767);w->color=(int16_t)clip(color,0,32767);w->gate=(uint8_t)!!gate;
}
static int32_t read_at(const bg_wind_bore *b,uint32_t delay){
    uint32_t d=delay>>16,frac=delay&65535u;
    int32_t a=b->ring[(b->write-d)&MASK],c=b->ring[(b->write-d-1u)&MASK];
    /* Difference limited to +/-65534, use half-resolution fraction to avoid overflow. */
    return a+(int32_t)((c-a)*(int32_t)(frac>>1)/Q);
}
static int32_t read_bore(const bg_wind_bore *b,int32_t correction){
    return read_at(b,(uint32_t)clip((int32_t)b->delay_q16+correction,2<<16,(BG_WIND_CAPACITY-3u)<<16));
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
static bg_frame pipe_tick(bg_wind *w){
    const bg_wind_preset *p=&presets[w->model];
    int32_t target=w->gate?(int32_t)w->pressure*256:0;
    int32_t diff=target-w->breath_q8;
    w->breath_q8+=diff>=0?(diff>>p->attack_shift):-((-diff)>>p->release_shift);
    if(!w->gate&&w->breath_q8<512)w->breath_q8=0;
    const int32_t breath=w->breath_q8/256;
    const int32_t color=w->color_q8/256;
    const int32_t loss=clip(p->loss-(color-16384)/4,1200,22000);
    const int32_t correction=2*(p->loss-loss);
    int32_t a=read_bore(&w->bore[0],correction),b=0;
    if(p->secondary)b=read_bore(&w->bore[1],correction);
    int32_t s=bg_sine_q15(w->phase);
    w->phase+=w->step;
    const int32_t drive=clip(p->pulse+(color-16384)/2+breath/8,1500,30000);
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

/* Original reduced traveling-string models. A pluck is a finite triangular
 * displacement/noise burst (no continuous seed); bow drive uses relative
 * string velocity and a nonlinear stick-slip approximation, with a weak
 * periodic phase seed for tuning during this uncalibrated preview. */
static void begin_pluck(bg_wind *w,const string_profile *p){
    for(unsigned c=0;c<2;++c){
        const uint32_t len=w->bore[c].delay_q16>>16;
        w->pluck_total[c]=(uint16_t)clip((int32_t)len,4,BG_WIND_CAPACITY-3u);
        w->pluck_remaining[c]=w->pluck_total[c];
        /* Tone selects the physical pluck location; latch at the attack. */
        const int32_t point=clip(p->pluck_pos-(w->color-16384)/3,1200,16000);
        w->pluck_position[c]=(uint16_t)clip((int32_t)((uint32_t)w->pluck_total[c]*(uint32_t)point/32768u),1,w->pluck_total[c]-1);
    }
    w->pluck_level=w->pressure;
}
static int32_t pluck_tick(bg_wind *w,const bg_wind_preset *p,unsigned c){
    if(!w->pluck_remaining[c])return 0;
    const unsigned n=w->pluck_total[c]-w->pluck_remaining[c];
    const int32_t tri=n<w->pluck_position[c]?(int32_t)(n*32767u/w->pluck_position[c])
        :(int32_t)((w->pluck_total[c]-n)*32767u/(w->pluck_total[c]-w->pluck_position[c]));
    const int32_t pick=mul(noise(w),mul(p->noise,(int32_t)((uint32_t)w->pluck_remaining[c]*32767u/w->pluck_total[c])));
    --w->pluck_remaining[c];
    return mul(mul(clip((tri-16384)*2+pick,-32767,32767),w->pluck_level),p->drive);
}
static int32_t bow_tick(bg_wind *w,const bg_wind_preset *p,int32_t returned,int32_t breath){
    /* Bow/friction force changes sign with relative velocity; high speed
     * reduces adhesion. Seed is deliberately retained for reliable pitch. */
    const int32_t velocity=mul(returned,21000);
    const int32_t seed=(int32_t)(w->phase>>16)-32768;
    const int32_t relative=clip(6000+breath/5+(w->color_q8/256)/4-velocity+mul(seed,12500),-32767,32767);
    const int32_t mag=relative<0?-relative:relative;
    const int32_t friction=mul(relative,32767-mul(mag,24000));
    const int32_t contact=clip(mul(seed,p->pulse)+mul(friction,23000-p->pulse/3)+mul(noise(w),p->noise),-32767,32767);
    const int32_t exc=clip(contact-w->exc_x+mul(w->exc_y,32725),-32767,32767);
    w->exc_x=contact;w->exc_y=exc;
    return mul(mul(exc,breath),p->drive);
}
static int32_t buzzing_bridge(int32_t x,int32_t amount){
    /* Unilateral soft contact: jawari-like asymmetry, not a sampled buzz. */
    const int32_t contact=x>0?x-mul(mul(x,x),21000):x;
    return mix(x,contact,amount);
}
static bg_frame string_tick(bg_wind *w){
    const bg_wind_preset *p=&presets[w->model];
    const string_profile *s=&strings[w->model-BG_WIND_MODELS];
    if(w->gate && (!w->string_gate || w->pluck_pending) && p->exciter==PLUCK)
        begin_pluck(w,s);
    w->string_gate=w->gate;w->pluck_pending=0;
    const int32_t target=w->gate?(int32_t)w->pressure*256:0;
    const int32_t diff=target-w->breath_q8;
    w->breath_q8+=diff>=0?(diff>>p->attack_shift):-((-diff)>>p->release_shift);
    if(!w->gate&&w->breath_q8<512)w->breath_q8=0;
    const int32_t color=w->color_q8/256;
    const int32_t loss=clip(p->loss-(color-16384)/4,1200,22000);
    const int32_t correction=2*(p->loss-loss);
    int32_t a=read_bore(&w->bore[0],correction),b=p->secondary?read_bore(&w->bore[1],correction):0;
    const int32_t inject=p->exciter==PLUCK?pluck_tick(w,p,0):bow_tick(w,p,a,w->breath_q8/256);
    w->phase+=w->step;
    const int32_t ra=reflect(&w->bore[0],a,loss);
    const int32_t bridge=buzzing_bridge(ra,s->buzz/4);
    write_bore(&w->bore[0],inject+mul(bridge,w->string_gain[0])+mul(b,p->coupling));
    if(p->secondary){
        const int32_t rb=reflect(&w->bore[1],b,loss);
        const int32_t excitation2=p->exciter==PLUCK?mul(pluck_tick(w,p,1),s->second_drive):mul(inject,s->second_drive);
        write_bore(&w->bore[1],excitation2+mul(rb,w->string_gain[1])+mul(a,p->coupling));
    }
    const int32_t pickup=read_at(&w->bore[0],w->string_tap_delay_q16);
    const int32_t main=clip(a-mul(pickup,7500),-32767,32767);
    const int32_t body=p->secondary?mix(main,b,s->second_mix):main;
    const int32_t radiated=buzzing_bridge(body,s->buzz);
    /* Body/radiation filters are outside the feedback path. */
    w->body_low=mix(w->body_low,radiated,s->body_a);
    w->body_mid=mix(w->body_mid,radiated,s->body_b);
    const int32_t low=mix(radiated,w->body_low,s->body_mix);
    const int32_t band=w->body_mid-w->body_low;
    const int32_t raw=clip(low+mul(band,9500)+mul(inject,3000)
                         +mul(radiated-w->bridge_previous,p->radiation),-32767,32767);
    w->bridge_previous=radiated;
    const int32_t hp=clip(raw-w->dc_x+mul(w->dc_y,32700),-32767,32767);
    w->dc_x=raw;w->dc_y=hp;
    const int16_t dry=(int16_t)(mul(hp,p->trim)/2);
    return (bg_frame){dry,bg_allpass_tick(&w->spatial,dry)};
}
bg_frame bg_wind_tick(bg_wind *w){
    if(w->glide.total)glide_tick(w);
    /* Smooth timbre continuously (~2.7 ms at 48k), not the pluck event. */
    const int32_t diff=(int32_t)w->color*256-w->color_q8;
    if(diff)w->color_q8+=diff/128+(diff>0?1:-1);
    return w->model<BG_WIND_MODELS?pipe_tick(w):string_tick(w);
}
