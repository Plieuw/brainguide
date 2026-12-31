/* SPDX-License-Identifier: GPL-3.0-only
 * Lips, bow hair and a jet of air that move by themselves. Small enough to sit inside
 * the loop; what costs a division is worked out by the caller, 3000 times a second. */
#ifndef BG_LIVELY_H
#define BG_LIVELY_H
#include "fixed.h"
#define BG_JET 64u
/* A Van der Pol oscillator: x''=mu(1-x^2/a^2)x'-w^2 x+force. It starts from next to
 * nothing, holds its own size, and falls in step with what pushes it as long as that is
 * near enough in pitch and strong enough. */
typedef struct {int32_t x,v,turn,grow,push;} bg_lip; /* x and v: 32767 is 2^27; the rest in 2^32 per sample */
/* step: 2^32 per turn. lively 0..32767: how far the swing is bent; push 0..32767 */
static inline void bg_lip_set(bg_lip *p,uint32_t step,int32_t lively,int32_t push){
    p->turn=(int32_t)((step<UINT32_C(140000000)?step:UINT32_C(140000000))/7u)*44; /* 2 pi */
    p->grow=(p->turn>>15)*lively;p->push=(p->turn>>15)*push;
}
static inline int32_t bg_lip_tick(bg_lip *p,int32_t heard){
    const int32_t x=p->x>>12;
    const int32_t room=6500-((x*x)>>15);                /* it swings to twice the root of this: 0.89 */
    p->v=lim(p->v-bg_hi(p->x,p->turn)+bg_hi(bg_scale(p->v,lim(room*2,-32767,32767)),p->grow)*2+bg_hi(heard*4096,p->push),-(1<<28),1<<28);
    p->x=lim(p->x+bg_hi(p->v,p->turn),-(1<<27),1<<27);
    return p->x>>12;
}
/* Bow hair: it holds the string up to a limit, then lets go and pulls less the faster it
 * slips, and only takes hold again well below that limit. */
typedef struct {int32_t hold,way;uint8_t stuck;} bg_grip; /* way: of the bow, -32767..32767, turning round in 6 ms */
static inline int32_t bg_grip_tick(bg_grip *g,int32_t slip,int32_t limit){
    const int32_t speed=mag(slip);
    if(g->stuck?speed>limit:speed<limit/3)g->stuck^=1u;
    g->hold+=((g->stuck?32767:0)-g->hold)/5;            /* the hairs let go one after another */
    const int32_t slide=limit/3+(int32_t)((uint32_t)(limit/2)*3000u/(uint32_t)(3000+speed));
    const int32_t dry=slip<0?-slide:slide;
    return dry+bg_scale(lim(slip,-limit,limit)-dry,g->hold);
}
/* A string against a bridge that curves away: nothing until it touches, then a push that
 * grows with the square of the depth, and less on the way out than on the way in. It only
 * ever takes from what comes in, so it cannot feed the string. */
static inline int32_t bg_touch(int32_t x,int32_t gap,int32_t *was){
    const int32_t deep=x-gap,in=x>=*was;*was=x;
    if(deep<=0)return 0;
    const int32_t push=bg_scale(deep,lim(deep,0,2600));
    return in?push:push-push/3;
}
/* A jet needs time to cross the mouth of a flute: what it met there comes out later,
 * sooner when it is blown harder. Runs at half the rate. */
typedef struct {int16_t line[BG_JET];int32_t goal,late,out;uint32_t at;} bg_jet; /* goal, late: samples Q8 */
static inline int32_t bg_jet_tick(bg_jet *j,int32_t x){
    j->line[++j->at%BG_JET]=(int16_t)bg_sat(x);
    j->late+=(j->goal-j->late)/64;
    const uint32_t whole=(uint32_t)j->late>>8;const int32_t part=j->late&255;
    const int32_t a=j->line[(j->at-whole)%BG_JET],b=j->line[(j->at-whole-1u)%BG_JET];
    return j->out=a+(((b-a)*part)>>8);
}
#endif
