/* SPDX-License-Identifier: GPL-3.0-only
 * Three more feedback points inside an instrument. Each listens at one place,
 * sends what it hears through two all-pass filters and plays it back in at
 * another place. The filters are rotations, so they neither add nor lose energy
 * however fast their angle moves; and the angle of each follows the sound of
 * the previous one, in a ring. That makes the three one nonlinear whole. */
#ifndef BG_KNOTS_H
#define BG_KNOTS_H
#include <stdint.h>
#define BG_KNOTS 3u
typedef struct {
    int16_t cell[BG_KNOTS][2][16];
    int32_t depth[BG_KNOTS],goal[BG_KNOTS]; /* signed, Q15: how much comes back */
    int32_t angle[BG_KNOTS],fold[BG_KNOTS]; /* resting angle; how far the sound turns it */
    int32_t made[BG_KNOTS],dc[BG_KNOTS],heard[BG_KNOTS];
    int32_t limit;                          /* above this level nothing more comes back */
    uint8_t stretch[BG_KNOTS],at,running;
} bg_knots;
void bg_knots_clear(bg_knots *k);
void bg_knots_set(bg_knots *k,unsigned i,int32_t depth,int32_t angle,int32_t fold,unsigned stretch);
/* One step, at half the audio rate. in and out are about 16 bits. Not needed,
 * and out is zero, while nothing is running. */
void bg_knots_tick(bg_knots *k,const int32_t in[BG_KNOTS],int32_t out[BG_KNOTS]);
#endif
