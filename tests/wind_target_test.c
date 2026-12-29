/* SPDX-License-Identifier: GPL-3.0-only */
#include "../core/wind.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define RCC 0x58024400u
#define DMA2 0x40020400u
#define GPIOE 0x58021000u
#define GPIOD 0x58020C00u
#define SPI3 0x40003c00u
#define WORDS 256u
extern uint32_t bg_dma[];
extern void main_loop(int);
extern int bg_wind_service(void);
extern unsigned bg_wind_selected(void);
extern uint32_t bg_model_indicator_word(unsigned);
static struct{uint32_t a,v;} cells[128];
static unsigned used;
#define GPIOB 0x58020400u
static uint8_t shift,screen[1024];
static unsigned bits,pixels,commands;
extern int bg_display_service(void);
static uint32_t *cell(uint32_t a){
    for(unsigned i=0;i<used;++i)if(cells[i].a==a)return &cells[i].v;
    assert(used<128);cells[used].a=a;cells[used].v=0;return &cells[used++].v;
}
volatile uint32_t *reg(uint32_t a){return cell(a);}
void sim_set(uint32_t a,uint32_t v){
    assert((a>=RCC&&a<RCC+0x100u)||(a>=0x58020000u&&a<0x58021400u)||
           (a>=SPI3&&a<SPI3+0x100u)||(a>=DMA2&&a<DMA2+0x100u)||
           a==0x5802480cu||a==0xE000E104u||a==0x58024818u||a==0x40020824u||a==0x58004800u);
    if(a==0x58024818u)v|=1u<<13;
    /* Dividers and PLL factors only change while the PLLs are stopped. */
    if(a==RCC+0x28u||a==RCC+0x30u)assert(!(*cell(RCC)&(1u<<24)));
    if(a==RCC+0x38u)assert(!(*cell(RCC)&(1u<<26)));
    /* Bus dividers must precede the switch to 400 MHz. */
    if(a==RCC+0x10u&&(v&7u)==3u)assert(*cell(RCC+0x18u)==0x48u&&(*cell(RCC)&(1u<<25))&&(*cell(0x58024818u)>>14)==3u);
    if(a==GPIOE+0x18u){
        uint32_t *o=cell(GPIOE+0x14u);*o=(*o|(v&0xffffu))&~(v>>16);return;
    }
    if(a==GPIOB+0x18u){ /* the display: data is sampled on the rising clock */
        uint32_t *o=cell(GPIOB+0x14u);const uint32_t was=*o;
        *o=(*o|(v&0xffffu))&~(v>>16);
        if((*o&~was&(1u<<13))&&!(*o&(1u<<12))){
            shift=(uint8_t)(shift<<1|((*o>>15)&1u));
            if(++bits==8u){bits=0;if(*o&(1u<<14)){if(pixels<1024u)screen[pixels]=shift;++pixels;}else ++commands;}
        }
        return;
    }
    if(a==RCC){
        v&=~((1u<<2)|(1u<<17)|(1u<<25)|(1u<<27)|(1u<<29));
        if(v&1u)v|=1u<<2;
        if(v&(1u<<16))v|=1u<<17;
        for(unsigned p=24;p<=28;p+=2)if(v&(1u<<p))v|=1u<<(p+1);
    }
    if(a==RCC+0x10u)v=(v&~(7u<<3))|((v&7u)<<3);
    if(a==DMA2+0x08u){*cell(DMA2)&=~v;return;}
    *cell(a)=v;
}
static void block(unsigned flag){
    uint32_t copy[WORDS/2u];unsigned inactive=(flag&0x800u)?0u:WORDS/2u;
    memcpy(copy,bg_dma+inactive,sizeof copy);
    *cell(DMA2)=flag;assert(bg_wind_service()==1);
    assert(memcmp(copy,bg_dma+inactive,sizeof copy)==0); /* never overwrite active half */
    assert((*cell(DMA2)&flag)==0);
    unsigned offset=(flag&0x800u)?WORDS/2u:0u;
    for(unsigned i=offset;i<offset+WORDS/2u;++i){
        uint32_t w=bg_dma[i];assert((uint16_t)w==(uint16_t)(w>>16));
        assert(abs((int)(int16_t)w)<=3000);
    }
}
static void blocks(unsigned n){for(unsigned i=0;i<n;++i)block(i&1u?0x800u:0x400u);}
int main(void){
    *cell(GPIOD+0x10u)=(1u<<9)|(1u<<10);
    main_loop(1);
    assert(bg_wind_selected()==0);
    {
        const uint32_t ck=*cell(RCC+0x28u),d1=*cell(RCC+0x30u),d2=*cell(RCC+0x38u);
        const double cpu=8./((ck>>4)&63u)*((d1&511u)+1u)/(((d1>>9)&127u)+1u);
        const double fs=8e6/((ck>>12)&63u)*((d2&511u)+1u)/(((d2>>9)&127u)+1u)/256./7.;
        assert((*cell(RCC+0x10u)>>3&7u)==3u&&cpu==400.&&fs>95980.&&fs<95984.);
        printf("Clocks: CPU %.0f MHz, audio %.1f Hz\n",cpu,fs);
    }
    assert(*cell(DMA2+0x2cu)==WORDS);
    assert((*cell(GPIOE+0x14u)&(1u<<11))==0);
    /* Interrupts are armed and the display got its 28 start-up bytes. */
    assert(*cell(0xE000E104u)==1u<<25&&((*cell(DMA2+0x28u)>>2)&7u)==7u&&commands==28&&!pixels);
    assert(!bg_display_service());
    blocks(200);
    commands=0;assert(bg_display_service()==1&&pixels==1024&&commands==24&&!bits);
    unsigned lit=0;for(unsigned i=0;i<1024;++i)for(unsigned k=0;k<8;++k)lit+=(screen[i]>>k)&1u;
    assert(lit>150&&lit<5000&&!bg_display_service());
    printf("Display: full frame over the wire, %u pixels lit\n",lit);
    int peak=0,different=0;
    for(unsigned i=0;i<WORDS;i+=2){int x=abs((int)(int16_t)bg_dma[i]);if(x>peak)peak=x;different+=bg_dma[i]!=bg_dma[i+1];}
    assert(peak>100&&different>0);
    for(unsigned bank=0;bank<2u;++bank){
        for(unsigned slot=1;slot<BG_WIND_MODELS;++slot){
            *cell(GPIOD+0x10u)=1u<<10;blocks(110);
            assert(bg_wind_selected()==bank*BG_WIND_MODELS+slot);
            *cell(GPIOD+0x10u)=(1u<<9)|(1u<<10);blocks(30);
        }
        /* BANK preserves the slot, then back. */
        const unsigned m=bank*BG_WIND_MODELS+9u;
        for(unsigned k=1;k<=2u;++k){
            *cell(GPIOD+0x10u)=1u<<9;blocks(110);
            assert(bg_wind_selected()==(m+k*BG_WIND_MODELS)%BG_MODEL_COUNT);
            *cell(GPIOD+0x10u)=(1u<<9)|(1u<<10);blocks(30);
        }
        *cell(GPIOD+0x10u)=1u<<10;blocks(110);
        assert(bg_wind_selected()==bank*BG_WIND_MODELS);
        *cell(GPIOD+0x10u)=(1u<<9)|(1u<<10);blocks(30);
        if(!bank){
            *cell(GPIOD+0x10u)=1u<<9;blocks(110);
            assert(bg_wind_selected()==BG_WIND_MODELS);
            *cell(GPIOD+0x10u)=(1u<<9)|(1u<<10);blocks(30);
        }
    }
    assert(bg_model_indicator_word(0)==0xf00001u);
    assert(bg_model_indicator_word(9)==0xf40000u);
    assert(bg_model_indicator_word(10)==0xf00002u);
    assert(bg_model_indicator_word(19)==0xf80000u);
    /* Both held retriggers, staggered release must not select another model. */
    *cell(GPIOD+0x10u)=(1u<<9)|(1u<<10);blocks(30);
    *cell(GPIOD+0x10u)=0;blocks(110);
    *cell(GPIOD+0x10u)=1u<<9;blocks(110);
    assert(bg_wind_selected()==BG_WIND_MODELS);
    *cell(DMA2)=0xc00u;assert(bg_wind_service()==-1);assert(*cell(GPIOE+0x14u)&(1u<<11));
    puts("Wind target: all 20 button choices, indicator banks, chord, wraparound, active-half isolation, DMA overrun mute passed.");
}
