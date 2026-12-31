/* SPDX-License-Identifier: GPL-3.0-only
 * Two-pole fixed-point resonator: body formants and struck-bowl modes. */
#ifndef BG_RESONATOR_H
#define BG_RESONATOR_H
#include <stdint.h>
typedef struct {
    int32_t a1, a2, b;       /* Q29 */
    int32_t y1, y2;          /* output history, 14 fractional bits */
    int32_t x1, x2;
} bg_resonator;
/* Clears only the history. */
void bg_resonator_clear(bg_resonator *r);
/* Unity-peak band-pass at a fixed frequency (a body or bell formant). */
void bg_resonator_band(bg_resonator *r,uint32_t rate,uint32_t millihz,uint32_t bandwidth_millihz);
/* Freely decaying mode driven by a force pulse with the given area in
 * samples; the ring starts near the pulse height. Modes above 0.3 * rate
 * are silenced instead of aliased. History is kept, so it can be retuned. */
void bg_resonator_mode(bg_resonator *r,uint32_t rate,uint32_t millihz,uint32_t t60_ms,uint32_t area);
int32_t bg_resonator_band_tick(bg_resonator *r,int32_t x);
/* The same for several that hear one input: the caller keeps its last two values and
 * passes the difference with the one before last. */
int32_t bg_resonator_band_step(bg_resonator *r,int32_t change);
int32_t bg_resonator_mode_tick(bg_resonator *r,int32_t x);
#endif
