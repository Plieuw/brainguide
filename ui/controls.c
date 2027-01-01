/* SPDX-License-Identifier: GPL-3.0-only
 * Default scaling, thresholds and the calibration layout are from BRAINIAC
 * (Nuno Zimas, MIT), which read them from the stock 1.0.3 program. */
#include "controls.h"
#include "glide.h"
#include "../dsp/fixed.h"
#include "../core/sine.h"
#define ONE 4096
#define SEMI 4096
static const int32_t offsets[BG_CALS]={102,105308,0,0,0,0,1638,2007};
static const int32_t slopes[BG_CALS]={-4219,-245760,-245760,-4096,-6554,-6554,-2458,-2458};
BG_SELDOM void bg_controls_init(bg_controls *c){
    uint8_t *p=(uint8_t *)c;for(unsigned i=0;i<sizeof *c;++i)p[i]=0;
    for(unsigned i=0;i<BG_CALS;++i){c->offset[i]=offsets[i];c->slope[i]=slopes[i];}
    c->space[0]=11000;c->space[1]=21000;c->space[2]=10000;c->space[3]=6500; /* a small room, not much of it */
    for(unsigned i=0;i<BG_ROOM;++i)c->value[1][i]=c->space[i]*512;
    c->value[0][4]=32768*256;
}
void bg_controls_resume(bg_controls *c,unsigned model,const int16_t space[BG_ROOM]){
    if(model<BG_ALL_MODELS)c->anchor=(uint8_t)model;
    for(unsigned i=0;i<BG_ROOM;++i){c->space[i]=space[i];c->value[1][i]=space[i]*512;}
}
/* The knobs of the space layer, in the order size, tone, decay, mix, glissando. */
static const uint8_t layer[BG_ROOM]={BG_IN_HARMONICS,BG_IN_TIMBRE,BG_IN_MORPH,BG_IN_FM_AMOUNT,BG_IN_FREQ};
#define FULL (65535*256)
BG_SELDOM int bg_controls_shift(bg_controls *c,int held){
    if(!held==!c->shift)return 0;
    const int used=c->touched!=0;
    c->shift=held!=0;c->touched=0;
    for(unsigned i=0;i<BG_ROOM;++i){
        c->was[i]=c->pressed[i]=c->input[layer[i]];
        c->waiting|=(uint16_t)(1u<<(i+BG_ROOM*c->shift));
    }
    return !held&&used;
}
/* The value a knob should give its own function right now. A knob that stands
 * elsewhere than the value of its layer never makes it jump and is never dead: the
 * value goes the same way, by the same share of what is left on that side, until
 * the two meet. They always do, at the end of the turn at the latest. */
