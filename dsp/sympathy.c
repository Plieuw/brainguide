/* SPDX-License-Identifier: GPL-3.0-only */
#include "sympathy.h"
#include "fixed.h"
BG_SELDOM void bg_sympathy_set(bg_sympathy *s,uint32_t rate,const uint8_t note[BG_SYMPATHY],uint32_t t60_ms){
    static const uint32_t top[12]={8372018,8869844,9397273,9956063,10548082,11175303,11839822,12543854,13289750,14080000,14917240,15804266}; /* C9, millihertz */
    bg_wipe(s,sizeof *s);
    for(unsigned i=0;i<BG_SYMPATHY&&note[i];++i){
        const uint32_t f=top[note[i]%12u]>>(10u-note[i]/12u); /* 2.2 / t60 is how narrow it listens */
        bg_resonator_band(&s->string[i],rate/4u,f,2200000u/t60_ms);
        s->count=i+1u;
    }
}
static __attribute__((noinline)) void ring(bg_sympathy *s){
    const int32_t x=s->heard,d=(x-s->x2)*(1<<12);s->heard=0;s->x2=s->x1;s->x1=x;
    int32_t side[2]={0,0};
    for(bg_resonator *r=s->string,*const end=r+s->count;r<end;++r){
        const int32_t was=r->y1,v=(int32_t)(((int64_t)r->b*d+(int64_t)r->a1*was+(int64_t)r->a2*-r->y2)>>29);
        r->y2=was;r->y1=v+(v<0); /* toward zero, or it would never fall silent */
        const int32_t t=side[0];side[0]=side[1];side[1]=t+(v>>12);
    }
    s->depth+=(s->goal-s->depth)/32;
    /* Every other string leans to the left, the rest to the right; both reach both ears. */
    const int32_t a=bg_scale(side[0]+side[1]/2,s->depth),b=bg_scale(side[1]+side[0]/2,s->depth);
    s->step[0]=(a-s->now[0])/4;s->step[1]=(b-s->now[1])/4;
}
void bg_sympathy_tick(bg_sympathy *s,int32_t io[2]){
    s->heard+=bg_sat((io[0]+io[1])>>2); /* four samples make one, at half scale */
    if(!(++s->turn&3u))ring(s);
    io[0]+=s->now[0]+=s->step[0];io[1]+=s->now[1]+=s->step[1];
}
