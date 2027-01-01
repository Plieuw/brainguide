/* SPDX-License-Identifier: GPL-3.0-only
 * Reverb from sixteen delay lines that all feed each other. Every pass each line
 * receives a mix of all sixteen (a 16 x 16 Hadamard matrix, which keeps energy
 * exactly), so echoes multiply sixteenfold per round. Runs at a quarter of the 96 kHz rate. */
#ifndef BG_SPACE_H
#define BG_SPACE_H
#include <stdint.h>
#include "choir.h"
enum { BG_AIR, BG_WOOD, BG_TIDE, BG_CHOIR /* the tide, and who sings in it */ };
#define BG_SPACE_LINES 16u
#define BG_SPACE_SAMPLES 35249u
#define BG_SPACE_DIFFUSER 1400u
#define BG_SPACE_EARLY 2048u
typedef struct {uint32_t length,goal,reach,weights;uint16_t start,capacity,write;int16_t carry;int32_t gain,low;} bg_space_way;
typedef struct {
    bg_space_way way[BG_SPACE_LINES];
    uint16_t diffuse_at[4],early_at;
    uint32_t near,smear;
    uint32_t wander;                      /* slow drift of four lines */
    int32_t size,decay,tone,mix;          /* smoothed, 0..32767 */
    int32_t to_size,to_decay,to_tone,to_mix;
    int32_t feed,damp,held,wet[2],rise[2],next[2],keep,rumble;
    uint8_t quarter,turn,pace,room;
    int32_t colour,knee; /* room transition and linear region in the tank */
    bg_choir choir;
    int16_t early[BG_SPACE_EARLY],diffuser[BG_SPACE_DIFFUSER],line[BG_SPACE_SAMPLES];
} bg_space;
void bg_space_init(bg_space *s);
/* All 0..32767. size: a box of a few milliseconds to a vast hall. decay: a tenth
 * of a second to endless; the last tenth of the range grows by itself. tone: dark
 * to open. mix: 0 is a bypass, the middle keeps the dry sound whole. */
void bg_space_set(bg_space *s,int32_t size,int32_t decay,int32_t tone,int32_t mix);
/* In place, 96 kHz, two channels. Any length is valid on a computer. On the
 * module n is a multiple of 16; what is left over stays dry. */
void bg_space_run(bg_space *s,int32_t (*io)[2],unsigned n);
static inline void bg_space_tick(bg_space *s,int32_t io[2]){int32_t (*const one)[2]=(int32_t (*)[2])(void *)io;bg_space_run(s,one,1);}
#endif
