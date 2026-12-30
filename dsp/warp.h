/* SPDX-License-Identifier: GPL-3.0-only
 * A second, impossible acoustic space around an instrument: two delay lines and
 * a set of all-pass filters in one strong feedback loop, tuned to the note that
 * plays. What passes through can be fed back into the instrument itself. The
 * network runs at half the 96 kHz rate; the plain sound passes at full rate. */
#ifndef BG_WARP_H
#define BG_WARP_H
#include <stdint.h>
#define BG_WARP_LINE 4096u
#define BG_WARP_STAGES 6u
/* How the parts are wired. Two of them have no all-pass at all in the loop. */
enum { BG_WARP_SPRING,   /* one line behind six stretched all-passes: chirps, bent partials */
       BG_WARP_TWIN,     /* two plain lines that rotate into each other */
       BG_WARP_NEST,     /* a line around an all-pass that is itself a long line */
       BG_WARP_BRAID };  /* two crossing lines, each with its own all-passes */
/* Signed amounts, -32767..32767, all zero for the plain instrument. */
enum { BG_W_FEED,        /* feedback; negative inverts it: hollow, an octave lower */
       BG_W_BEND,        /* all-pass coefficient, or the angle between two lines */
       BG_W_SPAN,        /* loop length, two octaves either way; it rests on octaves and fifths */
       BG_W_FOLD,        /* the sound itself turns the coefficients */
       BG_W_SHIFT,       /* every round trip comes back higher or lower, by an octave or a fifth */
       BG_W_BACK,        /* return into the instrument */
       BG_W_COUNT };
typedef struct {
    int32_t length[2],goal[2],next[2],cross;  /* samples, Q12; on the way from length to next */
    int32_t rung;                             /* where the span rests, octaves in Q12 */
    int32_t feed,bend,fold,glide,wet,feed_goal,bend_goal,fold_goal,wet_goal,back,back_goal;
    int32_t low[2],dc[2],size,returned;
    int32_t heard,made,lift;                  /* loudness before and after, and what makes them equal (Q12) */
    uint32_t grain;
    int32_t held,stay,raise,late[2][4];
    uint16_t at;
    uint8_t kind,stretch,running,half;
    int32_t ring[BG_WARP_STAGES][16];
    int16_t a[BG_WARP_LINE],b[BG_WARP_LINE];
} bg_warp;
void bg_warp_clear(bg_warp *w);
/* kind and stretch (1..15) choose the wiring, ratio (Q12) the second line's
 * length. step is the note as a 32-bit phase increment per network step. */
void bg_warp_set(bg_warp *w,unsigned kind,unsigned stretch,uint32_t ratio,uint32_t step,const int16_t amount[BG_W_COUNT]);
/* Mixes in place. Costs nothing while all amounts are zero. returned is what
 * the instrument should take in with its next sample, about 16 bits. aim is the
 * peak level a held note ought to have, zero for sounds that fade by themselves. */
void bg_warp_tick(bg_warp *w,int32_t io[2],int32_t aim);
#endif
