/* SPDX-License-Identifier: GPL-3.0-only
 * A partner for the sound of a model, at the full rate: noise, a ring modulator,
 * a pitch shifter, a phase modulator or an oscillator, all tuned to the note that plays. It
 * sits before the feedback network (dsp/warp.h), so what it makes also goes
 * round there and back into the instrument. */
#ifndef BG_TWIST_H
#define BG_TWIST_H
#include <stdint.h>
#define BG_TWIST_LINE 4096u
enum { BG_T_NOISE,   /* the sound times noise; the ratio is how many samples each value lasts */
       BG_T_RING,    /* the sound times a sine; ratio to the note, Q12 */
       BG_T_SHIFT,   /* the sound at another pitch next to itself; ratio Q12 */
       BG_T_PHASE,   /* a sine at a ratio to the note bends the phase of the sound */
       BG_T_OSC };   /* a band-limited saw, or square, that follows the loudness */
#define BG_T_SQUARE 0x8000u /* added to the ratio of an oscillator */
typedef struct {
    int32_t depth,goal;       /* 0..32767 */
    uint32_t phase,step,seed;
    int32_t half,inverse,place,glide,swing;
    int32_t noise,heard;
    uint16_t at,every,count;
    uint8_t kind,square,running;
    int16_t line[BG_TWIST_LINE];
} bg_twist;
void bg_twist_clear(bg_twist *t);
/* note: 32-bit phase increment per sample. */
void bg_twist_set(bg_twist *t,unsigned kind,int32_t depth,uint32_t ratio,uint32_t note);
/* Mixes in place. Costs nothing and changes nothing while the depth is zero. */
void bg_twist_tick(bg_twist *t,int32_t io[2]);
#endif
