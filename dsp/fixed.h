/* SPDX-License-Identifier: GPL-3.0-only
 * Products and limits that take one Cortex-M7 instruction each, which GCC does
 * not find by itself; the plain C gives the same bits everywhere else.
 * bg_hi, bg_hi_add, bg_hi_sub: upper word of a 32 x 32 bit product, alone, added
 * or subtracted. They round down, bg_hi_sub to nearest. The struck solids write
 * x - bg_hi(a,b) instead: rounding a sum down and a difference up keeps a grid
 * from drifting away and lets it fall silent. */
#ifndef BG_FIXED_H
#define BG_FIXED_H
#include <stdint.h>
typedef uint32_t __attribute__((__may_alias__)) bg_word; /* clears any memory quickly */
#if defined(__ARM_FEATURE_DSP) && defined(__thumb2__)
static inline int32_t bg_hi(int32_t a,int32_t b){int32_t r;__asm__("smmul %0,%1,%2":"=r"(r):"r"(a),"r"(b));return r;}
static inline int32_t bg_hi_add(int32_t x,int32_t a,int32_t b){int32_t r;__asm__("smmla %0,%1,%2,%3":"=r"(r):"r"(a),"r"(b),"r"(x));return r;}
static inline int32_t bg_hi_sub(int32_t x,int32_t a,int32_t b){int32_t r;__asm__("smmlsr %0,%1,%2,%3":"=r"(r):"r"(a),"r"(b),"r"(x));return r;}
static inline int32_t bg_scale(int32_t a,int32_t q){int32_t r;__asm__("smulwb %0,%1,%2":"=r"(r):"r"(a*2),"r"(q));return r;}
static inline int32_t bg_sat(int32_t x){__asm__("ssat %0,#16,%1":"=r"(x):"r"(x));return x;}
#else
static inline int32_t bg_hi(int32_t a,int32_t b){return (int32_t)(((int64_t)a*b)>>32);}
static inline int32_t bg_hi_add(int32_t x,int32_t a,int32_t b){return (int32_t)(((int64_t)x*INT64_C(4294967296)+(int64_t)a*b)>>32);}
static inline int32_t bg_hi_sub(int32_t x,int32_t a,int32_t b){return (int32_t)(((int64_t)x*INT64_C(4294967296)-(int64_t)a*b+INT64_C(2147483648))>>32);}
static inline int32_t bg_scale(int32_t a,int32_t q){return (int32_t)(((int64_t)a*2*q)>>16);}
static inline int32_t bg_sat(int32_t x){return x<-32768?-32768:x>32767?32767:x;}
#endif
/* bg_sat: to 16 bits.
 * bg_scale: a * q / 32768 for |a| < 2^30 and a Q15 factor |q| <= 32767. */
#endif
