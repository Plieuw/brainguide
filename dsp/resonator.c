/* SPDX-License-Identifier: GPL-3.0-only */
#include "resonator.h"
#include "fixed.h"
#define ONE30 (INT64_C(1)<<30)
#define FRAC 14
static int64_t m30(int64_t a,int64_t b){return (a*b)>>30;}
/* sin(x), 0 <= x < 1 rad, Q30. The Q15 sine table is too coarse for low modes. */
static int64_t sin30(int64_t x){
    const int64_t q=m30(x,x);
    int64_t s=ONE30-q/42;
    s=ONE30-m30(q,s)/20;
    s=ONE30-m30(q,s)/6;
    return m30(x,s);
}
static int64_t half_angle(uint32_t rate,uint32_t millihz){
    return (int64_t)(UINT64_C(3373259426)*millihz/((uint64_t)rate*1000u)); /* pi*f/fs */
}
/* radius is 1 - loss; a1 = 2r cos(theta) = 2r(1 - 2 sin^2(theta/2)). */
static void poles(bg_resonator *r,int64_t half,int64_t loss){
    const int64_t s=sin30(half),radius=ONE30-loss;
    r->a1=(int32_t)m30(radius,ONE30-2*m30(s,s));
    r->a2=(int32_t)(m30(radius,radius)>>1);
}
void bg_resonator_clear(bg_resonator *r){r->y1=r->y2=r->x1=r->x2=0;}
BG_SELDOM void bg_resonator_band(bg_resonator *r,uint32_t rate,uint32_t millihz,uint32_t bandwidth){
    poles(r,half_angle(rate,millihz),half_angle(rate,bandwidth));
    r->b=((INT32_C(1)<<29)-r->a2)/2;
}
void bg_resonator_mode(bg_resonator *r,uint32_t rate,uint32_t millihz,uint32_t t60_ms,uint32_t area){
    if((uint64_t)millihz*10u>(uint64_t)rate*3000u){r->a1=r->a2=r->b=0;return;}
    const int64_t half=half_angle(rate,millihz);
    /* 60 dB: ln(1000)/(t60*fs) */
    poles(r,half,INT64_C(7417129000000)/((int64_t)t60_ms*rate));
    const int64_t s=sin30(half);
    int64_t cc=ONE30-m30(s,s)/2;               /* cos(theta/2), two-term series */
    cc-=m30(m30(s,s),m30(s,s))/8;
    r->b=(int32_t)(m30(s,cc)/(int64_t)area);   /* sin(theta)/area, Q30 -> Q29 */
}
/* Rounds toward zero, so a quiet tail dies out instead of idling in a limit cycle. */
static int32_t step(bg_resonator *r,int64_t drive){
    const int64_t y=(drive+(int64_t)r->a1*r->y1-(int64_t)r->a2*r->y2)/(INT64_C(1)<<29);
    const int32_t v=(int32_t)(y>INT32_C(2147483647)?INT32_C(2147483647):y<-INT32_C(2147483647)?-INT32_C(2147483647):y);
    r->y2=r->y1;r->y1=v;
    return v/(1<<FRAC);
}
/* The same, rounding down: a body only has to follow what plays. */
static int32_t follow(bg_resonator *r,int64_t drive){
    const int64_t y=(drive+(int64_t)r->a1*r->y1+(int64_t)r->a2*-r->y2)>>29; /* two added products take fewer steps */
    int32_t v=(int32_t)y;
    if(__builtin_expect(v!=y,0))v=y<0?-INT32_C(2147483647):INT32_C(2147483647);
    r->y2=r->y1;r->y1=v;
    return (v>>FRAC)+((v>>(FRAC-1))&1); /* to the nearest, also at the very end of the range */
}
int32_t bg_resonator_band_tick(bg_resonator *r,int32_t x){
    const int32_t change=x-r->x2;
    r->x2=r->x1;r->x1=x;
    return bg_resonator_band_step(r,change);
}
int32_t bg_resonator_band_step(bg_resonator *r,int32_t change){
    return follow(r,(int64_t)r->b*(change*(1<<FRAC))); /* |x| stays below 2^16 */
}
int32_t bg_resonator_mode_tick(bg_resonator *r,int32_t x){return step(r,(int64_t)r->b*x*(1<<FRAC));}
