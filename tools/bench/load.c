/* SPDX-License-Identifier: GPL-3.0-only
 * Emulated Cortex-M7: worst audio block per model, controls included as on the
 * module, in instructions, not cycles. The module makes two blocks at a time, so
 * what counts is the worst pair, over two. */
#include "ui/controls.h"
#define R(a) (*(volatile uint32_t*)(a))
void *memset(void*,int,__SIZE_TYPE__);void *memcpy(void*,const void*,__SIZE_TYPE__);
__attribute__((used)) void *memset(void*t,int v,__SIZE_TYPE__ n){unsigned char*d=t;while(n&&((__UINTPTR_TYPE__)d&3u)){*d++=(unsigned char)v;n--;}uint32_t*q=(uint32_t*)(void*)d;const uint32_t x=(uint32_t)(v&255)*0x01010101u;for(;n>=16;n-=16){*q++=x;*q++=x;*q++=x;*q++=x;}d=(unsigned char*)q;while(n--)*d++=(unsigned char)v;return t;}
__attribute__((used)) void *memcpy(void*t,const void*f,__SIZE_TYPE__ n){unsigned char*d=t;const unsigned char*s=f;while(n--)*d++=*s++;return t;}
static bg_wind w;static bg_controls c;static bg_space sp;static uint16_t in[BG_INPUTS];
static void sh(int op,const void*a){register int r0 __asm__("r0")=op;register const void*r1 __asm__("r1")=a;__asm__ volatile("bkpt 0xab":"+r"(r0):"r"(r1):"memory");}
static void pn(uint32_t n){char b[12];int i=11;b[i]=0;do{b[--i]='0'+n%10;n/=10;}while(n);sh(4,b+i);sh(4," ");}
static uint32_t now(void){return R(0xE000E018);}
void __attribute__((used)) main_(void);void main_(void){R(0xE000E014)=0xffffff;R(0xE000E018)=0;R(0xE000E010)=5;bg_wind_init(&w,96000);bg_space_init(&sp);w.space=&sp;
for(int m=0;m<30;m++){bg_controls_init(&c);c.anchor=m;c.space[4]=16000;c.value[1][4]=16000*512;for(int i=0;i<BG_INPUTS;i++)in[i]=32768;uint32_t A=0,U=0,P=0,M=0;
for(int h=0;h<900;h++){in[BG_IN_VOCT]=46810-(h/50%7)*546-(h%16)*8;in[BG_IN_TRIG]=h%50<10?(h%100<50?20000:1000):60000;in[h&1?BG_IN_TIMBRE:BG_IN_MORPH]=h*73;in[BG_IN_HARMONICS]=h*41;in[BG_IN_TIMBRE_AMOUNT]=in[BG_IN_MORPH_AMOUNT]=65000;in[BG_IN_FM_AMOUNT]=h*60;
uint32_t t=now();unsigned x=bg_controls_update(&c,&w,in,h<20?0:1);uint32_t u=(t-now())&0xffffff;if(x!=w.model){bg_wind_select(&w,x);bg_controls_selected(&c,&w);t=now();}{bg_frame out[64];bg_wind_run(&w,out,64);}t=(t-now())&0xffffff;if(h>30){if(t>A)A=t;if((t+P)/2>M)M=(t+P)/2;if(u>U)U=u;}P=t;}
sh(4,bg_wind_info(m)->name);sh(4," worst pair ");pn(M*40);sh(4,"block ");pn(A*40);sh(4,"of which controls ");pn(U*40);sh(4,"notes ");pn(bg_wind_notes(&w));sh(4,"\n");}
sh(0x18,(void*)0x20026);for(;;);}
__attribute__((section(".vec"),used)) const uint32_t vec[2]={0x20200000,(uint32_t)main_};
