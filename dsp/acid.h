/* SPDX-License-Identifier: GPL-3.0-only
 * The silver box behind the didgeridoo: a saw as deep as the drone, four poles that
 * squelch, an envelope that opens them at every trigger, and accents. It has no clock of
 * its own: what comes in at TRIG is the rhythm, and without a cable there is no box, only
 * the didgeridoo. Between the triggers the drone goes on, for two and a half seconds after the last. */
#ifndef BG_ACID_H
#define BG_ACID_H
#include "fixed.h"
#include "../core/sine.h"
typedef struct {
    int32_t pole[4];                        /* 16 bits, Q8 */
    int32_t g,g_goal,k,env;                 /* Q15, Q15, Q12, Q27 */
    int32_t fold,fold_goal;                 /* how far what comes out is folded, 32768 is up to the top of the sine and no further */
    int32_t loud;                           /* an accent pushes the output as well, Q10 */
    int32_t place,wide,bite;                /* where the filter rests and how far the envelope goes, octaves Q12; resonance Q12 */
    uint16_t air;                           /* how long the drone goes on after a trigger, 1/6 ms */
    int32_t on;                             /* 0 without a cable: then none of this is there */
    uint8_t hard,pace;
} bg_acid;
static inline void bg_acid_hit(bg_acid *a,int32_t force,int hard){a->env=lim(force,0,32767)<<12;a->hard=(uint8_t)hard;a->air=15000;}
/* Every eighth sample of 48 kHz. fall: 128 is a plain 85 ms, or 43 for an accent. */
static inline void bg_acid_slow(bg_acid *a,uint32_t step,int32_t fall){
    a->env-=(a->env>>(a->hard?15:16))*fall;   /* an accent is higher and shorter */
    const int32_t env=a->env>>12,k=a->bite+(a->hard?env/16:0);
    const int64_t g=((int64_t)(step/1304u)*pow2(lim(a->place+a->wide/128*(env/256),-12000,36000)))>>16; /* it follows the note */
    a->g_goal=g>24000?24000:g<60?60:(int32_t)g;
    a->fold_goal=30000+env*3+(a->bite-9000)*2;    /* a stroke folds it further, and so does the resonance */
    a->k+=(k-a->k)/8;
    a->loud+=((a->hard?1536+env/12:1536)-a->loud)/8;
}
static inline int32_t bg_acid_soft(int32_t x){x=lim(x,-32767,32767);return x-((x*((x*x)>>15))>>15)/3;}
static inline int32_t bg_acid_tick(bg_acid *a,int32_t in,int32_t breath,uint32_t phase,uint32_t step){
    int32_t saw=(int32_t)(phase>>16)-32768;
    if(phase<step){const int32_t t=32767-(int32_t)(phase/((step>>15)+1u));saw+=(t*t)>>15;}               /* BLEP: round the corner on both sides */
    else if(0u-phase<step){const int32_t t=32767-(int32_t)((0u-phase)/((step>>15)+1u));saw-=(t*t)>>15;}
    saw=bg_scale(saw,lim(breath,0,32767))*2/5;            /* as loud as it is blown, a third when played normally */
    a->g+=(a->g_goal-a->g)>>5;a->fold+=(a->fold_goal-a->fold)>>5;
    const int32_t g=a->g*4096;
    /* What the resonance takes from the bass is put back. */
    int32_t x=bg_acid_soft(((in*3/4+saw)/2*(1024+a->k/8)>>9)-((a->pole[3]>>8)*(a->k/4)>>10))*256;
    for(unsigned i=0;i<4u;++i)x=a->pole[i]+=bg_hi((x-a->pole[i])*32,g);
    /* Filter first, then the folder: what opens the filter also folds the drone, and the ringing with it. */
    return bg_sine_q15((uint32_t)((x>>8)*a->loud/1024)*(uint32_t)a->fold)*3/8;
}
#endif
