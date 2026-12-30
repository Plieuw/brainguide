/* SPDX-License-Identifier: GPL-3.0-only */
#include "space.h"
#include "../core/sine.h"
#include "fixed.h"
static int32_t lim(int32_t v,int32_t lo,int32_t hi){return v<lo?lo:v>hi?hi:v;}
/* 42 to 151 ms at 24 kHz, all prime: no two lines ever line up. */
static const uint16_t longest[BG_SPACE_LINES]={1051,1187,1301,1447,1583,1733,1889,2039,2207,2383,2557,2749,2953,3163,3389,3617};
static const uint16_t diffuse[4]={113,241,389,653};
/* First reflections, ms/8 at full size, alternating between the outputs. */
static const uint16_t tap[8]={97,173,269,401,563,787,1033,1429};
static int32_t pow2(int32_t x){ /* Q12 */
    const int32_t whole=(x+65536)/4096-16,f=x-whole*4096,y=4096+((f*(2687+((1409*f)>>12)))>>12);
    return whole>=0?y<<whole:y>>lim(-whole,0,30);
}
/* 2^-e for e in Q16, result Q15; exact enough for gains next to one. */
static int32_t fall(int64_t e){
    if(e>=15<<16)return 0;
    const int64_t f=e&65535;
    int64_t y=630332;                                        /* 0.009618 in Q26 */
    y=3724809-((y*f)>>16);y=16121376-((y*f)>>16);y=46516320-((y*f)>>16);y=67108864-((y*f)>>16);
    return (int32_t)((y>>(e>>16))+1024)>>11;
}
void bg_space_init(bg_space *s){
    uint8_t *p=(uint8_t *)s;for(unsigned long i=0;i<sizeof *s;++i)p[i]=0;
    uint32_t at=0;
    for(unsigned i=0;i<BG_SPACE_LINES;++i){
        s->way[i].start=(uint16_t)at;s->way[i].capacity=longest[i];at+=longest[i];
        s->way[i].length=s->way[i].goal=s->way[i].reach=300u<<8;
    }
    bg_space_set(s,9000,9000,20000,0);
    s->size=s->to_size;s->decay=s->to_decay;s->tone=s->to_tone;
}
void bg_space_set(bg_space *s,int32_t size,int32_t decay,int32_t tone,int32_t mix){
    s->to_size=lim(size,0,32767);s->to_decay=lim(decay,0,32767);s->to_tone=lim(tone,0,32767);s->to_mix=lim(mix,0,32767);
}
/* Control work, one line per two internal ticks. */
static void steer(bg_space *s){
    const unsigned i=s->turn;s->turn=(uint8_t)((i+1u)%BG_SPACE_LINES);
    if(!i){
        s->size+=(s->to_size-s->size)/16+(s->to_size>s->size)-(s->to_size<s->size);
        s->decay+=(s->to_decay-s->decay)/8+(s->to_decay>s->decay)-(s->to_decay<s->decay);
        s->tone+=(s->to_tone-s->tone)/8+(s->to_tone>s->tone)-(s->to_tone<s->tone);
        /* 0.8 kHz to wide open. */
        s->damp=lim((int32_t)(((int64_t)pow2(s->tone/2)*6200)>>12)+400,400,32600);
    }
    /* Length: 1/40 of full size to full size, exponential. */
    const int32_t scale=pow2(-21800+(int32_t)((int64_t)s->size*21800/32767));
    s->way[i].goal=(uint32_t)lim((int32_t)(((int64_t)(s->way[i].capacity-24u)*scale)>>4),9<<8,(int32_t)(s->way[i].capacity-24u)<<8);
    /* T60 from 0.1 s to about 50 s, longer in larger rooms; the last tenth is
     * beyond unity and leans on the saturation. Gain is 2^(-9.966 t / T60). */
    int32_t gain;
    if(s->decay>29500)gain=32768+(s->decay-29500)/8;
    else{
        const int32_t t60=pow2(-13600+(int32_t)((int64_t)s->decay*36800/29500));       /* seconds, Q12 */
        const int64_t t=((int64_t)s->way[i].length<<4)/24;                              /* ms, Q12 */
        gain=lim(fall(t*653130/((int64_t)t60*1000)),0,32768);
    }
    s->way[i].gain=gain;
    if(!i){
        /* Longer rooms store more energy: feed them less, so it stays level. */
        const int32_t left=lim(32768-gain,40,32768);
        int32_t root=1;while(root*root<left*64)root+=root/16+1;                         /* sqrt, 8 x */
        s->feed=lim(root*16,2600,16000);
    }
}
static int16_t bend(int32_t x){
    /* Tape-like: linear to three quarters, never above full scale. */
    const int32_t m=x<0?-x:x;
    if(m<24000)return (int16_t)x;
    const int32_t over=lim(m-24000,0,400000),y=24000+(int32_t)((int64_t)over*8700/(over+8700));
    return (int16_t)(x<0?-y:y);
}
static void tank(bg_space *s,int32_t in,int32_t out[2]){
    s->pace^=1u;
    if(s->pace){steer(s);s->near=(uint32_t)lim(s->size,1600,32767);s->smear=(uint32_t)lim(s->size+1500,0,32767);}
    /* No rumble in the tank. */
    s->rumble+=(in*4096-s->rumble)>>8;in-=s->rumble>>12;
    in=lim(in,-32000,32000);
    s->early[s->early_at]=(int16_t)in;
    /* First reflections shrink with the room. */
    int32_t first[2]={0,0};
    for(unsigned i=0;i<8u;++i){
        const uint32_t d=1u+((uint32_t)tap[i]*s->near>>15);
        const int32_t x=s->early[(s->early_at-d)&(BG_SPACE_EARLY-1u)]*(int32_t)(9u-i);
        first[i&1u]+=i&2u?-x:x;
    }
    first[0]/=40;first[1]/=40;
    s->early_at=(uint16_t)((s->early_at+1u)&(BG_SPACE_EARLY-1u));
    /* Smear the attack before it enters. */
    int32_t x=in/2;unsigned base=0;
    for(unsigned i=0;i<4u;++i){
        /* Shorter in small rooms, or their smear would outlast them. */
        const int back=(int)(4u+((uint32_t)(diffuse[i]-5u)*s->smear>>15));
        int from=(int)s->diffuse_at[i]-back;if(from<0)from+=diffuse[i];
        int16_t *const cell=&s->diffuser[base+s->diffuse_at[i]];
        const int32_t old=s->diffuser[base+(unsigned)from],v=lim(x-old*5/8,-32767,32767);
        *cell=(int16_t)v;x=old+v*5/8;
        base+=diffuse[i];if(++s->diffuse_at[i]>=diffuse[i])s->diffuse_at[i]=0;
    }
    x=(int32_t)((int64_t)x*s->feed>>14);
    int32_t v[BG_SPACE_LINES];
    if(s->pace){                          /* lengths move at half this rate */
        s->wander+=118000u;               /* about a third of a hertz */
        for(unsigned i=0;i<BG_SPACE_LINES;++i){
            const int32_t d=(int32_t)s->way[i].goal-(int32_t)s->way[i].length;
            if(d)s->way[i].length=(uint32_t)((int32_t)s->way[i].length+(d>>10)+(d>0));
            s->way[i].reach=s->way[i].length;
        }
        for(unsigned i=0;i<BG_SPACE_LINES;i+=5u){ /* four lines drift: no metallic ring */
            const int32_t sway=bg_sine_q15(s->wander*(1u+i/5u)+(i<<28));
            s->way[i].reach+=(uint32_t)(((32767+sway)*(s->size/32+60))>>15);
        }
        for(unsigned i=0;i<BG_SPACE_LINES;++i){s->way[i].weights=bg_weights(s->way[i].reach&255u,256u);s->way[i].reach>>=8;}
    }
    const int32_t damp=s->damp*65536;
#pragma GCC unroll 4
    for(unsigned i=0;i<BG_SPACE_LINES;++i){
        bg_space_way *const w=&s->way[i];
        const int16_t *const line=&s->line[w->start];
        int a=(int)w->write-(int)w->reach;if(a<0)a+=w->capacity;
        const int32_t r=a?bg_pair(line+a-1,w->weights,0)                    /* Q8 */
            :line[w->capacity-1]*(int32_t)(w->weights&65535u)+line[0]*(int32_t)(w->weights>>16);
        const int32_t low=bg_hi_add(w->low,(r-w->low)*2,damp);
        w->low=low;
        v[i]=bg_hi(low*8,w->gain*16384);
    }
    out[0]=((v[0]-v[3]+v[4]-v[7]+v[8]-v[11]+v[12]-v[15])>>9)+first[0];
    out[1]=((v[1]-v[2]+v[5]-v[6]+v[9]-v[10]+v[13]-v[14])>>9)+first[1];
    /* Every line hears all the others: radix four, twice. */
    for(unsigned i=0;i<BG_SPACE_LINES;i+=4u){
        const int32_t a=v[i]+v[i+1u],b=v[i]-v[i+1u],c=v[i+2u]+v[i+3u],d=v[i+2u]-v[i+3u];
        v[i]=a+c;v[i+1u]=b+d;v[i+2u]=a-c;v[i+3u]=b-d;
    }
    x*=256;
#pragma GCC unroll 4
    for(unsigned k=0;k<4u;++k){
        const int32_t a=v[k]+v[k+4u],b=v[k]-v[k+4u],c=v[k+8u]+v[k+12u],d=v[k+8u]-v[k+12u];
        const int32_t mixed[4]={a+c,b+d,a-c,b-d};
#pragma GCC unroll 4
        for(unsigned j=0;j<4u;++j){
            const unsigned i=k+4u*j;bg_space_way *const w=&s->way[i];
            int32_t y=(mixed[j]>>2)+((0x9a5cu>>i)&1u?-x:x)+w->carry;
            if(y>=384)y-=128;             /* silence stays silent */
            else if(y<=-384)y+=128;
            else y=0;
            const int32_t stored=y>>8;w->carry=(int16_t)(y&255);
            const unsigned at=w->write;
            s->line[w->start+at]=stored<24000&&stored>-24000?(int16_t)stored:bend(stored);
            w->write=(uint16_t)(at+1u==w->capacity?0u:at+1u);
        }
    }
}
void bg_space_tick(bg_space *s,int32_t io[2]){
    const int32_t d=s->to_mix-s->mix;
    if(s->quarter&1u)s->mix+=d/512+(d>0)-(d<0);
    if(!s->mix&&!s->to_mix)return;
    s->held+=lim((io[0]+io[1])/2,-60000,60000);
    s->quarter=(uint8_t)((s->quarter+1u)&3u);
    if(!s->quarter){
        const int32_t was[2]={s->next[0],s->next[1]},wet=lim(2*s->mix,0,32767);
        tank(s,s->held/4,s->next);s->held=0;
        s->keep=lim(65534-2*s->mix,0,32767);
        for(unsigned c=0;c<2u;++c){s->wet[c]=bg_scale(was[c]*3,wet);s->rise[c]=(bg_scale(s->next[c]*3,wet)-s->wet[c])>>2;}
    }
    for(unsigned c=0;c<2u;++c){io[c]=bg_scale(io[c],s->keep)+s->wet[c];s->wet[c]+=s->rise[c];}
}
