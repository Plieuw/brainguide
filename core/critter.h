/* SPDX-License-Identifier: GPL-3.0-only
 * What the creature on the display does, done to the sound. Animals run on the
 * same clock in both, each at the pace of its kind, faster when it plays loud. A jellyfish that
 * squeezes itself sounds squeezed; a heart beats twice. Movements touch timbre
 * and loudness only, never the pitch. */
#ifndef BG_CRITTER_H
#define BG_CRITTER_H
#include <stdint.h>
#define BG_MOVES 3u
#define BG_LOUD 255u                      /* a target of its own: loudness */
enum { BG_STILL,
       BG_WAVE,                           /* to and fro */
       BG_GULP,                           /* a quick squeeze, a slow release */
       BG_FLOW,                           /* never the same twice: three waves at once */
       BG_SPARK,                          /* a ninth of the time: something runs past */
       BG_RISE,                           /* climbs, and is gone */
       BG_FLINCH,                         /* full at the touch, gone in a fifth of a second */
       BG_CURLED,                         /* full at the touch, takes a second to let go */
       BG_GROW };                         /* the other way round */
typedef struct {uint8_t target,kind,rate;int8_t depth;} bg_move; /* rate: turns per turn of the clock; depth: percent */
typedef struct {bg_move move[BG_MOVES];uint8_t again,force;} bg_critter_kind; /* again: extra touches; force: percent of the one before */
typedef struct {
    uint32_t clock;                       /* 2^32 per turn, as bg_ui.turn is 2^16 */
    int32_t energy,flinch,curled;         /* 0..16384; 0..32767 in Q8 */
    int32_t since,gap,wait;               /* in steps: last touch, time between the last two, until the next beat */
    int32_t strength;uint8_t left;
} bg_critter;
extern const bg_critter_kind bg_critters[];
#define BG_PLANT 15u                      /* up to this pace it grows more than it moves */
extern const uint16_t bg_tempo[][2];      /* at rest and at its loudest; the last one is the lung */
void bg_critter_clear(bg_critter *c);
/* The player strikes, plucks or blows: force 0..32767. */
void bg_critter_touch(bg_critter *c,unsigned model,int32_t force);
/* 1500 times a second, with the present mean level. Nonzero: strike again, this hard. */
int32_t bg_critter_step(bg_critter *c,unsigned model,int32_t loud);
/* What movement i adds to its target now, signed 16 bits. */
int32_t bg_critter_moves(const bg_critter *c,unsigned model,unsigned i);
#endif
