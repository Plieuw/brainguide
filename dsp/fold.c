/* SPDX-License-Identifier: GPL-3.0-only */
#include "fold.h"
#include "../core/sine.h"
#include "fixed.h"
#define MASK (BG_FOLD_LINE-1u)
void bg_crest_clear(bg_crest *c){
    bg_wipe(c,sizeof *c);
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
void bg_crest_slow(bg_crest *c,uint32_t note,int32_t turn){
    c->depth+=lim(c->goal-c->depth,-100,100);
    const int32_t to=c->peak>c->high?c->peak:c->high;
    c->level=lim(c->level+(to-c->level)/(to>c->level?2:8),300,4000000);
    c->inverse=(int32_t)((UINT32_C(0x80000000)/(uint32_t)c->level)<<8)-1;
    /* What is almost silent is left as it is: noise has no cycle to fold. */
    c->wet=bg_scale(lim(c->depth*6,0,32767),lim((c->level-600)*32,0,32767));
    c->drive=4096+c->depth*3/8;             /* up to four times its own height */
    const int32_t w=lim((int32_t)(note/43690u)*mag(turn),1,20000);  /* pi f / 96 kHz in Q15, times that */
    c->sway=w;c->rest=-(int32_t)((uint32_t)(32767-w)*32767u/(uint32_t)(32767+w));
    c->feed=(turn<0?-c->depth:c->depth)*2/5;  /* 0.63 radians; with the slope of the curve, 1.5, still under one */
}
int32_t bg_crest_knit(bg_crest *c,int32_t at){
    const int32_t s=bg_sine_q15((uint32_t)at*(uint32_t)c->drive*8u+(uint32_t)c->was*(uint32_t)c->feed);
    const int32_t t=bg_scale(s,24575-(bg_scale(s,s)>>2))*2;             /* rounds off as tanh does */
    const int32_t k=c->rest+bg_scale(c->sway,c->was),old=c->cell,v=lim(t-bg_scale(old,k),-900000,900000);
    c->cell=v;
    return c->was=lim(old+bg_scale(v,k),-32767,32767);
}
int32_t bg_crest_fold(bg_crest *c,int32_t x){
    x=lim(x,-4000000,4000000);
    const int32_t y=bg_hi(c->level*256,bg_crest_knit(c,bg_hi(x*256,c->inverse))*512);
    c->out+=(mag(y)*4-c->out)/1024;
    const int32_t made=bg_hi(y*128,c->lift*8192);
    return x+bg_scale(made-x,c->wet);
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
void bg_fold_set(bg_fold *f,int32_t depth){
    f->crest.goal=lim(depth,0,32767);if(f->crest.goal)f->running=1;
}
/* Out of line: only a few models come here, and the others should not pay. */
__attribute__((noinline)) void bg_fold_tick(bg_fold *f,uint32_t note,int32_t io[2]){
    bg_crest *const c=&f->crest;
    if(!(f->at&15u)){
        bg_crest_slow(c,note,f->how->turn);
        if(!c->depth&&!c->goal){f->running=0;return;}
        if(note!=f->note){ /* at most three tenths of a cycle either way */
            f->note=note;const uint32_t period=UINT32_MAX/(note?note:1u)+1u;
            f->goal=(int32_t)(period>1600u?480u:period*3u/10u)*4096;
            if(!f->stroke)f->stroke=f->goal;
        }
        f->stroke+=(f->goal-f->stroke)/64;
    }
    const int32_t mono=f->how->kind==BG_FOLD_CREASE?lim(io[0],-4000000,4000000):lim((io[0]+io[1])/2,-4000000,4000000);
    bg_crest_step(c,note,mono);
    if(f->how->kind==BG_FOLD_CREASE){
        const int32_t more=bg_crest_fold(c,mono)-mono;     /* the first side folds and the other goes along: the width stays */
        f->dc[0]+=(lim(more,-4000000,4000000)*256-f->dc[0])/4096;
        io[0]+=more-f->dc[0]/256;io[1]+=more-f->dc[0]/256;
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
