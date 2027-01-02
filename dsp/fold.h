/* SPDX-License-Identifier: GPL-3.0-only
 * Folds inside one single cycle of whatever plays. The shaper knows how high the
 * last cycle came and how long it lasted, and works within that: a held note stays
 * exactly periodic, so nothing is added but its own partials, however soft or loud
 * it is, and it never gets higher than it was. No clipping, no drive. */
#ifndef BG_FOLD_H
#define BG_FOLD_H
#include <stdint.h>
enum { BG_FOLD_NONE,
       BG_FOLD_CREASE,   /* the wave turns back at its own height, more often the further it goes */
       BG_FOLD_REWIND,   /* the cycle is read forward and back again, a whole number of times */
       BG_FOLD_SELF };   /* the wave points out which part of its own cycle is heard */
typedef struct {
    uint8_t kind,inside;                /* inside the feedback network, or in front of it */
    uint8_t knob,times;                 /* what opens it; REWIND: turns in a cycle */
    int16_t left,right;                 /* how far at both ends of the knob, Q15; closed at noon */
    int8_t turn;                        /* where the all-pass stands, times the note; below zero the wave pushes itself back */
} bg_crease;
/* The height and the course of the cycle, for one signal. */
typedef struct {
    uint32_t phase;
    int32_t high,peak,level,inverse;    /* so far, of the last cycle, smoothed, 2^39 over it */
    int32_t in,out,lift;                /* average size before and after, and what makes them equal (Q12) */
    int32_t depth,goal,wet,drive;       /* Q15, Q15, Q15, Q12 */
    int32_t point;                      /* the wave as a place, +-32767 */
    int32_t feed,rest,sway;             /* how far it pushes itself; the all-pass, and how far it turns that */
    int32_t was,cell;                   /* what came out last, and what the all-pass holds */
} bg_crest;
void bg_crest_clear(bg_crest *c);
/* Every sample first; then either fold or place. */
void bg_crest_step(bg_crest *c,uint32_t note,int32_t x);
/* Every 16 samples. */
void bg_crest_slow(bg_crest *c,uint32_t note,int32_t turn);
int32_t bg_crest_fold(bg_crest *c,int32_t x);
/* The heart of it, at its own height of 32768: fold, tanh, all-pass and feedback as one
 * curve. What comes out is pushed back into the place where the next sample is folded,
 * and turns the all-pass it just went through. The all-pass stands at a multiple of
 * the note, so the shape is the same over the whole keyboard; and less comes back than went
 * in, so it always settles on the one cycle. */
int32_t bg_crest_knit(bg_crest *c,int32_t at);
/* Where to read, +-32767 of the largest stroke, already times the depth. */
int32_t bg_crest_place(bg_crest *c,const bg_crease *how);
#define BG_FOLD_LINE 1024u
typedef struct {
    const bg_crease *how;uint8_t running;
    uint32_t at,note;
    int32_t stroke,goal,dc[2];          /* samples, Q12; and what stands still, Q8 */
    bg_crest crest;
    int16_t line[2][BG_FOLD_LINE+2u];   /* the last value stands in front as well */
} bg_fold;
void bg_fold_clear(bg_fold *f,const bg_crease *how);
void bg_fold_set(bg_fold *f,int32_t depth);
/* note: phase increment per sample. Mixes in place. */
void bg_fold_tick(bg_fold *f,uint32_t note,int32_t io[2]);
#endif
