/* SPDX-License-Identifier: GPL-3.0-only */
#include "organism.h"
#include "../dsp/fixed.h"
static int32_t mq(int32_t a,int32_t b){return (int32_t)(((int64_t)a*b)>>15);}
/* Neighbours on a ring of eight: one ahead, one behind, one across. Ahead pushes
 * and behind pulls, which makes activity travel around instead of settling. */
static const uint8_t reach[3]={1,7,3};
/* From a tenth of a second to several: touch and breath are quick, body and
 * space slow. */
static const uint16_t natural[BG_ORGANS]={900,110,700,240,70,130,90,520};
BG_SELDOM void bg_organism_grow(bg_organism *o,unsigned kind){
    uint32_t r=UINT32_C(0x9e3779b9)*(kind+3u);
    for(unsigned i=0;i<BG_ORGANS;++i){
        o->state[i]=0;
        for(unsigned k=0;k<4u;++k){
            r^=r<<13;r^=r>>17;r^=r<<5;
            const int32_t vary=(int32_t)(r>>21);                       /* 0..2047 */
            o->weight[i][k]=(int16_t)(k==0?5000+vary/2:k==1?4600+vary:k==2?-4600-vary:(r&1u?1:-1)*(1500+vary));
        }
        o->pace[i]=(uint16_t)(natural[i]*(3u+(r>>30))/4u);
    }
    for(unsigned i=0;i<32u;++i)for(unsigned k=0;k<3u;++k){
        r^=r<<13;r^=r>>17;r^=r<<5;
        o->taste[i][k]=(int8_t)((r&256u?1:-1)*(int32_t)(14u+(r>>9)%16u));
    }
    o->arousal=0;
}
/* x * 32767 / (20000 + |x|), to the last bit, in 32 bits. */
static int32_t soft(int32_t x){
    const uint32_t all=20000u+(uint32_t)(x<0?-x:x);const int32_t y=32767-(int32_t)((655340000u+all-1u)/all);
    return x<0?-y:y;
}
void bg_organism_step(bg_organism *o,const int32_t sense[BG_ORGANS],int32_t arousal,int32_t slowness){
    o->arousal=(int16_t)lim(arousal,0,32767);
    int32_t now[BG_ORGANS];
    for(unsigned i=0;i<BG_ORGANS;++i)now[i]=mq(o->state[i]/256,o->arousal);
    const int32_t s=lim(slowness,-32767,32767),stretch=s<0?256+s/171:256+s/43; /* 64..1018 */
    for(unsigned i=0;i<BG_ORGANS;++i){
        int32_t x=now[i]*o->weight[i][0]/4096+sense[i]*3/4;
        for(unsigned k=0;k<3u;++k)x+=now[(i+reach[k])%BG_ORGANS]*o->weight[i][k+1u]/4096;
        const int32_t goal=lim(soft(x),-32767,32767)*256,pace=lim(o->pace[i]*stretch/256,8,8000);
        o->state[i]+=(goal-o->state[i])/pace;
    }
}
int32_t bg_organism_tells(const bg_organism *o,unsigned i){
    if(!o->arousal)return 0;
    const int8_t *t=o->taste[i&31u];
    const int32_t x=o->state[i%8u]/256*t[0]+o->state[(i*3u+1u)%8u]/256*t[1]+o->state[(i*5u+3u)%8u]/256*t[2];
    return mq(x/100,o->arousal);
}
int32_t bg_organism_organ(const bg_organism *o,unsigned i){return mq(o->state[i%8u]/256,o->arousal);}
