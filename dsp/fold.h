/* SPDX-License-Identifier: GPL-3.0-only
 * Folds inside one single cycle of whatever plays. The shaper knows how high the
 * last cycle came and how long it lasted, and works within that: a held note stays
 * exactly periodic, so nothing is added but its own partials, however soft or loud
 * it is, and it never gets higher than it was. No clipping, no drive. */
#ifndef BG_FOLD_H
#define BG_FOLD_H
#include <stdint.h>
#include "fixed.h"
enum { BG_FOLD_NONE,
       BG_FOLD_CREASE,   /* the wave turns back at its own height, more often the further it goes */
       BG_FOLD_PULSE,    /* the wave becomes a block: to the left of the knob a narrow pulse, to the right a wide one. What comes
                          * out moves the edge of the next, so the width goes along with the loop */
       BG_FOLD_REWIND,   /* the cycle is read forward and back again, a whole number of times */
       BG_FOLD_SELF };   /* the wave points out which part of its own cycle is heard */
/* What else moves the place where the wave is folded; all begin again with every cycle. */
enum { BG_PUSH_NONE,
       BG_PUSH_SYNC,     /* hard sync: climbs to ratio times the note as the knob opens, and is silent when the cycle ends, so nothing jumps */
       BG_PUSH_FM,       /* frequency modulation by a sine at a whole ratio, deeper as the knob opens */
       BG_PUSH_PD };     /* the same sine with its phase distorted: first slow, then fast */
typedef struct {
    uint8_t kind,inside;                /* inside the feedback network, or in front of it */
    uint8_t knob,times;                 /* what opens it; REWIND: turns in a cycle */
    int16_t left,right;                 /* how far at both ends of the knob, Q15; closed at noon */
    int8_t turn;                        /* where the all-pass stands, times the note; below zero the wave pushes itself back */
    uint8_t folds;                      /* how often each half of the wave turns back, all the way open */
    int8_t skew;                        /* symmetry: 0 folds up and down alike, odd partials stay odd; to +-100 one
                                         * half folds before the other, which brings the even ones */
    uint8_t push,ratio;                /* an oscillator that pushes the fold, and how often it goes round in a cycle */
} bg_crease;
/* The height and the course of the cycle, for one signal. */
typedef struct {
    uint32_t phase;
    int32_t high,peak,level,inverse;    /* so far, of the last cycle, smoothed, 2^39 over it */
    int32_t in,out,lift;                /* average size before and after, and what makes them equal (Q12) */
    int32_t depth,goal,wet,drive;       /* Q15, Q15, Q15, Q12 */
    int32_t point;                      /* the wave as a place, +-32767 */
    int32_t feed,rest,sway;             /* how far it pushes itself; the all-pass, and how far it turns that */
    int32_t last,was,cell;              /* what came out last; the mean of the last two, or it would whistle at half the rate; what the
                                         * all-pass holds */
    int32_t race;                       /* of what pushes, to the note, Q12; 0 none */
    uint8_t push,pulse;int8_t side;     /* a pulse: to which side the knob stands, -1 narrow */
    int32_t skew;                       /* where the fold has its middle, 2^30 a quarter turn; of a pulse its edge, Q15 */
    int32_t root,ear,lean;              /* the all-pass of the second output as an angle, and how far the wave turns it */
} bg_crest;
void bg_crest_clear(bg_crest *c);
/* Every sample first; then either fold or place. */
void bg_crest_step(bg_crest *c,uint32_t note,int32_t x);
/* Every 16 samples. */
void bg_crest_slow(bg_crest *c,uint32_t note,const bg_crease *how);
int32_t bg_crest_fold(bg_crest *c,int32_t x);
/* Where to read, +-32767 of the largest stroke, already times the depth. */
int32_t bg_crest_place(bg_crest *c,const bg_crease *how);
/* The second output through an all-pass at the same place, that the wave turns: within
 * every cycle the sound goes round the head. It is a rotation, so however fast it turns,
 * nothing is added and nothing lost; the first output stays as it is. Closed it does nothing. */
typedef struct {int32_t hold,s,c;uint32_t at;} bg_ear;
void bg_ear_turn(bg_ear *e,const bg_crest *c);
static inline int32_t bg_ear_tick(bg_ear *e,const bg_crest *c,int32_t x){
    if(!(e->at++&7u))bg_ear_turn(e,c);
    const int32_t old=e->hold;
    e->hold=bg_scale(x,e->s)-bg_scale(old,e->c);
    return bg_scale(x,e->c)+bg_scale(old,e->s);
}
#define BG_FOLD_LINE 1024u
typedef struct {
    const bg_crease *how;uint8_t running;
    uint32_t at,note;
    int32_t stroke,goal,dc[2];          /* samples, Q12; and what stands still, Q8 */
    bg_crest crest;
    int16_t line[2][BG_FOLD_LINE+2u];   /* the last value stands in front as well */
} bg_fold;
void bg_fold_clear(bg_fold *f,const bg_crease *how);
void bg_fold_set(bg_fold *f,int32_t depth,int32_t side);
/* note: phase increment per sample. Mixes in place. */
void bg_fold_tick(bg_fold *f,uint32_t note,int32_t io[2]);
#endif
