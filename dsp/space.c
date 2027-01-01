/* SPDX-License-Identifier: GPL-3.0-only */
#include "space.h"
#include "tanh.h"
#include "../core/sine.h"
#include "fixed.h"
/* 42 to 151 ms at 24 kHz, all prime: no two lines ever line up. */
static const uint16_t longest[BG_SPACE_LINES]={1051,1187,1301,1447,1583,1733,1889,2039,2207,2383,2557,2749,2953,3163,3389,3617};
static const uint16_t diffuse[4]={113,241,389,653};
/* First reflections, ms/8 at full size, alternating between the outputs. */
static const uint16_t tap[8]={97,173,269,401,563,787,1033,1429};
/* 2^-e for e in Q16, result Q15; exact enough for gains next to one. */
static int32_t fall(int64_t e){
    if(e>=15<<16)return 0;
    const int64_t f=e&65535;
    int64_t y=630332;                                        /* 0.009618 in Q26 */
    y=3724809-((y*f)>>16);y=16121376-((y*f)>>16);y=46516320-((y*f)>>16);y=67108864-((y*f)>>16);
    return (int32_t)((y>>(e>>16))+1024)>>11;
}
#if defined(__GNUC__) && defined(__arm__) && !defined(__clang__)
#define BG_SMALL __attribute__((noinline,optimize("Os","no-unroll-loops","no-peel-loops")))
#else
#define BG_SMALL
#endif
static void aim(bg_space_way *w,uint32_t q8){w->weights=bg_weights(q8&255u,256u);w->reach=q8>>8;}
BG_SELDOM void bg_space_init(bg_space *s){
    uint8_t *p=(uint8_t *)s;for(unsigned long i=0;i<sizeof *s;++i)p[i]=0;
    uint32_t at=0;
    for(unsigned i=0;i<BG_SPACE_LINES;++i){
        s->way[i].start=(uint16_t)at;s->way[i].capacity=longest[i];at+=longest[i];
        s->way[i].length=s->way[i].goal=300u<<8;aim(&s->way[i],300u<<8);
    }
    bg_space_set(s,9000,9000,20000,0);
    s->size=s->to_size;s->decay=s->to_decay;s->tone=s->to_tone;
}
void bg_space_set(bg_space *s,int32_t size,int32_t decay,int32_t tone,int32_t mix){
    s->to_size=lim(size,0,32767);s->to_decay=lim(decay,0,32767);s->to_tone=lim(tone,0,32767);s->to_mix=lim(mix,0,32767);
}
/* Control work, one line at a time, two lines for every four samples of 24 kHz. */
static void steer(bg_space *s){
    const unsigned i=s->turn;s->turn=(uint8_t)((i+1u)%BG_SPACE_LINES);
    if(!i){
        s->size+=(s->to_size-s->size)/16+(s->to_size>s->size)-(s->to_size<s->size);
        s->decay+=(s->to_decay-s->decay)/8+(s->to_decay>s->decay)-(s->to_decay<s->decay);
        s->tone+=(s->to_tone-s->tone)/8+(s->to_tone>s->tone)-(s->to_tone<s->tone);
        /* About 85 ms end to end. Preserve the running tail on model changes. */
        const int32_t target=s->room==BG_WOOD?-1024:s->room>=BG_TIDE?1024:0;
        s->colour+=lim(target-s->colour,-32,32);
        const int32_t wood=lim(-s->colour,0,1024),tide=lim(s->colour,0,1024);
        s->knee=18000-9*wood-12*tide-s->decay/8;
        /* 0.8 kHz to wide open. */
        s->damp=lim((int32_t)(((int64_t)pow2(s->tone/2)*6200)>>12)+400,400,32600);
        s->damp-=s->damp*wood/4096;
    }
    /* Length: 1/40 of full size to full size, exponential. */
    const int32_t scale=pow2(-21800+(int32_t)((int64_t)s->size*21800/32767));
    s->way[i].goal=(uint32_t)lim((int32_t)(((int64_t)(s->way[i].capacity-24u)*scale)>>4),9<<8,(int32_t)(s->way[i].capacity-24u)<<8);
    /* T60 from 0.1 s to about 50 s, longer in larger rooms; the last tenth is
     * beyond unity and leans on the saturation. Gain is 2^(-9.966 t / T60). */
    int32_t gain;
    if(s->decay>29500)gain=32768+(s->decay-29500)/8;
    else{
        const int32_t t60=pow2(-13600+s->decay*36800/29500);       /* seconds, Q12 */
        const int32_t t=(int32_t)(s->way[i].length<<4)/24;                                   /* ms, Q12 */
        gain=lim(fall((int64_t)t*653130/((int64_t)t60*1000)),0,32768);
    }
    s->way[i].gain=gain;
    if(!i){
        /* Longer rooms store more energy: feed them less, so it stays level. */
        const int32_t left=lim(32768-gain,40,32768);
        int32_t root=1;while(root*root<left*64)root+=root/16+1;                         /* sqrt, 8 x */
        s->feed=lim(root*16,2600,16000);
    }
}
static int16_t bend(int32_t x,int32_t knee){
    /* Unity slope at the knee, then an odd 8192-unit tanh shoulder. */
    const int32_t over=lim(mag(x)-knee,0,32768);
    const int32_t y=knee+(bg_tanh_q14(over*2)+1)/2;
    return (int16_t)(x<0?-y:y);
}
/* One sample of 24 kHz on its way in: first reflections to first, the smeared rest back. */
static int32_t entrance(bg_space *s,int32_t in,int32_t first[2]){
    /* No rumble in the tank. */
    s->rumble+=(in*4096-s->rumble)>>8;in-=s->rumble/4096;
    in=lim(in,-32000,32000);
    const unsigned now=s->early_at;const uint32_t near=s->near;
    int16_t *const early=s->early;early[now]=(int16_t)in;
    /* First reflections shrink with the room. */
    int32_t l=0,r=0;
#pragma GCC unroll 2
    for(unsigned i=0;i<8u;i+=4u){
#define ECHO(n) early[(now-1u-((uint32_t)tap[i+n]*near>>15))&(BG_SPACE_EARLY-1u)]*(int32_t)(9u-i-n)
        l+=ECHO(0);r+=ECHO(1);l-=ECHO(2);r-=ECHO(3);
#undef ECHO
    }
    /* Close wood reflections, diffuse tide. */
    first[0]=l*(2048-s->colour/2)/81920;first[1]=r*(2048-s->colour/2)/81920;
    s->early_at=(uint16_t)((now+1u)&(BG_SPACE_EARLY-1u));
    /* Smear the attack before it enters. */
    int32_t x=in/2;int16_t *base=s->diffuser;
    for(unsigned i=0;i<4u;++i){
        /* Shorter in small rooms, or their smear would outlast them. */
        const int size=diffuse[i],at=s->diffuse_at[i],back=(int)(4u+((uint32_t)(size-5)*s->smear>>15));
        int from=at-back;if(from<0)from+=size;
        const int32_t old=base[from],v=lim(x-old*5/8,-32767,32767);
        base[at]=(int16_t)v;x=old+v*5/8;
        base+=size;s->diffuse_at[i]=(uint16_t)(at+1>=size?0:at+1);
    }
    return (int32_t)((int64_t)x*s->feed>>14)*256;
}
/* Every fourth sample of 24 kHz, two steps. */
static void move(bg_space *s){
    s->wander+=2u*(uint32_t)(118000-s->colour*48);                /* slower in Tide */
    for(bg_space_way *w=s->way,*const end=w+BG_SPACE_LINES;w<end;++w){ /* most of the time they stand still */
        const int32_t d=(int32_t)w->goal-(int32_t)w->length;
        if(d){w->length=(uint32_t)((int32_t)w->length+(d>>9)+(d>0));aim(w,w->length);}
    }
    for(unsigned i=0;i<BG_SPACE_LINES;i+=5u){ /* four lines drift: no metallic ring */
        const int32_t sway=bg_sine_q15(s->wander*(1u+i/5u)+(i<<28));
        aim(&s->way[i],s->way[i].length+(uint32_t)(((32767+sway)*(s->size/32+60+lim(s->colour,0,1024)/2))>>15));
    }
}
static int32_t seam(const int16_t *line,const bg_space_way *w,int a){    /* Q8 */
    if(a<0)a+=w->capacity;else if(a>=w->capacity)a-=w->capacity;
    return a?bg_pair(line+a-1,w->weights,0)
        :line[w->capacity-1]*(int32_t)(w->weights&65535u)+line[0]*(int32_t)(w->weights>>16);
}
/* n samples of 24 kHz, 1 or 4. Nothing moves within four and no line is that short, so
 * each line is fetched once for all. */
