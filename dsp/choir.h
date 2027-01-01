/* SPDX-License-Identifier: GPL-3.0-only
 * A choir in the hall of the toadstools. Six singers stand in it and take breath from
 * what is played: the louder that was, the fuller they sing, and they let go more slowly than
 * they came. They hold the note that is played, folded into one octave, each a few
 * cents off with a vibrato of its own, and one mouth shapes them, from ooh to aah.
 * They sing into the tank and never hear it, so nothing climbs as a shimmer does and
 * nothing runs away. At a quarter of the 96 kHz rate. */
#ifndef BG_CHOIR_H
#define BG_CHOIR_H
#include <stdint.h>
#define BG_SINGERS 6u
#define BG_FORMANTS 4u
typedef struct {
    int32_t level;                      /* 0 away, 1024 here */
    uint32_t note,sung;                 /* phase steps: asked, and where they are */
    int32_t heard,breath,swell,mouth;
    uint32_t clock,grain;
    struct {uint32_t phase,step;int32_t loud;} singer[BG_SINGERS];
    struct {int32_t f,loud,low,band;} vowel[BG_FORMANTS];
    int32_t throat;
} bg_choir;
/* millihz: the note. */
void bg_choir_note(bg_choir *c,uint32_t millihz);
/* Adds to n samples on their way into the tank; fresh at the first of every four, when
 * what moves takes a step. here: whether this room has one. open: 0 ooh, 32767 aah.
 * many: how far apart they are. hold: how long they go on. */
void bg_choir_sing(bg_choir *c,int32_t *io,unsigned n,int fresh,int here,int32_t open,int32_t many,int32_t hold);
#endif
