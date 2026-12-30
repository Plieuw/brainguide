/* SPDX-License-Identifier: GPL-3.0-only */
#include "cross.h"
#include "../core/sine.h"
#include "fixed.h"
#define MASK (BG_CROSS_LINE-1u)
void bg_cross_clear(bg_cross *c){
    bg_word *p=(bg_word *)(void *)c;for(unsigned long i=0;i<sizeof *c/4u;++i)p[i]=0;
}
/* Out of line: only a few models come here, and the others should not pay. */
__attribute__((noinline)) void bg_cross_tick(bg_cross *c,uint32_t note,uint32_t ratio,int32_t depth,int32_t io[2]){
    const uint32_t at=c->at;
    if(!(at&15u)){
        /* A quarter of a turn of the note either way at full depth, as far as the
         * line reaches. It glides, or what still rings would jump with a new note. */
        if(note!=c->note){
            c->note=note;if(!note)note=1;
            uint64_t step=((uint64_t)note*ratio)>>12;while(step>UINT32_MAX/8u)step/=2u; /* 12 kHz, for its sidebands */
            c->step=(uint32_t)step;
            const uint32_t period=UINT32_MAX/note+1u;
            c->goal=(int32_t)(period>2000u?500u:period/4u)*4096;
        }
        /* The louder, the further the delay swings; its middle
         * stays where it is, so the pitch does too. */
        const int32_t now=c->line[0][(1u-at)&MASK],far=now<0?-now:now;
        c->heard=far>c->heard?far:c->heard-c->heard/128;
        const int32_t open=c->heard>5461?32767:c->heard*6;
        c->stroke+=(open-c->stroke)/32;
        c->swing+=(bg_scale(c->goal,depth)-c->swing)/128;
    }
    const int32_t x=bg_sat((io[0]+1)>>1),z=bg_sat((io[1]+1)>>1); /* room for what is still to be tamed */
    /* Newest first, so that two neighbours are one read. */
    const uint32_t to=(0u-at)&MASK;
    c->line[0][to]=(int16_t)x;c->line[1][to]=(int16_t)z;
    if(!to){c->line[0][BG_CROSS_LINE]=(int16_t)x;c->line[1][BG_CROSS_LINE]=(int16_t)z;}
    c->phase+=c->step;
    /* Two turns for the loudest there is; most of what plays bends it less than one. */
    const int32_t y=bg_sine_q15(c->phase+((uint32_t)(x*depth)<<4));
    const uint32_t back=(uint32_t)(c->swing+bg_scale(bg_scale(c->swing,c->stroke),y));
    const uint32_t from=(to+(back>>12))&MASK;const uint32_t f=(back&4095u)*4u,weights=bg_weights(16384u-f,16384u);
    io[0]=bg_pair(c->line[0]+from,weights,4096)>>13;
    io[1]=bg_pair(c->line[1]+from,weights,4096)>>13;
    c->at=at+1u;
}
