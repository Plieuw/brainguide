/* SPDX-License-Identifier: GPL-3.0-only
 * The nervous system of a model: eight coupled organs that listen to the knobs,
 * to the sound and to every parameter, and that every parameter listens to.
 * At rest it does nothing; aroused, it starts to breathe, swing and wander. */
#ifndef BG_ORGANISM_H
#define BG_ORGANISM_H
#include <stdint.h>
#define BG_ORGANS 8u
enum { BG_O_BODY, BG_O_TOUCH, BG_O_TIME, BG_O_TENSION,      /* fed by the four knobs */
       BG_O_BREATH, BG_O_LOUD, BG_O_BRIGHT, BG_O_SPACE };   /* fed by playing and sound */
typedef struct {
    int32_t state[BG_ORGANS];                 /* Q8 of -32767..32767 */
    int16_t weight[BG_ORGANS][4];             /* own, and three neighbours; Q12 */
    uint16_t pace[BG_ORGANS];                 /* steps to follow */
    int8_t taste[32][3];                      /* how parameters listen, percent */
    int16_t arousal;                          /* 0 at rest .. 32767 */
} bg_organism;
/* Every kind (model) grows its own wiring, always the same one. */
void bg_organism_grow(bg_organism *o,unsigned kind);
/* One control step (about 1500 a second). sense: what each organ feels;
 * slowness: -32767..32767, four times faster to four times slower. */
void bg_organism_step(bg_organism *o,const int32_t sense[BG_ORGANS],int32_t arousal,int32_t slowness);
/* What parameter i is told, zero at rest. */
int32_t bg_organism_tells(const bg_organism *o,unsigned i);
/* State of one organ, scaled by the arousal; for a display. */
int32_t bg_organism_organ(const bg_organism *o,unsigned i);
#endif
