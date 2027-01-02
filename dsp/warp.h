/* SPDX-License-Identifier: GPL-3.0-only
 * A second, impossible acoustic space around an instrument: two delay lines and
 * a set of all-pass filters in one strong feedback loop, tuned to the note that
 * plays. What passes through can be fed back into the instrument itself. The
 * network runs at half the 96 kHz rate; the plain sound passes at full rate. */
#ifndef BG_WARP_H
#define BG_WARP_H
#include <stdint.h>
#include "fold.h"
#define BG_WARP_LINE 4096u
#define BG_WARP_STAGES 6u
#define BG_WARP_BUCKETS 2048u
#define BG_WARP_ECHO 4096u   /* at a quarter of the network rate: a third of a second */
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
/* An organ in the way back: a filter or a delay that every round trip passes. None
 * of them gives more than it gets, so the loop stays as safe as it was. */
enum { BG_GILL_NONE,
       BG_GILL_LOW,      /* lets the lows through, up to a place that moves */
       BG_GILL_BAND,     /* favours one region */
       BG_GILL_KEY,      /* Sallen and Key: a low-pass that screams, with diodes in its own way back */
       BG_GILL_GATE,     /* a lamp and a cell that sees it: what a stroke lights gets through, loudness and highs
                         * together. One that rests over a quarter open is for held notes, and rings less */
       BG_GILL_HIGH,     /* lets the highs through */
       BG_GILL_SPLIT,    /* read at two places: a comb that slides over the partials */
       BG_GILL_WOW,      /* the length of the loop sways, as under water */
       BG_GILL_ECHO,     /* comes back once more, much later */
       BG_GILL_BUCKET }; /* the same, but handed on from bucket to bucket on a clock: slow is long and dark */
typedef struct {
    uint8_t kind,knob;                  /* which knob opens or closes it as well */
    int16_t low,high;                   /* filters: octaves above the note, Q8. SPLIT and WOW: high is the
                                         * largest part of the loop, Q15. ECHO and BUCKET: ms, and how much, Q15 */
    int16_t rest,follow,sway,turn;      /* how open: by itself, by loudness, by its own swing, by the knob; Q15 */
    uint16_t rate;                      /* of that swing, thousandths of a hertz */
} bg_gill;
typedef struct {
    int32_t length[2],goal[2],next[2],cross;  /* samples, Q12; on the way from length to next */
    int32_t rung;                             /* where the span rests, octaves in Q12 */
    int32_t feed,bend,fold,glide,wet,feed_goal,bend_goal,fold_goal,wet_goal,back,back_goal;
    int32_t low[2],dc[2],size,returned;
    int32_t heard,made,lift;                  /* loudness before and after, and what makes them equal (Q12) */
    uint32_t grain;
    int32_t held,stay,raise,late[2][4];
    uint16_t at,bucket;
    uint8_t kind,stretch,running,half;
    uint8_t drive,soft; /* extra return gain Q6, knee = 16384 >> soft */
    int32_t edge,still; /* the tanh of the way back off its middle: a narrow pulse one way and a wide one the other; and what stands still of that */
    const bg_gill *gill;
    uint32_t note,swing;
    int32_t open,turn,cut,key_gain,near,band,apart,echo,echo_goal,quarter,heard_echo;
    int32_t shown;                            /* what the drawing may do with it, 0 at rest, +-32767 */
    const bg_crease *crease;bg_crest crest;    /* a fold in the way back; 0 for none */
    int32_t ring[BG_WARP_STAGES][16];
    int16_t a[BG_WARP_LINE],b[BG_WARP_LINE];
    int16_t late_line[BG_WARP_ECHO];          /* last: only cleared for who has an echo */
} bg_warp;
void bg_warp_clear(bg_warp *w);
/* kind and stretch (1..15) choose the wiring, ratio (Q12) the second line's
 * length. step is the note as a 32-bit phase increment per network step. turn is
 * where the knob of the gill stands, +-32767. */
void bg_warp_set(bg_warp *w,unsigned kind,unsigned stretch,uint32_t ratio,uint32_t step,const int16_t amount[BG_W_COUNT],const bg_gill *gill,int32_t turn);
/* A fold on every round trip; depth 0..32767. */
void bg_warp_fold(bg_warp *w,const bg_crease *how,int32_t depth,int32_t side);
/* Mixes in place. Costs nothing while all amounts are zero. returned is what
 * the instrument should take in with its next sample, about 16 bits. aim is the
 * peak level a held note ought to have, zero for sounds that fade by themselves. */
void bg_warp_tick(bg_warp *w,int32_t io[2],int32_t aim);
#endif
