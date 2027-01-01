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
            assert(t<200||t>=4800||n>20);
            if(t>200&&t<4800&&!memcmp(before,f,1024))++still;
            memcpy(before,f,1024);
        }
        length=t+1;
    }
    assert(length==5000&&!lit()&&!bg_splash_draw(f,4000000000u)&&still<12&&most<4000);
    /* One visitor for every model, now and then. */
    static uint8_t work[2048];
    for(unsigned m=0;m<32u;++m){
        unsigned there=0;
        for(uint32_t t=0;t<240000u;t+=133u){
            memset(f,0,1024);bg_guests_draw(f,m,t,0);bg_guests_draw(f,m,t,work);there+=lit()>0;
            memset(f,255,1024);bg_guests_draw(f,m,t*53687u,t&1u?work:0);         /* any moment at all */
        }
        assert(m<30u&&m!=7u?there>40u&&there<260u:!there);
    }
    /* Behind or in front, never first one and then the other, and both about as often. */
    unsigned ahead=0,behind=0;
    for(unsigned m=0;m<30u;++m)for(unsigned lap=0;lap<12u;++lap){
        unsigned far=0,near_=0;
        for(uint32_t t=0;t<90000u;t+=500u){
            memset(f,0,1024);bg_guests_draw(f,m,lap*90000u+t,0);far+=lit()>0;
            memset(f,0,1024);bg_guests_draw(f,m,lap*90000u+t,work);near_+=lit()>0;
        }
        assert(m==7u?!far&&!near_:m==24u?far||near_:!far!=!near_);
        if(m!=24u){ahead+=near_>0;behind+=far>0;}
    }
    assert(ahead>110u&&behind>110u);
    printf("Opening film: %u ms, at most %u pixels lit, %u still frames. Passed.\n",length,most,still);
}
