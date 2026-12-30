/* SPDX-License-Identifier: GPL-3.0-only
 * What survives switching off: the model, the space, and a spare copy of the
 * module's calibration. Only the layout; reading and writing is the target's.
 *
 * The settings memory of the module also holds its one and only calibration.
 * BrainGuide keeps to the last 256 bytes, in pieces of 32: two for the state,
 * used in turn so that the older one is whole while the newer is written, four
 * for the spare calibration, two unused. It takes them only if they are blank or
 * carry its name. */
#ifndef BG_KEEP_H
#define BG_KEEP_H
#include "controls.h"
#define BG_KEEP_AT 0x7F00u      /* the end of any memory up to 32 KiB: spare address bits are ignored */
#define BG_KEEP_BYTES 256u
#define BG_KEEP_PIECE 32u
enum {BG_KEEP_SPARE=2,BG_KEEP_SPARES=4};
typedef struct {uint8_t model;int16_t space[BG_ROOM];} bg_kept;
typedef struct {
    uint8_t ours,usable,next;   /* next: the piece the next state goes to */
    uint8_t spare;              /* a whole spare calibration was found */
    uint8_t known;              /* `last` is a state that was found or written */
    uint32_t count;
    bg_kept last;
    uint8_t calibration[BG_CAL_BYTES];
} bg_keep;
/* Looks through the 256 bytes. */
void bg_keep_open(bg_keep *k,const uint8_t bytes[BG_KEEP_BYTES]);
/* Writes piece n of the spare calibration, 0 to 3, into piece[]. */
void bg_keep_spare(uint8_t piece[BG_KEEP_PIECE],const uint8_t calibration[BG_CAL_BYTES],unsigned n);
/* The state as piece k->next. Once it is stored, call bg_keep_stored. */
void bg_keep_state(const bg_keep *k,uint8_t piece[BG_KEEP_PIECE],const bg_kept *now);
void bg_keep_stored(bg_keep *k,const bg_kept *now);
int bg_keep_same(const bg_kept *a,const bg_kept *b);
#endif
