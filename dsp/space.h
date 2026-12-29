/* SPDX-License-Identifier: GPL-3.0-only
 * Reverb from sixteen delay lines that all feed each other. Every pass each line
 * receives a mix of all sixteen (a 16 x 16 Hadamard matrix, which keeps energy
 * exactly), so echoes multiply sixteenfold per round. Runs at half rate. */
#ifndef BG_SPACE_H
#define BG_SPACE_H
#include <stdint.h>
#define BG_SPACE_LINES 16u
#define BG_SPACE_SAMPLES 35249u
#define BG_SPACE_DIFFUSER 1400u
#define BG_SPACE_EARLY 2048u
typedef struct {
    int16_t line[BG_SPACE_SAMPLES],diffuser[BG_SPACE_DIFFUSER],early[BG_SPACE_EARLY];
    struct {uint32_t length,goal;uint16_t start,capacity,write;int16_t carry;int32_t gain,low;} way[BG_SPACE_LINES];
    uint16_t diffuse_at[4],early_at;
    uint32_t wander;                      /* slow drift of four lines */
    int32_t size,decay,tone,mix;          /* smoothed, 0..32767 */
    int32_t to_size,to_decay,to_tone,to_mix;
    int32_t feed,damp,held,wet[2],next[2],rumble;
    uint8_t half,turn,loud;
} bg_space;
void bg_space_init(bg_space *s);
/* All 0..32767. size: a box of a few milliseconds to a vast hall. decay: a tenth
 * of a second to endless; the last tenth of the range grows by itself. tone: dark
 * to open. mix: 0 is a bypass, the middle keeps the dry sound whole. */
void bg_space_set(bg_space *s,int32_t size,int32_t decay,int32_t tone,int32_t mix);
/* In place, 48 kHz, two channels. */
void bg_space_tick(bg_space *s,int32_t io[2]);
#endif