static int32_t own(bg_controls *c,unsigned i){
    const int32_t now=c->input[layer[i]],was=c->was[i],d=now-was;
    const unsigned bit=1u<<(i+BG_ROOM*c->shift);int32_t *const v=&c->value[c->shift][i];
    if(c->shift&&!((c->touched>>i)&1u)){
        if(mag(now-c->pressed[i])<500*256)return c->value[0][i];
        c->touched|=(uint8_t)(1u<<i);
    }
    if(c->waiting&bit){
        if(d>0&&was<FULL)*v+=(int32_t)((int64_t)(FULL-*v)*d/(FULL-was));
        else if(d<0&&was>0)*v+=(int32_t)((int64_t)*v*d/was);
        if(mag(now-*v)<300*256)c->waiting&=(uint16_t)~bit;
    }
    if(!(c->waiting&bit))*v=now;
    c->was[i]=now;
    if(c->shift)c->space[i]=(int16_t)lim(*v>>9,0,32767);
    return c->value[0][i];
}
/* IEEE single to Q12 without floating point. Out of range gives INT32_MAX. */
static int32_t q12(const uint8_t *p){
    const uint32_t b=(uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
    const int32_t e=(int32_t)((b>>23)&255u)-127-23+12;
    const uint32_t m=(b&0x7fffffu)|0x800000u;
    int32_t v;
    if(!(b&0x7fffffffu))return 0;
    if(e>5)return INT32_MAX;
    v=e>=0?(int32_t)(m<<e):e>-31?(int32_t)(m>>-e):0;
    return b>>31?-v:v;
}
BG_SELDOM int bg_controls_calibrate(bg_controls *c,const uint8_t raw[BG_CAL_BYTES]){
    int32_t o[BG_CALS],s[BG_CALS];
    for(unsigned i=0;i<BG_CALS;++i){
        o[i]=q12(raw+10u*i);s[i]=q12(raw+10u*i+4u);
        const int32_t room=i==BG_CAL_VOCT||i==BG_CAL_FM?12*SEMI:ONE*3/10;
        if(o[i]==INT32_MAX||s[i]==INT32_MAX||mag(o[i]-offsets[i])>=room)return 0;
        if((s[i]<0)!=(slopes[i]<0)||mag(s[i])<=mag(slopes[i])/4*3||mag(s[i])>=mag(slopes[i])/4*5)return 0;
    }
    for(unsigned i=0;i<BG_CALS;++i){c->offset[i]=o[i];c->slope[i]=s[i];}
    c->calibrated=1;
    return 1;
}
uint32_t bg_pitch_millihz(int32_t s){
    /* C3 = 130.813 Hz in half semitones, Q4 millihertz: 0.2 cent at worst. */
    static const uint32_t step[25]={2093005,2154334,2217461,2282438,2349318,2418158,2489016,2561950,2637020,2714291,2793826,2875691,2959955,
        3046689,3135963,3227854,3322438,3419792,3520000,3623144,3729310,3838587,3951066,4066841,4186009};
    s=lim(s,-36*SEMI,60*SEMI);
    int32_t octave=0;
    while(s<0){s+=12*SEMI;--octave;}
    while(s>=12*SEMI){s-=12*SEMI;++octave;}
    const uint32_t i=(uint32_t)s/2048u,f=(uint32_t)s%2048u;
    uint32_t v=step[i]+(uint32_t)(((uint64_t)(step[i+1u]-step[i])*f)>>11);
    v=octave>=0?v<<octave:v>>-octave;
    return (v+8u)>>4;
}
void bg_controls_bank(bg_controls *c){c->anchor=(uint8_t)((c->anchor+BG_WIND_MODELS)%BG_ALL_MODELS);}
void bg_controls_model(bg_controls *c){
    c->anchor=(uint8_t)(c->anchor/BG_WIND_MODELS*BG_WIND_MODELS+(c->anchor%BG_WIND_MODELS+1u)%BG_WIND_MODELS);
}
void bg_controls_strike(bg_controls *c){c->queued=1;c->settle=0;}
static int32_t centred(int32_t q8){return (q8>>7)-65535;}       /* -65535..65535 */
static int32_t jack(const bg_controls *c,unsigned cal,unsigned in){
    return c->offset[cal]+(int32_t)((int64_t)c->slope[cal]*centred(c->input[in])/65535);
}
static int16_t wide(int32_t q12v){return (int16_t)lim(q12v*8,-32767,32767);}
/* Small knobs: nothing around noon, gentle near it. */
#define ALL 32767      /* a cable, or the FM knob by itself: all there is */
/* What comes from inside, TIMBRE and MORPH, in eighths at the end of the turn. The
 * owner wants reach; less than all is for those that turn to noise or fall silent
 * before that (tools/bench/noise.c). */
static int32_t inside(unsigned model,unsigned i){
    static const uint8_t end[BG_ALL_MODELS][2]={
        {8,8},{8,8},{8,8},{8,8},{8,8},{4,8},{8,8},{8,8},{8,8},{8,8},
        {8,8},{4,4},{8,8},{8,8},{8,8},{8,8},{8,8},{4,3},{8,8},{8,8},
        {8,4},{4,4},{8,8},{8,3},{8,8},{8,8},{8,8},{8,3},{4,3},{8,8}};
    return model<BG_ALL_MODELS?end[model][i]*ALL/8:0;
}
/* The three small knobs snap to nothing over a wide middle, some twenty degrees to
 * either side: a knob that is a little off must not let anything in. top: how much
 * the end of the turn gives, of 32767. */
static int16_t attenuverter(int32_t q8,int squared,int32_t top){
    const int32_t x=centred(q8),edge=9830;
    if(mag(x)<edge)return 0;
    const int32_t v=(int32_t)((int64_t)(mag(x)-edge)*32767/(65535-edge));
    const int32_t y=(int32_t)((int64_t)(squared?(int32_t)((int64_t)v*v/32767):v)*top/32767);
    return (int16_t)(x<0?-y:y);
}
/* 0 V is C3 for everything that plays notes. A drum or cymbal has its own size:
 * there 0 V is its natural note, and the pitch CV moves from that. */
static int32_t natural(const bg_wind *w){
    static const int8_t note[BG_SOLID_MODELS]={-16,6,-3,2,-5,-4,-13,-1,19,-5};
    return w->model<BG_MODEL_COUNT?0:note[w->model-BG_MODEL_COUNT]*SEMI;
}
/* FREQ rests on pure intervals over 0 V: root, thirds, fourth, fifth, sixth and
 * octave, and the same notes an octave lower. Every stop has an equal share of the
 * turn, some 25 degrees. The pitch only moves in the last 15 percent between two
 * of them, so in between is possible but has to be meant. */
static int32_t tune(const bg_controls *c){
    static const int32_t stop[7]={0,12929,15823,20400,28752,36223,12*SEMI}; /* 1 6/5 5/4 4/3 3/2 5/3 2 */
    const int32_t at=(int32_t)((int64_t)(centred(c->value[0][4])+65535)*12*4096/131070);
    const int32_t low=lim(at/4096,0,11),into=lim((at-low*4096-1741)*4096/614,0,4096);
    const int32_t a=stop[low%6]+(low/6-1)*12*SEMI,b=stop[low%6+1]+(low/6-1)*12*SEMI;
    return a+(b-a)*into/4096;
}
/* Too low for this model: play the nearest octave that fits its string. */
static uint32_t fit(const bg_wind *w,int32_t semitones){
    uint32_t f=bg_pitch_millihz(semitones);
    while(f>4000000u)f/=2u;
    for(unsigned i=0;i<4u&&!bg_wind_fits(w,f);++i)f*=2u;
    return f;
}
/* One new reading of a knob. A knob at rest gives one value, not a cloud of them:
 * the value stays put while the reading moves inside a band around it, and follows
 * at once when it is pushed out. The band is as wide as this knob needs; it is
 * learned from how much three readings in a row are off a straight line, so that
 * turning does not count as noise. */
static BG_SELDOM void turn(bg_controls *c,unsigned k,int32_t x){
    const int32_t bend=mag(x-2*c->pot[k].one+c->pot[k].two),most=4*c->pot[k].rough+64*256,d=x-c->pot[k].fast;
    c->pot[k].two=c->pot[k].one;c->pot[k].one=x;
    if(mag(d)<300*256)c->pot[k].rough+=((bend>most?most:bend)-c->pot[k].rough)/32;
    c->pot[k].fast=mag(d)>300*256?x:c->pot[k].fast+d/2;
    const int32_t band=lim(c->pot[k].rough*3/2,6*256,200*256),off=c->pot[k].fast-c->pot[k].rest;
    if(off>band)c->pot[k].rest+=off-band;else if(off<-band)c->pot[k].rest+=off+band;
    /* The last bit of the turn counts as the end: not every knob gets there.
     * FREQ has its own wide ends, see tune(). */
    c->pot[k].goal=!k?c->pot[k].rest:lim((int32_t)((int64_t)(c->pot[k].rest-500*256)*65535/64535),0,FULL);
}
static void smooth(bg_controls *c,const uint16_t *in){
    static const uint8_t knob[BG_POTS]={BG_IN_FREQ,BG_IN_TIMBRE,BG_IN_MORPH,BG_IN_TIMBRE_AMOUNT,BG_IN_FM_AMOUNT,BG_IN_MORPH_AMOUNT,BG_IN_HARMONICS};
    if(!c->started)for(unsigned k=0;k<BG_POTS;++k){
        const int32_t x=(int32_t)in[knob[k]]*256;
        c->pot[k].one=c->pot[k].two=c->pot[k].fast=c->pot[k].rest=x;c->pot[k].rough=16*256;
        turn(c,k,x);c->input[knob[k]]=c->pot[k].goal;
    }
    /* A knob a time; the converter has a new reading of each about as often. */
    c->pot_turn=(uint8_t)((c->pot_turn+1u)%BG_POTS);
    turn(c,c->pot_turn,(int32_t)in[knob[c->pot_turn]]*256);
    for(unsigned k=0;k<BG_POTS;++k)c->input[knob[k]]+=(c->pot[k].goal-c->input[knob[k]])/4;
    for(unsigned i=BG_IN_FM_CV;i<=BG_IN_VOCT;++i){
        const int32_t x=(int32_t)in[i]*256,d=x-c->input[i];
        if(!c->started||i==BG_IN_TRIG)c->input[i]=x;
        /* Pitch: a step is taken at once, noise is averaged away. */
        else if(i==BG_IN_VOCT)c->input[i]+=mag(d)>200*256?d:d/16;
        else c->input[i]+=d/2;
    }
}
static void models(bg_controls *c,unsigned trig,int rising){
    /* About one model per 1/12 of the input's half range; a third of a step of
     * hysteresis keeps a noisy CV from flipping between two models. */
    const int32_t v=jack(c,BG_CAL_MODEL,BG_IN_MODEL_CV)*12,now=c->model_offset*ONE;
    int32_t want=c->model_offset;
    if(mag(v-now)>ONE*5/6)want=lim((v+(v<0?-ONE/2:ONE/2))/ONE,-12,12);
    if(c->restless)--c->restless;
    if(want!=c->model_seen){if(c->restless<120u)c->restless=(uint8_t)(c->restless+8u);c->model_seen=(int8_t)want;c->model_wait=0;}
    else if(c->model_wait<30u)++c->model_wait;
    /* A sequencer sends the trigger and the voltage at the same moment, and the voltage is the
     * later one of the two here. So a trigger leaves the choice open for eight milliseconds.
     * Noise or a fast wave never stands still: there a trigger takes what it finds, at once. */
    if(rising&&c->restless>60u){c->model_offset=(int8_t)want;c->choose=0;}
    else if(rising)c->choose=12;else if(c->choose)--c->choose;
    if(want!=c->model_offset&&(!trig||c->choose)){
        if(c->model_wait>=(trig?2u:30u))c->model_offset=(int8_t)want;
        else if(trig){c->queued=1;c->settle=1;}    /* the stroke is for the new one */
    }
    c->wanted=(uint8_t)((c->anchor+c->model_offset+2*(int)BG_ALL_MODELS)%(int)BG_ALL_MODELS);
}
/* As the instrument does it, and only where it can: a trombone, a bow, a voice, loose lips, a
 * bent string or a pressed skin slides; keys, valves, frets, pipes and a harp go by
 * half tones; a bowl, a cymbal or an anvil is the size it is. */
unsigned bg_controls_gliss(unsigned model){
    static const uint8_t way[BG_ALL_MODELS]={2,1,2,1,2,2,1,2,1,1, 2,1,1,1,1,2,1,1,0,2, 0,0,1,1,0,0,0,1,0,1};
    return model<BG_ALL_MODELS?way[model]:0u;
}
/* The same note in the octave where it will sound: too low is played higher, and what
 * a skin or a sheet can not reach lower. Sliding goes between those, without a leap. */
static int32_t sounding(const bg_wind *w,int32_t held,int32_t rest){
    const uint32_t f=bg_pitch_millihz(held+rest);uint32_t g=fit(w,held+rest);
    if(w->model>=BG_MODEL_COUNT)g=bg_solid_range(w->model-BG_MODEL_COUNT,g);
    for(uint32_t x=f;x*3u/2u<g;x*=2u)held+=12*SEMI;
    for(uint32_t x=f;x>g/2u*3u;x/=2u)held-=12*SEMI;
    return held;
}
/* The note as it sounds on its way to c->held. Every step takes the same time,
 * whatever its size: 20 ms to two seconds. Bends and vibrato are followed at once. */
static BG_SELDOM int32_t slid(bg_controls *c,const bg_wind *w){
    const unsigned way=bg_controls_gliss(w->model);const int32_t v=c->space[4],was=c->goal;
    c->goal=c->held;
    if(!way||v<BG_GLIDE_MIN||!c->slides){c->at=c->held;c->lift=0;c->slides=1;return c->held;}
    if(mag(c->held-was)>SEMI/2){
        const int32_t rest=tune(c)+natural(w);
        c->at=sounding(w,c->at,rest);c->lift=sounding(w,c->held,rest)-c->held;
        c->pace=mag(c->held+c->lift-c->at)/bg_glide_ticks(v)+1; /* updates, 1500 a second */
    }else if(c->at==was+c->lift)c->at=c->held+c->lift;
    const int32_t to=c->held+c->lift;
    c->at+=lim(to-c->at,-c->pace,c->pace);
    const int32_t left=c->at-to;
    return way==1u?c->at:to+(left+(left<0?-SEMI/2:SEMI/2))/SEMI*SEMI;
}
BG_SELDOM void bg_controls_selected(bg_controls *c,bg_wind *w){
    const uint32_t f=fit(w,c->held+tune(c)+natural(w));
    (void)bg_wind_pitch(w,f);
    c->applied=c->held+tune(c);c->slides=0;
    /* Struck models speak when chosen, unless a trigger cable is in charge. The
     * engine's own opening stroke is at a default pitch, so it is cancelled. */
    if(bg_wind_struck(w->model)){
        w->pluck_pending=0;w->string_gate=1;
        if(!c->hold)c->queued=1;
    }
}
/* Force, Q12: 0 silent, 4096 natural, 8192 as far past it as the engine goes.
 * The input's full scale is taken to be about 8 V, so 5 V is near 0.62. */
static int32_t bent(int32_t v,int32_t knee){
    if(v<=0)return 0;
    if(v<knee){const int32_t x=v*4096/knee;return (x+x*x/4096)/2;} /* finer control where it is soft */
    return lim(4096+(v-knee)*4096/(ONE*96/100-knee),0,8192);
}
/* TRIG: an ordinary 5 V gate is an ordinary stroke, whatever its exact height. */
static int32_t touched(int32_t v){
    const int32_t knee=ONE*62/100,flat=ONE*3/100;
    if(v>knee-flat&&v<knee+flat)return 4096;
    const int32_t x=v<knee?bent(v+flat,knee):4096+(v-knee-flat)*4096/(ONE*96/100-knee-flat);
    return lim(x,400,8192);
}
/* LEVEL: natural near 3.6 V, so a 5 V envelope already leans past it. */
static int32_t leaned(int32_t v){return bent(v-ONE/100,ONE*45/100);}
static int16_t force(int32_t x){
    x=lim(x,0,8192);
    return (int16_t)(x<=4096?BG_NATURAL*x/4096:BG_NATURAL+(32767-BG_NATURAL)*(x-4096)/4096);
}
/* Everyone rings where it lives, and only lungs go in and out. The others take their air
 * another way, and that is what the loudness does to the reverb: one level, c->air, that
 * comes and goes in its own time. As it wakes up all of them are the same small room. */
static BG_SELDOM void place(bg_controls *c,const bg_wind *w){
    static const uint8_t pace[5][2]={{0,0},{12,13},{9,11},{0,12},{12,8}}; /* up and down, as powers of two of 0.7 ms */
    int32_t to[4]={c->space[0],c->space[2],c->space[3],c->space[1]}; /* size, decay, mix, tone */
    const unsigned home=bg_wind_home(w->model);
    const int32_t loud=w->critter.energy,left=lim(29490-to[1],0,29490)/128; /* up to where it would ring by itself */
    if(home!=c->home){c->home=(uint8_t)home;c->move=192;c->air=0;for(unsigned i=0;i<4u;++i)c->from[i]=c->ring[i];}
    int32_t air=c->air>>12;
    if(home==BG_COLONY&&loud>1800)c->air+=(air*(32767-air)>>15)*8; /* fed: every one becomes two, until the dish is full */
    else{
        const int32_t d=((home==BG_DREAM?loud>1200?0:32767:home==BG_COLONY?0:lim(loud*6,0,32767))<<12)-c->air;
        c->air+=d>>pace[home][d<0];
    }
    if(home==BG_COLONY&&c->air<512<<12)c->air=512<<12;
    air=c->air>>20;                                /* 0..127 */
    switch(home){
    case BG_LUNGS: /* in and out, four seconds at rest and two when it works hard */
        c->tide+=636000u+(uint32_t)loud*40u;to[2]+=to[2]/128*(bg_sine_q15(c->tide)/256)/8;break;
    case BG_TREE:{ /* pores in the leaves: they open in the light and close hours later, without a beat. Every
                    * layer of leaves takes its share of the sound: bare it rings longest */
        const int32_t bare=32767-to[1];to[1]=(((bare*bare)>>15)*bare>>15)*9/10;to[2]+=to[2]/128*air/4;break;}
    case BG_SEA: /* gills: the water only goes one way, and the faster the more air there is in it */
        to[0]+=air*8;to[3]+=to[3]/128*(air-32)/2;break;
    case BG_COLONY: /* no organ at all, straight through the wall: what counts is how many there are */
        to[1]+=left*(air-2)*4/5;break;
    default: /* silence puts it to sleep, and what still sounds goes on and on; a stroke wakes it */
        to[1]+=left*air*4/5;to[2]+=(32767-to[2])/128*air/4;break;
    }
    /* Another home: an eighth of a second to get there. The knobs themselves never wait. */
    for(unsigned i=0;i<4u;++i)c->ring[i]=to[i]+(c->from[i]-to[i])/192*c->move;
    if(c->move)--c->move;
    bg_space_set(w->space,c->ring[0],c->ring[1],c->ring[3],c->space[3]<400?0:c->ring[2]);
}
unsigned bg_controls_update(bg_controls *c,bg_wind *w,const uint16_t in[BG_INPUTS],unsigned jacks){
    smooth(c,in);
    const unsigned trig=jacks&BG_JACK_TRIG;
    const int32_t pulse=jack(c,BG_CAL_TRIG,BG_IN_TRIG),pitch=jack(c,BG_CAL_VOCT,BG_IN_VOCT);
    int rising=0;
    if(!c->started){c->held=c->base=c->previous=pitch;c->applied=-(1<<28); /* nothing sounds as asked yet */c->started=1;c->gate=!trig;}
    if(trig){
        if(!c->hold){c->hold=1;c->gate=0;c->last=pulse;c->since=0;} /* hold: 1 idle, more while a short pulse is stretched */
        const int32_t climb=pulse-c->last;c->last=pulse;
        if(c->since<255u)++c->since;
        if(pulse>ONE/10){
            /* The rise from low, or a sudden step up on top of a held gate. */
            if(!c->gate||(climb>ONE*15/100&&c->since>8u)){
                rising=1;c->hold=120;c->peak=0;c->since=0;c->late=4;  /* 80 ms: a trigger still gives a breath */
            }
            c->gate=1;
        }else if(pulse<ONE/20)c->gate=0;
        if(c->hold>1u)--c->hold;
        if(c->gate&&(c->settle||rising)&&pulse>c->peak)c->peak=pulse;
        /* Still climbing: listen up to 2.7 ms longer. Slower than that is soft. */
        if(!rising&&c->settle==1u&&climb>ONE/25&&c->late){--c->late;++c->settle;}
        /* Blown and bowed models follow the voltage for as long as it is held; a
         * struck one keeps the force of its stroke, unless it is pressed harder. */
        const int32_t now=touched(pulse),hit=touched(c->peak);
        if(rising)c->touch=now;
        else if(c->settle)c->touch=hit>c->touch?hit:c->touch;
        else if(c->gate){
            if(!bg_wind_struck(w->model))c->touch+=(now-c->touch)/4;
            else if(now>c->touch)c->touch+=(now-c->touch)/16;
            else if(now<hit)c->touch=hit;
        }
    }else{c->hold=0;c->gate=1;c->touch=4096;}
    if(rising){c->queued=1;c->settle=2;}           /* 1.3 ms for the pitch CV and the top of the edge */
    else if(c->settle)--c->settle;
    models(c,trig,rising);

    int32_t set[BG_ROOM];for(unsigned i=0;i<BG_ROOM;++i)set[i]=own(c,i);
    if(w->space)place(c,w);
    bg_panel p;bg_panel_center(&p);p.alive=1;
    for(unsigned i=0;i<3u;++i){ /* noon is noon, three percent to either side, and leaving it is no jump */
        const int32_t x=centred(set[i]),edge=1966,y=mag(x)<edge?0:(int32_t)((int64_t)(mag(x)-edge)*16384/(65535-edge));
        p.knob[i]=(int16_t)lim(16384+(x<0?-y:y),0,32767);
    }
    p.knob[BG_KNOB_BITE]=attenuverter(set[3],(jacks&BG_JACK_FM)!=0,ALL);
    const int32_t h=jack(c,BG_CAL_HARMONICS,BG_IN_HARMONICS_CV)*2;
    p.cv[BG_KNOB_HARMONICS]=mag(h)<ONE*3/50?0:wide(h);
    p.cv[BG_KNOB_TIMBRE]=wide(jack(c,BG_CAL_TIMBRE,BG_IN_TIMBRE_CV));
    p.cv[BG_KNOB_MORPH]=wide(jack(c,BG_CAL_MORPH,BG_IN_MORPH_CV));
    p.cv[BG_KNOB_BITE]=wide(jack(c,BG_CAL_FM,BG_IN_FM_CV)/38);
    /* A synced model hears the FM jack at one volt an octave, times the FM knob. */
    if(jacks&BG_JACK_FM)p.sync=(int16_t)lim((int32_t)((int64_t)jack(c,BG_CAL_FM,BG_IN_FM_CV)*p.knob[BG_KNOB_BITE]/ALL/12),-20480,20480);
    p.timbre_amount=attenuverter(c->input[BG_IN_TIMBRE_AMOUNT],1,jacks&BG_JACK_TIMBRE?ALL:inside(w->model,0));
    p.morph_amount=attenuverter(c->input[BG_IN_MORPH_AMOUNT],1,jacks&BG_JACK_MORPH?ALL:inside(w->model,1));
    p.patched=(uint8_t)((jacks&BG_JACK_TIMBRE?1u<<BG_KNOB_TIMBRE:0u)|(jacks&BG_JACK_MORPH?1u<<BG_KNOB_MORPH:0u)|(jacks&BG_JACK_FM?1u<<BG_KNOB_BITE:0u));
    /* LEVEL sets how hard the player leans, TRIG how hard each note is struck. */
    const int32_t lean=jacks&BG_JACK_LEVEL?leaned(jack(c,BG_CAL_LEVEL,BG_IN_LEVEL_CV)):4096;
    p.level=force((int32_t)((int64_t)lean*c->touch/4096));
    for(unsigned i=0;i<3u;++i)c->dial[i]=(int16_t)lim(2*((int32_t)p.knob[i]-16384),-32767,32767);
    c->dial[BG_KNOB_BITE]=attenuverter(set[3],0,32767);
    if(w->model!=BG_TRUMPET||!(jacks&BG_JACK_TIMBRE))c->dial[5]=attenuverter(c->input[BG_IN_TIMBRE_AMOUNT],1,32767); /* the display shows the knob */
    if(w->model!=BG_TRUMPET||!(jacks&BG_JACK_MORPH))c->dial[6]=attenuverter(c->input[BG_IN_MORPH_AMOUNT],1,32767);
    c->dial[4]=(int16_t)lim(centred(c->value[0][4])/2,-32767,32767);
    bg_wind_panel(w,&p);
    bg_wind_controls(w,p.level,16384,trig?(c->gate||c->hold>1u)&&!(c->queued&&c->settle):1); /* opens with the note, once */

    /* A string that waits for a trigger keeps its note when the pitch CV steps
     * on early, but follows bends and vibrato. FREQ always retunes. */
    const int struck=bg_wind_struck(w->model),waits=trig&&w->model>=BG_WIND_MODELS;
    if(!waits||mag(pitch-c->base)<SEMI*4/5)c->held=pitch;
    /* No trigger cable: a settled step of the pitch CV strikes. */
    c->steady=mag(pitch-c->previous)<SEMI/8?(uint8_t)(c->steady<200u?c->steady+1u:200u):0u;
    c->previous=pitch;
    if(!trig&&struck&&c->steady>=3u&&mag(pitch-c->base)>SEMI/2)c->queued=1;
    if(!struck&&!trig)c->base=pitch;
    if(w->model!=c->wanted)return c->wanted;
    if(c->queued&&!c->settle){
        c->queued=0;c->held=c->base=pitch;
        c->applied=slid(c,w)+tune(c);
        (void)bg_wind_note(w,fit(w,c->applied+natural(w)));
        return c->wanted;
    }
    const int32_t now=slid(c,w)+tune(c);
    /* A quarter of a cent. A skin or a sheet on its way is retuned every fourth time: that is a lot of work. */
    if(mag(now-c->applied)>10&&(w->model<BG_MODEL_COUNT||c->at==c->held+c->lift||!(++c->skipped&3u))){
        c->applied=now;
        (void)bg_wind_glide(w,fit(w,now+natural(w)),2);
    }
    return c->wanted;
}
