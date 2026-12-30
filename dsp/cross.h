/* SPDX-License-Identifier: GPL-3.0-only
 * Cross modulation for what is plucked or struck. The object is one oscillator,
 * a sine at a ratio to its note the other, and each bends the phase of the other:
 * the sine listens to the object, and the object is read through a short delay
 * that follows the sine. Loud it clangs, and as it dies it turns plain. */
#ifndef BG_CROSS_H
#define BG_CROSS_H
#include <stdint.h>
#define BG_CROSS_LINE 1024u
typedef struct {
    uint32_t phase,step,note;
    int32_t swing,goal;             /* half the stroke of the delay, samples Q12 */
    int32_t heard,stroke;           /* how loud it is; how much of the stroke that opens, Q15 */
    uint32_t at;
    int16_t line[2][BG_CROSS_LINE+2u]; /* the last value stands in front as well */
} bg_cross;
void bg_cross_clear(bg_cross *c);
/* note: phase increment per sample; ratio Q12; depth 0..32767. Mixes in place. */
void bg_cross_tick(bg_cross *c,uint32_t note,uint32_t ratio,int32_t depth,int32_t io[2]);
#endif
