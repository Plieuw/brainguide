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
} bg_crease;
/* The height and the course of the cycle, for one signal. */
typedef struct {
    uint32_t phase;
    int32_t high,peak,level,inverse;    /* so far, of the last cycle, smoothed, 2^39 over it */
    int32_t in,out,lift;                /* average size before and after, and what makes them equal (Q12) */
    int32_t depth,goal,wet,drive;       /* Q15, Q15, Q15, Q12 */
    int32_t point;                      /* the wave as a place, +-32767 */
} bg_crest;
void bg_crest_clear(bg_crest *c);
/* Every sample first; then either fold or place. */
void bg_crest_step(bg_crest *c,uint32_t note,int32_t x);
/* Every 16 samples. */
void bg_crest_slow(bg_crest *c);
int32_t bg_crest_fold(bg_crest *c,int32_t x);
/* Where to read, +-32767 of the largest stroke, already times the depth. */
int32_t bg_crest_place(const bg_crest *c,const bg_crease *how);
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
