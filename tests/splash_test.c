/* SPDX-License-Identifier: GPL-3.0-only */
#include "../ui/splash.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t f[1024],before[1024];
static unsigned lit(void){unsigned n=0;for(unsigned i=0;i<1024;++i)for(unsigned k=0;k<8;++k)n+=(f[i]>>k)&1u;return n;}
int main(void){
    unsigned length=0,still=0,most=0;
    for(uint32_t t=0;bg_splash_draw(f,t);++t){        /* every millisecond: no moment falls outside the picture */
        if(t%33u==0u){
            const unsigned n=lit();if(n>most)most=n;
            assert(t<200||t>=17900||n>20);
            if(t>200&&t<17900&&!memcmp(before,f,1024))++still;
            memcpy(before,f,1024);
        }
        length=t+1;
    }
    assert(length==18200&&!lit()&&!bg_splash_draw(f,4000000000u)&&still<12&&most<4000);
    {   /* The small ones: always somebody about, always moving, and louder is somewhere else. */
        unsigned fewest=9999,crowd=0;
        for(unsigned m=0;m<30u;++m){
            unsigned empty=0,same=0,scared=0;
            for(uint32_t t=0;t<80000u;t+=133u){
                memset(f,0,1024);bg_guests_draw(f,m,t,0);const unsigned n=lit();empty+=n<8u;if(n>crowd)crowd=n;
                same+=!memcmp(before,f,1024);memcpy(before,f,1024);
                memset(f,0,1024);bg_guests_draw(f,m,t,65535);scared+=memcmp(before,f,1024)!=0;
                memset(f,255,1024);bg_guests_draw(f,m,t*53687u,(t*7919u)&65535u); /* any moment at all */
            }
            assert(empty<240u&&same<120u&&scared>360u);if(600u-empty<fewest)fewest=600u-empty;
        }
        memset(f,0,1024);bg_guests_draw(f,30,5000,0);assert(!lit()&&crowd<2600u);
        printf("Guests: in sight in at least %u of 602 moments, at most %u pixels.\n",fewest,crowd);
    }
    printf("Opening film: %u ms, at most %u pixels lit, %u still frames. Passed.\n",length,most,still);
}
