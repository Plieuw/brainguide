/* SPDX-License-Identifier: GPL-3.0-only */
#include "../ui/splash.h"
#include "../ui/guests.h"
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
    /* One visitor for every model, now and then. */
    static uint8_t work[2048];
    for(unsigned m=0;m<32u;++m){
        unsigned there=0;
        for(uint32_t t=0;t<240000u;t+=133u){
            memset(f,0,1024);bg_guests_draw(f,m,t,0);bg_guests_draw(f,m,t,work);there+=lit()>0;
            memset(f,255,1024);bg_guests_draw(f,m,t*53687u,t&1u?work:0);         /* any moment at all */
        }
        assert(m<30u&&m!=7u?there>60u&&there<260u:!there);
    }
    printf("Opening film: %u ms, at most %u pixels lit, %u still frames. Passed.\n",length,most,still);
}
