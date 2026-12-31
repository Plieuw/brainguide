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
#if defined(__GNUC__) && defined(__arm__) && !defined(__clang__)
#define BG_SELDOM __attribute__((noinline,optimize("Os","no-unroll-loops","no-peel-loops"))) /* small rather than fast */
#else
#define BG_SELDOM
#endif
typedef uint32_t __attribute__((__may_alias__)) bg_word; /* clears any memory quickly */
static inline int32_t lim(int32_t v,int32_t lo,int32_t hi){return v<lo?lo:v>hi?hi:v;}
static inline int32_t mag(int32_t v){return v<0?-v:v;}
/* over * room / (over + room), to the last bit, without its 64 bits: what is left of
 * something too loud. over from 0, room up to 65535. */
static inline int32_t bent_into(int32_t over,int32_t room){const uint32_t all=(uint32_t)(over+room);return room-(int32_t)(((uint32_t)room*(uint32_t)room+all-1u)/all);}
/* 2^x, both Q12, -16 <= x < 15. */
static inline int32_t pow2(int32_t x){
    const int32_t whole=(x+65536)/4096-16,f=x-whole*4096,y=4096+((f*(2687+((1409*f)>>12)))>>12);
    return whole>=0?y<<whole:y>>-whole;
}
static inline void bg_wipe(void *p,unsigned long bytes){for(bg_word *at=p,*const end=at+bytes/4u;at<end;++at)*at=0;}
static inline void bg_silence(int16_t *at,int16_t *end){
    if(((__UINTPTR_TYPE__)at&2u)&&at<end)*at++=0;
#if defined(__ARM_FEATURE_DSP) && defined(__thumb2__)
    register uint32_t a __asm__("r4")=0,b __asm__("r5")=0,c __asm__("r6")=0,d __asm__("r8")=0;
    while(end-at>=32)__asm__ volatile("stmia %0!,{%1,%2,%3,%4}\n\tstmia %0!,{%1,%2,%3,%4}\n\tstmia %0!,{%1,%2,%3,%4}\n\tstmia %0!,{%1,%2,%3,%4}":"+r"(at):"r"(a),"r"(b),"r"(c),"r"(d):"memory");
#else
    for(;end-at>=2;at+=2)*(bg_word *)(void *)at=0;
#endif
    while(at<end)*at++=0;
}
#if defined(__ARM_FEATURE_DSP) && defined(__thumb2__)
static inline int32_t bg_hi(int32_t a,int32_t b){int32_t r;__asm__("smmul %0,%1,%2":"=r"(r):"r"(a),"r"(b));return r;}
static inline int32_t bg_hi_add(int32_t x,int32_t a,int32_t b){int32_t r;__asm__("smmla %0,%1,%2,%3":"=r"(r):"r"(a),"r"(b),"r"(x));return r;}
static inline int32_t bg_hi_sub(int32_t x,int32_t a,int32_t b){int32_t r;__asm__("smmlsr %0,%1,%2,%3":"=r"(r):"r"(a),"r"(b),"r"(x));return r;}
static inline int32_t bg_scale(int32_t a,int32_t q){int32_t r;__asm__("smulwb %0,%1,%2":"=r"(r):"r"(a*2),"r"(q));return r;}
static inline int32_t bg_wide(int32_t a,int32_t q){int32_t r;__asm__("smulwb %0,%1,%2":"=r"(r):"r"(a),"r"(q));return r;}
static inline int32_t bg_sat(int32_t x){__asm__("ssat %0,#16,%1":"=r"(x):"r"(x));return x;}
#else
static inline int32_t bg_hi(int32_t a,int32_t b){return (int32_t)(((int64_t)a*b)>>32);}
static inline int32_t bg_hi_add(int32_t x,int32_t a,int32_t b){return (int32_t)(((int64_t)x*INT64_C(4294967296)+(int64_t)a*b)>>32);}
static inline int32_t bg_hi_sub(int32_t x,int32_t a,int32_t b){return (int32_t)(((int64_t)x*INT64_C(4294967296)-(int64_t)a*b+INT64_C(2147483648))>>32);}
static inline int32_t bg_scale(int32_t a,int32_t q){return (int32_t)(((int64_t)a*2*(int16_t)q)>>16);} /* the instruction reads 16 bits of q too */
static inline int32_t bg_wide(int32_t a,int32_t q){return (int32_t)(((int64_t)a*(int16_t)q)>>16);}
static inline int32_t bg_sat(int32_t x){return x<-32768?-32768:x>32767?32767:x;}
#endif
/* Between two neighbours in a delay line, older[0] and older[1], as one product of
 * pairs. share, of the older one, is in 1/16384; round goes in before the shift. */
#if defined(__ARM_FEATURE_DSP) && defined(__thumb2__)
typedef uint32_t __attribute__((__may_alias__,__aligned__(2))) bg_two;
static inline int32_t bg_pair(const int16_t *older,uint32_t weights,int32_t round){int32_t r;__asm__("smlad %0,%1,%2,%3":"=r"(r):"r"(*(const bg_two *)(const void *)older),"r"(weights),"r"(round));return r;}
#else
static inline int32_t bg_pair(const int16_t *older,uint32_t weights,int32_t round){return older[0]*(int32_t)(weights&65535u)+older[1]*(int32_t)(weights>>16)+round;}
#endif
static inline uint32_t bg_weights(uint32_t share,uint32_t one){return share|((one-share)<<16);}
/* bg_sat: to 16 bits. bg_wide: a * q / 65536 for a 16-bit q.
 * bg_scale: a * q / 32768 for |a| < 2^30 and a Q15 factor |q| <= 32767. */
#endif