#define ALWAYS static inline __attribute__((__always_inline__))
#define FOR(t,n) _Pragma("GCC unroll 4") for(unsigned t=0;t<(n);++t)
ALWAYS void store(int16_t *at,int32_t y,int32_t *carry,int32_t knee){
    int32_t stored=0,rest=0;                                    /* silence stays silent */
    if((uint32_t)(y+383)>766u){const int32_t near=y-128+(int32_t)((uint32_t)y>>31)*256;stored=near>>8;rest=near&255;}
    *carry=rest;*at=(uint32_t)(stored+knee)<=(uint32_t)(2*knee)?(int16_t)stored:bend(stored,knee);
}
ALWAYS void pass(bg_space *s,const int32_t *in,int32_t (*out)[2],unsigned n){
    int32_t v[4][BG_SPACE_LINES],x[4],first[4][2];
    const int fresh=!s->pace;
    if(fresh){                            /* what moves takes the steps of all four at once */
        steer(s);s->near=(uint32_t)lim(s->size,1600,32767);s->smear=(uint32_t)lim(s->size+1500,0,32767);
        steer(s);move(s);
    }
    s->pace=(uint8_t)((s->pace+n)&3u);
    int32_t sung[4];for(unsigned t=0;t<n;++t)sung[t]=in[t];
    bg_choir_sing(&s->choir,sung,n,fresh,s->room==BG_CHOIR,s->tone,s->size,s->decay);
    for(unsigned t=0;t<n;++t)x[t]=entrance(s,sung[t],first[t]);
    const int32_t damp=s->damp*65536;
#pragma GCC unroll 1
    for(unsigned i=0;i<BG_SPACE_LINES;++i){
        bg_space_way *const w=&s->way[i];
        const int16_t *const line=&s->line[w->start];
        const int a=(int)w->write-(int)w->reach;const int32_t gain=w->gain*16384;
        int32_t low=w->low;
        if(a>0||a+(int)n<=0){             /* all on this side of the seam */
            const int16_t *const from=line+(a>0?a-1:a-1+(int)w->capacity);const uint32_t weights=w->weights;
            FOR(t,n){const int32_t r=bg_pair(from+t,weights,0);low=bg_hi_add(low,(r-low)*2,damp);v[t][i]=bg_hi(low*8,gain);}
        }else for(unsigned t=0;t<n;++t){const int32_t r=seam(line,w,a+(int)t);low=bg_hi_add(low,(r-low)*2,damp);v[t][i]=bg_hi(low*8,gain);}
        w->low=low;
    }
#pragma GCC unroll 1
    for(unsigned t=0;t<n;++t){
        int32_t *const m=v[t];
        out[t][0]=((m[0]-m[3]+m[4]-m[7]+m[8]-m[11]+m[12]-m[15])/512)+first[t][0];
        out[t][1]=((m[1]-m[2]+m[5]-m[6]+m[9]-m[10]+m[13]-m[14])/512)+first[t][1];
        /* Every line hears all the others: radix four, twice. */
#pragma GCC unroll 1
        for(int32_t *q=m;q<m+BG_SPACE_LINES;q+=4){
            const int32_t a=q[0]+q[1],b=q[0]-q[1],c=q[2]+q[3],d=q[2]-q[3];
            q[0]=a+c;q[1]=b+d;q[2]=a-c;q[3]=b-d;
        }
#pragma GCC unroll 1
        for(int32_t *q=m;q<m+4;++q){
            const int32_t a=q[0]+q[4],b=q[0]-q[4],c=q[8]+q[12],d=q[8]-q[12];
            q[0]=a+c;q[4]=b+d;q[8]=a-c;q[12]=b-d;
        }
    }
    /* Half of the lines take the sound in upside down: first those that do not. */
    static const uint8_t order[BG_SPACE_LINES]={0,1,5,7,8,10,13,14, 2,3,4,6,9,11,12,15};
#pragma GCC unroll 1
    for(const uint8_t *o=order,*const last=o+BG_SPACE_LINES;o<last;++o){
        if(o==order+BG_SPACE_LINES/2u)for(unsigned t=0;t<n;++t)x[t]=-x[t];
        const unsigned i=*o;bg_space_way *const w=&s->way[i];
        int16_t *const line=&s->line[w->start];unsigned at=w->write;const unsigned size=w->capacity;
        int32_t carry=w->carry;const int32_t *const mixed=&v[0][i];
        if(at+n<=size){
            FOR(t,n)store(line+at+t,(mixed[t*BG_SPACE_LINES]>>2)+x[t]+carry,&carry,s->knee);
            at+=n;if(at==size)at=0;
        }else for(unsigned t=0;t<n;++t){
            store(line+at,(mixed[t*BG_SPACE_LINES]>>2)+x[t]+carry,&carry,s->knee);
            if(++at==size)at=0;
        }
        w->carry=(int16_t)carry;w->write=(uint16_t)at;
    }
}
/* The mix takes its two steps, and what the tank made becomes a line to follow. */
static inline void land(bg_space *s,const int32_t next[2],unsigned steps){
    for(;steps--;){const int32_t d=s->to_mix-s->mix;s->mix+=d/512+(d>0)-(d<0);}
    const int32_t wet=lim(2*s->mix,0,32767);
    s->keep=lim(65534-2*s->mix,0,32767);
    for(unsigned c=0;c<2u;++c){s->wet[c]=bg_scale(s->next[c]*3,wet);s->rise[c]=(bg_scale(next[c]*3,wet)-s->wet[c])>>2;s->next[c]=next[c];}
}
#ifndef __arm__ /* the module always asks for 64 at a time; this takes almost a kilobyte */
static BG_SMALL void loose(bg_space *s,int32_t io[2]){
    if(s->quarter&1u){const int32_t d=s->to_mix-s->mix;s->mix+=d/512+(d>0)-(d<0);}
    s->held+=lim((io[0]+io[1])/2,-60000,60000);
    s->quarter=(uint8_t)((s->quarter+1u)&3u);
    if(!s->quarter){const int32_t in=s->held/4;int32_t next[1][2];s->held=0;pass(s,&in,next,1);land(s,next[0],0);}
    for(unsigned c=0;c<2u;++c){io[c]=bg_scale(io[c],s->keep)+s->wet[c];s->wet[c]+=s->rise[c];}
}
#endif
static __attribute__((noinline)) void whole(bg_space *s,int32_t (*io)[2]){ /* 16 frames */
    int32_t in[4],next[4][2];
#pragma GCC unroll 1
    for(unsigned t=0;t<4u;++t){
        int32_t held=0;
        FOR(k,4u)held+=lim((io[t*4u+k][0]+io[t*4u+k][1])/2,-60000,60000);
        in[t]=held/4;
    }
    pass(s,in,next,4);
#pragma GCC unroll 1
    for(unsigned t=0;t<4u;++t,io+=4){
        const int32_t l=s->wet[0],r=s->wet[1],up=s->rise[0],side=s->rise[1],keep=s->keep;
#pragma GCC unroll 3
        for(int32_t k=0;k<3;++k){io[k][0]=bg_scale(io[k][0],keep)+l+k*up;io[k][1]=bg_scale(io[k][1],keep)+r+k*side;}
        land(s,next[t],2);
        io[3][0]=bg_scale(io[3][0],s->keep)+s->wet[0];io[3][1]=bg_scale(io[3][1],s->keep)+s->wet[1];
        s->wet[0]+=s->rise[0];s->wet[1]+=s->rise[1];
    }
}
void bg_space_run(bg_space *s,int32_t (*io)[2],unsigned n){
    while(n){
        if(!s->mix&&!s->to_mix)return;
#ifndef __arm__
        if(s->quarter||s->pace||n<16u){loose(s,*io++);--n;continue;}
#else
        if(n<16u)return;                            /* never past the end */
#endif
        whole(s,io);io+=16;n-=16u;
    }
}
