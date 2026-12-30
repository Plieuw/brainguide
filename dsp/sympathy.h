/* SPDX-License-Identifier: GPL-3.0-only
 * Strings nobody plays. At most five, each tuned to one note, hear what sounds
 * and ring along when a partial of it is theirs. They stand outside every
 * feedback path, so they can not howl. */
#ifndef BG_SYMPATHY_H
#define BG_SYMPATHY_H
#include <stdint.h>
#include "resonator.h"
#define BG_SYMPATHY 5u
typedef struct {
    uint32_t count,turn;
    int32_t depth,goal;             /* how loud, Q15, and where that is heading */
    int32_t heard,x1,x2,now[2],step[2];
    bg_resonator string[BG_SYMPATHY];
} bg_sympathy;
/* note: as in MIDI, 60 is middle C; ends at the first zero; t60_ms: how long they ring. */
void bg_sympathy_set(bg_sympathy *s,uint32_t rate,const uint8_t note[BG_SYMPATHY],uint32_t t60_ms);
/* Adds to io. The strings themselves move at a quarter of the rate: they are low. */
void bg_sympathy_tick(bg_sympathy *s,int32_t io[2]);
#endif
