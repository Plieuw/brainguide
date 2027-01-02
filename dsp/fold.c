/* SPDX-License-Identifier: GPL-3.0-only */
#include "fold.h"
#include "../core/sine.h"
#include "fixed.h"
#define MASK (BG_FOLD_LINE-1u)
void bg_crest_clear(bg_crest *c){
    bg_wipe(c,sizeof *c);
    c->level=300;c->inverse=(int32_t)(UINT32_C(0x80000000)/300u)<<8;c->lift=4096;c->drive=4096;c->root=4096;
}
void bg_crest_step(bg_crest *c,uint32_t note,int32_t x){
    const uint32_t was=c->phase;c->phase+=note;
    const int32_t a=mag(x);if(a>c->high)c->high=a;
    if(c->phase<was){                       /* a cycle is over */
        c->peak=c->high;c->high=0;
        if(c->in>400&&c->out>0){
            const int32_t want=lim((int32_t)(((int64_t)c->in<<12)/c->out),700,8192);
            c->lift+=(want-c->lift)/4;
        }
    }
    c->in+=(a*4-c->in)>>10;                /* smooth over some cycles */
}
BG_SELDOM void bg_crest_slow(bg_crest *c,uint32_t note,const bg_crease *how){
    const int32_t turn=how->turn;
    c->depth+=lim(c->goal-c->depth,-100,100);
    const int32_t to=c->peak>c->high?c->peak:c->high;
    c->level=lim(c->level+(to-c->level)/(to>c->level?2:8),300,4000000);
    c->inverse=(int32_t)((UINT32_C(0x80000000)/(uint32_t)c->level)<<8)-1;
    /* What is almost silent is left as it is: noise has no cycle to fold. */
    c->wet=bg_scale(lim(c->depth*6,0,32767),lim((c->level-600)*32,0,32767));
    c->drive=4096+c->depth*(2*how->folds-1)/8;  /* each fold is half a turn more */
    c->pulse=how->kind==BG_FOLD_PULSE;
    if(c->pulse){
        c->drive=4096+c->depth*5/8;                                 /* how steep: up to six times */
        const int32_t edge=c->side<0?c->depth*3/4:-c->depth;        /* of its own height: a quarter of the cycle, or most of it */
        c->skew+=(edge-c->skew)/16;
    }else c->skew=c->depth*how->skew*327;
    /* The higher the note, the fewer folds fit under what the rate can hold; the rest would fold back as false tones. */
    const int32_t room=(int32_t)(UINT32_C(429496729)/((note>>12)+1u));
    if(c->drive>room)c->drive=room>4096?room:4096;
    c->push=how->push;
    if(c->push){ /* never above a tenth of the rate */
        const uint32_t most=(uint32_t)room;
        int32_t race=c->push==BG_PUSH_SYNC?4096+c->depth*(how->ratio-1)/8:how->ratio*4096;
        while((uint32_t)race>most&&race>4096)race=c->push==BG_PUSH_SYNC?(most>4096u?(int32_t)most:4096):race-4096;
        c->race=race;
    }
    const int32_t w=lim((int32_t)(note/43690u)*mag(turn),1,20000);  /* pi f / 96 kHz in Q15, times that */
    c->sway=w;c->rest=-(int32_t)((uint32_t)(32767-w)*32767u/(uint32_t)(32767+w));
    /* Of an all-pass at a part w of the rate the angle is twice the root of w; half a turn is open. */
    c->root=(c->root+(w<<15)/c->root)/2;
    const int32_t rest=c->root*2/3,open=lim(c->depth*3/2,0,32767);      /* radians Q15 to turns Q16: 1/pi, times two */
    c->ear=32768-bg_scale(32768-rest,open);c->lean=bg_scale(c->ear,open)/2;
    c->feed=(turn<0?-c->depth:c->depth)/3;  /* half a radian; with the slope of the curve, 1.5, well under one */
}
__attribute__((noinline)) int32_t bg_crest_knit(bg_crest *c,int32_t at){
    uint32_t place=c->pulse?0u:(uint32_t)at*(uint32_t)c->drive*8u+(uint32_t)c->was*(uint32_t)c->feed+(uint32_t)c->skew;
    if(c->push){
        uint32_t turn=(c->phase>>12)*(uint32_t)c->race;
        if(c->push==BG_PUSH_PD){const int32_t half=(int32_t)turn;turn+=(uint32_t)bg_hi(half<0?~half:half,c->depth<<16)*2u;}
        int32_t y=bg_sine_q15(turn);
        if(c->push==BG_PUSH_SYNC)y=bg_scale(y,32767-(int32_t)(c->phase>>17));
        place+=(uint32_t)(y*c->depth);
    }
    /* A pulse: a steep straight line that stops at both ends, rounded off below. */
    const int32_t s=c->pulse?lim(((lim(at,-40000,40000)-c->skew+((int32_t)place>>17)+(c->feed<0?-c->was:c->was)/16)*(c->drive/16))>>8,-32767,32767):bg_sine_q15(place);
    const int32_t t=bg_scale(s,24575-(bg_scale(s,s)>>2))*2;             /* rounds off as tanh does */
    const int32_t k=c->rest+bg_scale(c->sway,c->was),old=c->cell,v=t-bg_scale(old,k);
    c->cell=v;
    const int32_t y=lim(old+bg_scale(v,k),-32767,32767);
    c->was=(y+c->last)>>1;c->last=y;
    return y;
}
int32_t bg_crest_fold(bg_crest *c,int32_t x){
    x=lim(x,-4000000,4000000);
    const int32_t y=bg_hi(c->level*256,bg_crest_knit(c,bg_hi(x*256,c->inverse))*512);
    c->out+=(mag(y)*4-c->out)>>10;
    const int32_t made=bg_hi(y*128,c->lift*8192);
    return x+bg_scale(made-x,c->wet);
}
void bg_ear_turn(bg_ear *e,const bg_crest *c){
    const uint32_t at=(uint32_t)(c->ear+bg_scale(c->lean,c->was))<<16;
    e->s=bg_sine_q15(at);e->c=-bg_sine_q15(at+(UINT32_C(1)<<30));
}
int32_t bg_crest_place(bg_crest *c,const bg_crease *how){
    const int32_t own=bg_crest_knit(c,c->point/2);
    if(how->kind==BG_FOLD_SELF)return bg_scale(own,c->depth);
    const int32_t turn=(int32_t)(c->phase*how->times)>>16;             /* a triangle, that the wave leans on */
    return bg_scale(lim((turn<0?-turn:turn)*2-32768+own/4,-32767,32767),c->depth);
}
void bg_fold_clear(bg_fold *f,const bg_crease *how){
    bg_wipe(f,sizeof *f);
    bg_crest_clear(&f->crest);f->how=how;
}
void bg_fold_set(bg_fold *f,int32_t depth,int32_t side){
    f->crest.side=side<0?-1:1;
    f->crest.goal=lim(depth,0,32767);if(f->crest.goal)f->running=1;
}
/* Out of line: only a few models come here, and the others should not pay. */
__attribute__((noinline)) void bg_fold_tick(bg_fold *f,uint32_t note,int32_t io[2]){
    bg_crest *const c=&f->crest;
    if(!(f->at&15u)){
        bg_crest_slow(c,note,f->how);
        if(!c->depth&&!c->goal){f->running=0;return;}
        if(note!=f->note){ /* at most three tenths of a cycle either way */
            f->note=note;const uint32_t period=UINT32_MAX/(note?note:1u)+1u;
            f->goal=(int32_t)(period>1600u?480u:period*3u/10u)*4096;
            if(!f->stroke)f->stroke=f->goal;
        }
        f->stroke+=(f->goal-f->stroke)/64;
    }
    const int32_t mono=f->how->kind<=BG_FOLD_PULSE?lim(io[0],-4000000,4000000):lim((io[0]+io[1])/2,-4000000,4000000);
    bg_crest_step(c,note,mono);
    if(f->how->kind<=BG_FOLD_PULSE){
        const int32_t more=bg_crest_fold(c,mono)-mono;     /* the first side folds and the other goes along: the width stays */
        f->dc[0]+=(more*64-f->dc[0])>>12;const int32_t add=more-(f->dc[0]>>6);
        io[0]+=add;io[1]+=add;
        ++f->at;return;
    }
    const uint32_t to=(0u-f->at)&MASK;
    for(unsigned i=0;i<2u;++i){f->line[i][to]=(int16_t)bg_sat((io[i]+1)>>1);if(!to)f->line[i][BG_FOLD_LINE]=f->line[i][0];}
    c->point+=(lim(bg_hi(mono*256,c->inverse),-32767,32767)-c->point)/8;
    const uint32_t back=(uint32_t)(f->stroke+8192+bg_scale(f->stroke,bg_crest_place(c,f->how)));
    const uint32_t from=(to+(back>>12))&MASK,share=(back&4095u)*4u,weights=bg_weights(16384u-share,16384u);
    int32_t sum=0;
    for(unsigned i=0;i<2u;++i){
        const int32_t y=bg_pair(f->line[i]+from,weights,4096)>>13;sum+=y;
        const int32_t z=io[i]+bg_scale(bg_hi(y*128,c->lift*8192)-io[i],c->wet);
        f->dc[i]+=(lim(z,-4000000,4000000)*256-f->dc[i])/4096;io[i]=z-f->dc[i]/256;
    }
    c->out+=(mag(sum)*2-c->out)>>10;
    ++f->at;
}
