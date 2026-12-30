/* SPDX-License-Identifier: GPL-3.0-only
 * The last picture: what went wrong, to be photographed. It uses nothing of the
 * rest of the program, because the rest may be what broke. */
#ifndef BG_CRASH_H
#define BG_CRASH_H
#include <stdint.h>
enum {BG_CRASH_TEST,BG_CRASH_CPU,BG_CRASH_IRQ,BG_CRASH_SCREEN,BG_CRASH_SOUND,BG_CRASH_HEAVY,BG_CRASH_CLOCK,BG_CRASH_DMA,BG_CRASHES};
typedef struct {
    uint32_t pc,lr;          /* where it was, and who had called */
    uint32_t cfsr,hfsr,address; /* the processor's own fault registers */
    uint32_t seconds;
    uint16_t detail;         /* exception number, or the clock step that failed */
    uint8_t code,model,load; /* model from 0; load in percent */
    uint8_t dial[7];         /* knobs: 00 left, 80 noon, FF right */
    const char *build;       /* at most four characters */
} bg_crash;
/* 128 x 64 pixels in page order, bit 0 on top. */
void bg_crash_draw(uint8_t frame[1024],const bg_crash *c);
#endif
