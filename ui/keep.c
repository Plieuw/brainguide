/* SPDX-License-Identifier: GPL-3.0-only */
#pragma GCC optimize("Os","no-unroll-loops","no-peel-loops") /* room for the sound */
#include "keep.h"
/* The last two came later: a state from before has zeroes there, and those mean where they start. */
static unsigned usual(unsigned i){return i==5u?BG_HARM_CV:i==6u?BG_HARM_IN:0u;}
#define PART 20u /* bytes of the calibration in a piece */
/* A piece: "BGS" or "BGC" and a number, 26 bytes, and a check over all of it. */
static unsigned check(const uint8_t *p){
    unsigned c=0xFFFFu;
    for(unsigned i=0;i<30u;++i){
        c^=(unsigned)p[i]<<8;
        for(unsigned b=0;b<8u;++b)c=(c<<1^(c&0x8000u?0x1021u:0u))&0xFFFFu;
    }
    return c;
}
static void name(uint8_t *p,char kind,unsigned n){
    for(unsigned i=0;i<BG_KEEP_PIECE;++i)p[i]=0;
    p[0]='B';p[1]='G';p[2]=(uint8_t)kind;p[3]=(uint8_t)n;
}
static void seal(uint8_t *p){const unsigned c=check(p);p[30]=(uint8_t)(c>>8);p[31]=(uint8_t)c;}
static int named(const uint8_t *p,char kind,unsigned n){return p[0]=='B'&&p[1]=='G'&&p[2]==(uint8_t)kind&&p[3]==n;}
static int whole(const uint8_t *p){return check(p)==((unsigned)p[30]<<8|p[31]);}
void bg_keep_open(bg_keep *k,const uint8_t bytes[BG_KEEP_BYTES]){
    uint8_t *const z=(uint8_t *)k;for(unsigned i=0;i<sizeof *k;++i)z[i]=0;
    unsigned blank=1,parts=0;
    for(unsigned i=0;i<BG_KEEP_BYTES;++i)if(bytes[i]!=0xFFu)blank=0;
    for(unsigned n=0;n<2u;++n){
        const uint8_t *const p=bytes+n*BG_KEEP_PIECE;
        if(!named(p,'S',1))continue;
        k->ours=1;
        if(!whole(p))continue;
        const uint32_t count=(uint32_t)p[4]|(uint32_t)p[5]<<8|(uint32_t)p[6]<<16|(uint32_t)p[7]<<24;
        if(k->known&&(int32_t)(count-k->count)<=0)continue;
        bg_kept s;s.model=p[8];int fair=s.model<BG_ALL_MODELS;
        for(unsigned i=0;i<BG_ROOM;++i){
            const unsigned v=((unsigned)p[10u+2u*i]|(unsigned)p[11u+2u*i]<<8)^usual(i);
            if(v>32767u)fair=0;
            s.space[i]=(int16_t)(v&32767u);
        }
        if(!fair)continue;
        k->last=s;k->count=count;k->known=1;k->next=(uint8_t)(1u-n);
    }
    for(unsigned n=0;n<BG_KEEP_SPARES;++n){
        const uint8_t *const p=bytes+(BG_KEEP_SPARE+n)*BG_KEEP_PIECE;
        if(!named(p,'C',n))continue;
        k->ours=1;
        if(!whole(p))continue;
        ++parts;for(unsigned i=0;i<PART;++i)k->calibration[n*PART+i]=p[4u+i];
    }
    k->spare=parts==BG_KEEP_SPARES;
    k->usable=(uint8_t)(k->ours||blank);
}
void bg_keep_spare(uint8_t piece[BG_KEEP_PIECE],const uint8_t calibration[BG_CAL_BYTES],unsigned n){
    name(piece,'C',n);for(unsigned i=0;i<PART;++i)piece[4u+i]=calibration[n*PART+i];
    seal(piece);
}
void bg_keep_state(const bg_keep *k,uint8_t piece[BG_KEEP_PIECE],const bg_kept *now){
    const uint32_t count=k->count+1u;
    name(piece,'S',1);
    for(unsigned i=0;i<4u;++i)piece[4u+i]=(uint8_t)(count>>(8u*i));
    piece[8]=now->model;
    for(unsigned i=0;i<BG_ROOM;++i){const unsigned v=(unsigned)now->space[i]^usual(i);piece[10u+2u*i]=(uint8_t)v;piece[11u+2u*i]=(uint8_t)(v>>8);}
    seal(piece);
}
void bg_keep_stored(bg_keep *k,const bg_kept *now){k->last=*now;k->known=1;++k->count;k->next^=1u;}
int bg_keep_same(const bg_kept *a,const bg_kept *b){
    int same=a->model==b->model;
    for(unsigned i=0;i<BG_ROOM;++i)same&=a->space[i]==b->space[i];
    return same;
}
