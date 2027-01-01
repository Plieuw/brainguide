/* SPDX-License-Identifier: GPL-3.0-only */
#include "../ui/keep.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t m[256];static bg_keep k;
int main(void){
    memset(m,0xff,256);bg_keep_open(&k,m);assert(k.usable&&!k.ours&&!k.known&&!k.spare);
    memset(m,0,256);bg_keep_open(&k,m);assert(!k.usable);
    memset(m,0xff,256);m[255]=1;bg_keep_open(&k,m);assert(!k.usable);
    m[255]=0xff;uint8_t cal[80],p[32];for(unsigned i=0;i<80;++i)cal[i]=(uint8_t)(i*7);
    for(unsigned n=0;n<4;++n){bg_keep_open(&k,m);assert(!k.spare&&k.usable);bg_keep_spare(p,cal,n);memcpy(m+64+32*n,p,32);}
    bg_keep_open(&k,m);assert(k.spare&&!memcmp(k.calibration,cal,80)&&!k.known);
    /* A long life, torn at every byte of every write: always the new or the old. */
    bg_kept now={0,{1,2,3,4,5}},old=now;
    for(unsigned r=0;r<400;++r){
        old=now;now.model=(uint8_t)((r*7+1)%30);now.space[r%(int)BG_ROOM]=(int16_t)(r*81);
        bg_keep_open(&k,m);bg_keep_state(&k,p,&now);const unsigned at=k.next*32u;
        for(unsigned cut=0;cut<32;++cut)for(unsigned junk=0;junk<2;++junk){
            uint8_t torn[256];memcpy(torn,m,256);memcpy(torn+at,p,cut);if(junk)memset(torn+at+cut,0xff,32-cut);
            bg_keep t;bg_keep_open(&t,torn);assert(t.usable&&t.spare);
            if(r)assert(t.known&&(bg_keep_same(&t.last,&old)||bg_keep_same(&t.last,&now)));
        }
        memcpy(m+at,p,32);bg_keep_stored(&k,&now);
        bg_keep t;bg_keep_open(&t,m);assert(t.known&&bg_keep_same(&t.last,&now)&&t.count==k.count&&t.next==k.next);
    }
    /* Any single wrong bit is noticed. */
    for(unsigned b=0;b<2048;++b){m[b/8]^=(uint8_t)(1u<<(b%8));bg_keep_open(&k,m);assert(k.usable&&(b/8<64?k.spare&&(bg_keep_same(&k.last,&now)||bg_keep_same(&k.last,&old)):b/8<192?!k.spare:k.spare));m[b/8]^=(uint8_t)(1u<<(b%8));}
    puts("Memory: blank, foreign, torn and damaged pieces, spare calibration. Passed.");
}
