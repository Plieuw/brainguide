/* SPDX-License-Identifier: GPL-3.0-only */
#include "fold.h"
#include "../core/sine.h"
#include "fixed.h"
#define MASK (BG_FOLD_LINE-1u)
static int32_t lim(int32_t v,int32_t lo,int32_t hi){return v<lo?lo:v>hi?hi:v;}
static int32_t mag(int32_t v){return v<0?-v:v;}
void bg_crest_clear(bg_crest *c){
    bg_word *p=(bg_word *)(void *)c;for(unsigned long i=0;i<sizeof *c/4u;++i)p[i]=0;
    c->level=300;c->inverse=(int32_t)(UINT32_C(0x80000000)/300u)<<8;c->lift=4096;c->drive=4096;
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
    c->in+=(a*4-c->in)/1024;                /* smooth over some cycles */
}
void bg_crest_slow(bg_crest *c){
    c->depth+=lim(c->goal-c->depth,-100,100);
    const int32_t to=c->peak>c->high?c->peak:c->high;
    c->level=lim(c->level+(to-c->level)/(to>c->level?2:8),300,4000000);
    c->inverse=(int32_t)((UINT32_C(0x80000000)/(uint32_t)c->level)<<8)-1;
    /* What is almost silent is left as it is: noise has no cycle to fold. */
    c->wet=bg_scale(lim(c->depth*6,0,32767),lim((c->level-600)*32,0,32767));
    c->drive=4096+c->depth*3/8;             /* up to four times its own height */
}
int32_t bg_crest_fold(bg_crest *c,int32_t x){
    x=lim(x,-4000000,4000000);
    const int32_t at=bg_hi(x*256,c->inverse);      /* its own height is 32768 */
    const int32_t y=bg_hi(c->level*256,bg_sine_q15((uint32_t)at*(uint32_t)c->drive*8u)*512);
    c->out+=(mag(y)*4-c->out)/1024;
    const int32_t made=bg_hi(y*128,c->lift*8192);
    return x+bg_scale(made-x,c->wet);
}
int32_t bg_crest_place(const bg_crest *c,const bg_crease *how){
    if(how->kind==BG_FOLD_SELF)return bg_scale(c->point,c->depth);
    const int32_t turn=(int32_t)(c->phase*how->times)>>16;             /* a triangle */
    return bg_scale(lim((turn<0?-turn:turn)*2-32768,-32767,32767),c->depth);
}
void bg_fold_clear(bg_fold *f,const bg_crease *how){
    bg_word *p=(bg_word *)(void *)f;for(unsigned long i=0;i<sizeof *f/4u;++i)p[i]=0;
    bg_crest_clear(&f->crest);f->how=how;
}
void bg_fold_set(bg_fold *f,int32_t depth){
    f->crest.goal=lim(depth,0,32767);if(f->crest.goal)f->running=1;
}
/* Out of line: only a few models come here, and the others should not pay. */
__attribute__((noinline)) void bg_fold_tick(bg_fold *f,uint32_t note,int32_t io[2]){
    bg_crest *const c=&f->crest;
    if(!(f->at&15u)){
        bg_crest_slow(c);
        if(!c->depth&&!c->goal){f->running=0;return;}
        if(note!=f->note){ /* at most three tenths of a cycle either way */
            f->note=note;const uint32_t period=UINT32_MAX/(note?note:1u)+1u;
            f->goal=(int32_t)(period>1600u?480u:period*3u/10u)*4096;
            if(!f->stroke)f->stroke=f->goal;
        }
        f->stroke+=(f->goal-f->stroke)/64;
    }
    const int32_t mono=lim((io[0]+io[1])/2,-4000000,4000000);
    bg_crest_step(c,note,mono);
    if(f->how->kind==BG_FOLD_CREASE){
        for(unsigned i=0;i<2u;++i){
            const int32_t y=bg_crest_fold(c,io[i]);
            f->dc[i]+=(lim(y,-4000000,4000000)*256-f->dc[i])/4096;io[i]=y-f->dc[i]/256;
        }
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
    c->out+=(mag(sum)*2-c->out)/1024;
    ++f->at;
}
