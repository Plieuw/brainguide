/* SPDX-License-Identifier: GPL-3.0-only
 * 128 x 64 pixels in page order, bit 0 on top, and what everybody who draws on
 * them needs. */
#ifndef BG_CANVAS_H
#define BG_CANVAS_H
#include "../core/sine.h"
#include "../dsp/fixed.h"
/* Sine and cosine, +-16383, 65536 to the turn; and r times that. */
static inline int32_t S(int32_t a){return bg_sine_q15((uint32_t)a<<16)/2;}
static inline int32_t C(int32_t a){return S(a+16384);}
static inline int32_t rs(int32_t r,int32_t a){return r*S(a)/16384;}
static inline int32_t rc(int32_t r,int32_t a){return r*C(a)/16384;}
/* 0 to 256 between two moments, soft at both ends. */
static inline int32_t ease(int32_t t,int32_t from,int32_t to){
    const int32_t x=lim((t-from)*256/(to-from),0,256);
    return x*x*(768-2*x)/65536;
}
/* Grey on a display that only knows on and off, as a newspaper prints it: the
 * threshold of a dot, 0..63. Every bit of its place counts, the lowest most. */
static inline int32_t bg_raster(int32_t x,int32_t y){
    const int32_t q=x^y;
    return (q&1)<<5|(y&1)<<4|(q&2)<<2|(y&2)<<1|(q&4)>>1|(y&4)>>2;
}
/* If set, 1024 bytes that remember which dots were drawn, light or dark. */
extern uint8_t *bg_cover;
void bg_dot(uint8_t *f,int32_t x,int32_t y,int on);
void bg_ink(uint8_t *f,int32_t x,int32_t y,int32_t shade); /* 0 dark to 64 white */
void bg_line(uint8_t *f,int32_t x,int32_t y,int32_t x1,int32_t y1);
void bg_disc(uint8_t *f,int32_t x,int32_t y,int32_t r,int fill);
#endif
