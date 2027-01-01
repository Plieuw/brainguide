/* SPDX-License-Identifier: GPL-3.0-only */
#include "../core/wind.h"
#include "../ui/crash.h"
#include "../ui/splash.h"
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
#define WORDS 512u
extern uint32_t bg_dma[];
extern void main_loop(int);
extern int bg_wind_service(void);
extern unsigned bg_wind_selected(void);
extern uint32_t bg_model_indicator_word(unsigned);
static struct{uint32_t a,v;} cells[256];
static unsigned used;
#define GPIOB 0x58020400u
static uint8_t shift,screen[1024];
static unsigned bits,pixels,commands;
extern int bg_display_service(void);
extern void bg_monitor(const uint32_t *);
static uint32_t *cell(uint32_t a){
    for(unsigned i=0;i<used;++i)if(cells[i].a==a)return &cells[i].v;
    assert(used<256);cells[used].a=a;cells[used].v=0;return &cells[used++].v;
}
/* Converters, jack selector and settings memory of a make-believe module. */
#define ADC1 0x40022000u
#define ADC2 0x40022100u
#define ADC3 0x58026000u
#define I2C1 0x40005400u
static uint16_t pin_value[3][20];
static unsigned plugged,ee_bytes,ee_at,converted;
static int dead_adc,dead_clock;
static unsigned slow_pins; /* ms before the pull-ups of the buttons have done their work */
static uint8_t settings[0x8000];
static uint32_t spent,cost; /* the cycle counter, and what an interrupt takes */
static unsigned ee_left,ee_writes,ee_dead;
extern int32_t bg_target_knob(unsigned);
extern int bg_target_calibrated(void);
extern int bg_target_reverb(void);
extern int32_t bg_target_space(unsigned);
extern unsigned bg_target_lighter(void);
static int adc_of(uint32_t a){return a>=ADC1&&a<ADC1+0x100u?0:a>=ADC2&&a<ADC2+0x100u?1:a>=ADC3&&a<ADC3+0x100u?2:-1;}
static const uint32_t adc_base[3]={ADC1,ADC2,ADC3};
volatile uint32_t *reg(uint32_t a){
    static uint32_t temporary;const int k=adc_of(a);
    if(k>=0&&a==adc_base[k]){temporary=dead_adc?0u:5u;return &temporary;}
    if(k>=0&&a==adc_base[k]+0x40u){
        const unsigned ch=(*cell(adc_base[k]+0x30u)>>6)&31u;
        assert((*cell(adc_base[k]+0x1Cu)>>ch)&1u);     /* only preselected pins */
        assert(*cell(adc_base[k]+0x08u)&1u);++converted;
        /* As many readings summed as are divided away again. */
        const uint32_t deep=*cell(adc_base[k]+0x10u),shift=(deep>>5)&15u;
        assert(!(deep&~0x03ff01e1u)&&((deep>>16)+1u)==1u<<shift&&(deep&1u)==(shift!=0u));
        temporary=pin_value[k][ch];
        if(k==2&&ch==1u){
            const uint32_t o=*cell(GPIOD+0x14u);assert(!(o&8u)&&(o&7u)>=3u);
            temporary=(plugged>>((o&7u)-3u))&1u?65000u:300u;
        }
        return &temporary;
    }
    if(a==GPIOD+0x10u&&slow_pins){temporary=0;return &temporary;}
    if(a==0xE0001004u){spent+=cost;temporary=spent;return &temporary;}
    if(a==I2C1+0x18u){temporary=ee_dead?0u:0x66u;return &temporary;}
    if(a==I2C1+0x24u){temporary=settings[ee_at++&0x7fffu];return &temporary;}
    return cell(a);
}
void sim_set(uint32_t a,uint32_t v){
    assert((a>=RCC&&a<RCC+0x100u)||(a>=0x58020000u&&a<0x58021400u)||
           (a>=SPI3&&a<SPI3+0x100u)||(a>=DMA2&&a<DMA2+0x100u)||
           a==0x5802480cu||a==0xE000E010u||a==0xE000E014u||a==0xE000E018u||a==0xE000E438u||a==0xE000ED20u||a==0xE000E104u||a==0x58000404u||a==0xE000EDFCu||a==0xE0001FB0u||a==0xE0001000u||a==0xE0001004u||a==0x40022308u||a==0x58026308u||adc_of(a)>=0||(a>=I2C1&&a<I2C1+0x30u)||a==0x58024818u||a==0x40020824u||a==0x58004800u);
    if(a==0x58024818u)v|=1u<<13;
    if(a==0x58004800u&&slow_pins)--slow_pins;
    if(adc_of(a)>=0&&(a&0xffu)==0x08u)v&=~((1u<<31)|4u);
    if(a==I2C1+0x04u&&(v&(1u<<13))){
        if(!(v&(1u<<10))){ee_bytes=0;ee_left=(v>>16)&255u;assert(ee_left==2u||ee_left==34u);}
    }
    if(a==I2C1+0x28u){
        assert(++ee_bytes<=ee_left);
        if(ee_bytes<=2u)ee_at=(ee_at<<8|(v&255u))&0xffffu;
        else{ /* data: only ever in the last 256 bytes, and within one piece */
            assert(ee_at>=0x7f00u&&ee_at<0x8000u&&(ee_at%32u)==ee_bytes-3u);settings[ee_at++]=(uint8_t)v;if(ee_bytes==34u)++ee_writes;
        }
    }
    if(a==GPIOD+0x18u){uint32_t *o=cell(GPIOD+0x14u);*o=(*o|(v&0xffffu))&~(v>>16);return;}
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
        if((v&(1u<<16))&&!dead_clock)v|=1u<<17;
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
        assert(abs((int)(int16_t)w)<=27000);
    }
}
static void blocks(unsigned n){for(unsigned i=0;i<n;i+=2)block(i&2u?0x800u:0x400u);} /* two at a time */
/* Reads the error screen back by drawing the same words with the same letters. */
static int says(const char *word,unsigned x,unsigned row,unsigned big){
    static uint8_t want[1024];static bg_crash none;unsigned n=0;(void)none;
    extern void bg_crash_text(uint8_t *,unsigned,unsigned,const char *,unsigned);
    memset(want,0,1024);bg_crash_text(want,x,row,word,big);
    while(word[n])++n;
    for(unsigned p=row;p<row+big;++p)for(unsigned i=x;i<x+n*6u*big-big;++i)if(screen[p*128u+i]!=want[p*128u+i])return 0;
    return 1;
}
static void show(const char *why){
    printf("Error screen, %s:\n",why);
    if(getenv("SHOW"))for(unsigned y=0;y<64;y+=2){for(unsigned x=0;x<128;++x){const int a=(screen[y/8*128+x]>>(y%8))&1,b=(screen[y/8*128+x]>>(y%8+1))&1;fputs(a?b?"\u2588":"\u2580":b?"\u2584":" ",stdout);}puts("");}
}
static void put(unsigned at,float f){memcpy(settings+at,&f,4);}
int main(void){
    for(unsigned k=0;k<3;++k)for(unsigned i=0;i<20;++i)pin_value[k][i]=32768;
    pin_value[1][19]=46810;pin_value[0][5]=60000;     /* 0 V, no trigger */
    memset(settings,0xff,sizeof settings);memset(settings,0,256);settings[0x90]=0xBB;
    static const float cal[8][2]={{.025f,-1.03f},{25.71f,-60.f},{0,-60.f},{0,-1.f},{0,-1.6f},{0,-1.6f},{.4f,-.6f},{.49f,-.6f}};
    for(unsigned i=0;i<8;++i){put(0x40+10*i,cal[i][0]);put(0x44+10*i,cal[i][1]);}
    *cell(GPIOD+0x10u)=(1u<<9)|(1u<<10);
    *cell(GPIOD+0x10u)=(1u<<9)|(1u<<10);
    main_loop(1);
    assert(bg_target_calibrated());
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
    {   /* The film plays to its end while the sound goes on, then the model appears. */
        static uint8_t film[1024];uint32_t at=130;unsigned frames=1;   /* about 200 halves of 2/3 ms */
        while(at<140&&bg_splash_draw(film,at)&&memcmp(film,screen,1024))++at;
        for(;;++frames){
            assert(bg_splash_draw(film,at)&&!memcmp(film,screen,1024));
            blocks(60);pixels=0;assert(bg_display_service()==1);at+=40;
            if(!bg_splash_draw(film,at))break;
        }
        printf("Opening film over the wire: %u frames\n",frames);assert(at>=5000);
    }
    unsigned lit=0;for(unsigned i=0;i<1024;++i)for(unsigned k=0;k<8;++k)lit+=(screen[i]>>k)&1u;
    assert(lit>150&&lit<5000&&!bg_display_service());
    printf("Display: full frame over the wire, %u pixels lit\n",lit);
    int peak=0,different=0;                 /* a whole second: it breathes */
    for(unsigned b=0;b<750;++b){blocks(2);for(unsigned i=0;i<WORDS;i+=2){int x=abs((int)(int16_t)bg_dma[i]);if(x>peak)peak=x;different+=bg_dma[i]!=bg_dma[i+1];}}
    printf("Peak in a second: %d\n",peak);assert(peak>15000&&different>0);
    #define PRESS(bits,n) do{*cell(GPIOD+0x10u)=((1u<<9)|(1u<<10))&~(bits);blocks(n);*cell(GPIOD+0x10u)=(1u<<9)|(1u<<10);blocks(110);}while(0)
    for(unsigned bank=0;bank<3u;++bank){
        for(unsigned slot=1;slot<=BG_WIND_MODELS;++slot){
            PRESS(1u<<9,60);assert(bg_wind_selected()==bank*BG_WIND_MODELS+slot%BG_WIND_MODELS);
        }
        PRESS(1u<<10,60);assert(bg_wind_selected()==(bank+1u)%3u*BG_WIND_MODELS);
    }
    PRESS(1u<<10,60);                                         /* to the strings */
    /* MODEL held: the knobs move the space and nothing else, and the press does
     * not change the model. Afterwards the knob takes over without a jump. */
    *cell(GPIOD+0x10u)=1u<<10;blocks(60);
    pin_value[2][0]=62000;blocks(80);
    assert(bg_target_space(0)>30000&&bg_target_knob(0)==0);
    *cell(GPIOD+0x10u)=(1u<<9)|(1u<<10);blocks(110);
    assert(bg_wind_selected()==BG_WIND_MODELS&&bg_target_knob(0)==0);
    pin_value[2][0]=58000;blocks(80);assert(bg_target_knob(0)<-500&&bg_target_knob(0)>-4000);
    pin_value[2][0]=0;blocks(80);assert(bg_target_knob(0)<-32000);pin_value[2][0]=50000;blocks(80);assert(bg_target_knob(0)>15000&&bg_target_space(0)>30000);
    pin_value[2][0]=32768;blocks(80);
    /* BANK held long shows the load and leaves the bank alone. */
    PRESS(1u<<10,900);assert(bg_wind_selected()==BG_WIND_MODELS);
    assert(bg_model_indicator_word(0)==0xf00001u);
    assert(bg_model_indicator_word(9)==0xf40000u);
    assert(bg_model_indicator_word(10)==0xf00002u);
    assert(bg_model_indicator_word(19)==0xf80000u);
    assert(bg_model_indicator_word(20)==0xf00003u&&bg_model_indicator_word(29)==0xfc0000u);
    /* Every knob and jack on its own pin arrives where it belongs. */
    static const uint8_t where[4][2]={{2,0},{0,10},{0,16},{0,15}};
    for(unsigned k=0;k<4;++k){
        pin_value[where[k][0]][where[k][1]]=65535;blocks(80);
        for(unsigned j=0;j<4;++j)assert(j==k?bg_target_knob(j)>(k==3?16000:32000):bg_target_knob(j)==0);
        pin_value[where[k][0]][where[k][1]]=32768;blocks(80);assert(bg_target_knob(k)==0);
    }
    pin_value[0][11]=pin_value[0][17]=pin_value[0][15]=65535;  /* all attenuverters up */
    static const uint8_t cv[3]={8,7,4};
    plugged=4u|8u|16u;                                        /* TIMBRE, FM, MORPH */
    for(unsigned k=0;k<3;++k){
        blocks(80);const int32_t rest=bg_target_knob(k+1);assert(abs((int)rest)<400);
        pin_value[0][cv[k]]=18000;blocks(80);assert(bg_target_knob(k+1)>16000);pin_value[0][cv[k]]=32768;
    }
    plugged=0;pin_value[0][11]=pin_value[0][17]=pin_value[0][15]=32768;
    pin_value[0][3]=20000;blocks(80);assert(bg_target_knob(0)>20000);pin_value[0][3]=32768;
    const unsigned was=bg_wind_selected();
    pin_value[0][18]=32768-7500;blocks(120);assert(bg_wind_selected()==(was+3u)%BG_ALL_MODELS);
    pin_value[0][18]=32768;blocks(120);assert(bg_wind_selected()==was);
    assert(converted>1000);
    puts("Knobs, attenuverters, CV, jack detection and MODEL CV reached the engine from their pins.");
    /* Both held retriggers, staggered release must not select another model. */
    *cell(GPIOD+0x10u)=(1u<<9)|(1u<<10);blocks(30);
    *cell(GPIOD+0x10u)=0;blocks(110);
    *cell(GPIOD+0x10u)=1u<<9;blocks(110);
    assert(bg_wind_selected()==BG_WIND_MODELS);
    /* A harmless FIFO flag goes by. A late block costs some of the picture,
     * the next old notes, the feedback points, the network, only a fifth the reverb, and none of them the sound; only a long run of them stops it, and then the display says so. */
    uint32_t before[WORDS];
    block(0x400u|0x40u);
    memcpy(before,bg_dma,sizeof before);
    *cell(DMA2)=0xc00u;assert(bg_wind_service()==1&&!(*cell(GPIOE+0x14u)&(1u<<11)));
    assert(!memcmp(before,bg_dma,sizeof before));             /* neither half touched */
    assert(bg_target_reverb()&&bg_target_lighter()==1);
    blocks(120);*cell(DMA2)=0xc00u;assert(bg_wind_service()==1&&bg_target_reverb()&&bg_target_lighter()==2);
    for(unsigned i=3;i<5;++i){blocks(120);*cell(DMA2)=0xc00u;assert(bg_wind_service()==1&&bg_target_reverb()&&bg_target_lighter()==i);}
    blocks(120);*cell(DMA2)=0xc00u;assert(bg_wind_service()==1&&bg_target_lighter()==5);
    /* The reverb stays away on this model and is back on the next, or sooner when it is easy. */
    *cell(GPIOD+0x10u)=(1u<<9)|(1u<<10);blocks(200);(void)bg_display_service();assert(!bg_target_reverb());
    PRESS(1u<<9,60);(void)bg_display_service();assert(bg_target_reverb());
    for(unsigned i=0;i<9;++i)PRESS(1u<<9,60);
    assert(bg_wind_selected()==BG_WIND_MODELS&&bg_target_reverb());
    blocks(200);while(bg_display_service()){}
    unsigned run=1;for(*cell(DMA2)=0xc00u;bg_wind_service()==1;*cell(DMA2)=0xc00u)++run;
    assert(run>150&&run<300&&(*cell(GPIOE+0x14u)&(1u<<11))&&!(*cell(DMA2+0x28u)&1u));
    pixels=0;assert(bg_display_service()==1&&pixels==1024&&!bg_display_service());
    show("a run of late blocks");assert(says("ERROR 5",0,0,2)&&says("TOO HEAVY",0,2,1)&&says("MODEL 11",0,6,1));
    *cell(DMA2)=0x400u;assert(bg_wind_service()==-1&&!*cell(DMA2));   /* or it would interrupt for ever */
    puts("Wind target: all 30 button choices, indicator banks, chord, wraparound, active-half isolation, DMA overrun mute passed.");
    /* Broken converters or an empty settings memory: it still plays, at noon. */
    dead_adc=1;settings[0x90]=0xff;*cell(DMA2)=0;used=0;
    *cell(GPIOD+0x10u)=(1u<<9)|(1u<<10);main_loop(1);
    *cell(DMA2)=0x200u;assert(bg_wind_service()==-1&&(*cell(GPIOE+0x14u)&(1u<<11)));
    *cell(DMA2)=0;used=0;*cell(GPIOD+0x10u)=(1u<<9)|(1u<<10);main_loop(1);
    assert(!bg_target_calibrated()&&(*cell(GPIOE+0x14u)&(1u<<11))==0);
    blocks(200);for(unsigned k=0;k<4;++k)assert(bg_target_knob(k)==0);
    puts("Falls back to noon without converters or calibration.");
    /* The monitor: quiet while all goes on, and it names what stands still. */
    static const uint32_t stacked[8]={0,0,0,0,0,0x24001235u,0x2400ABCDu,0};
    for(unsigned i=0;i<300;++i){blocks(4);(void)bg_display_service();bg_monitor(stacked);}
    assert(!(*cell(GPIOE+0x14u)&(1u<<11)));
    pixels=0;for(unsigned i=0;i<60&&!pixels;++i){blocks(2);bg_monitor(stacked);}
    show("the foreground hangs");assert(pixels==1024&&says("ERROR 3",0,0,2)&&says("SCREEN STUCK",0,2,1)&&says("P2400ABCD L24001235",0,3,1));
    assert(*cell(GPIOE+0x14u)&(1u<<11));
    used=0;*cell(GPIOD+0x10u)=(1u<<9)|(1u<<10);main_loop(1);blocks(2);
    pixels=0;for(unsigned i=0;i<12&&!pixels;++i){(void)bg_display_service();bg_monitor(stacked);}
    show("the sound hangs");assert(pixels==1024&&says("ERROR 4",0,0,2));
    /* Both buttons for ten seconds: the same screen, on purpose. */
    used=0;*cell(GPIOD+0x10u)=(1u<<9)|(1u<<10);main_loop(1);blocks(40);
    {   /* A button ends the film. */
        static uint8_t film[1024];for(unsigned i=0;i<25;++i){blocks(60);pixels=0;(void)bg_display_service();}
        uint32_t at=1000;while(at<1060&&bg_splash_draw(film,at)&&memcmp(film,screen,1024))++at;
        assert(at<1060);
        PRESS(1u<<10,60);*cell(GPIOD+0x10u)=1u<<9;blocks(60);pixels=0;(void)bg_display_service();*cell(GPIOD+0x10u)=(1u<<9)|(1u<<10);blocks(110);pixels=0;(void)bg_display_service();
        for(at=1000;at<1300;++at){(void)bg_splash_draw(film,at);assert(memcmp(film,screen,1024));}
    }
    *cell(GPIOD+0x10u)=0;blocks(14000);while(bg_display_service()){}
    pixels=0;blocks(1200);assert(bg_display_service()==1&&pixels==1024);show("asked for");assert(says("ERROR 0",0,0,2)&&says("TEST",0,2,1));
    /* Switched off and on: the model and the space are still there. */
    {
        #define POWER(keys) do{used=0;dead_adc=0;*cell(GPIOD+0x10u)=(keys);main_loop(1);*cell(GPIOD+0x10u)=(1u<<9)|(1u<<10);for(unsigned i=0;i<80;++i){blocks(2);(void)bg_display_service();}}while(0)
        #define WAIT(n) do{for(unsigned i=0;i<(n)/60u;++i){blocks(60);(void)bg_display_service();}}while(0)
        static uint8_t before[256];const unsigned both=(1u<<9)|(1u<<10);
        memset(settings+0x7f00,0xff,256);settings[0x90]=0xBB;for(unsigned i=0;i<20;++i)pin_value[0][i]=i==5u?60000:32768;
        memcpy(before,settings,256);
        POWER(both);assert(bg_wind_selected()==0&&bg_target_calibrated());ee_writes=0;
        WAIT(1200);assert(!ee_writes);                          /* not at once */
        WAIT(2400);assert(ee_writes==5);                        /* the spare calibration, then the state */
        WAIT(20000);assert(ee_writes==5);                       /* and then nothing */
        PRESS(1u<<10,60);PRESS(1u<<9,60);PRESS(1u<<9,60);WAIT(900);const unsigned chosen=bg_wind_selected();assert(chosen==12&&ee_writes==5);
        *cell(GPIOD+0x10u)=1u<<10;blocks(60);pin_value[2][0]=60000;blocks(80);*cell(GPIOD+0x10u)=both;blocks(110);pin_value[2][0]=32768;
        const int32_t room=bg_target_space(0);WAIT(9000);assert(ee_writes==6);
        POWER(both);assert(bg_wind_selected()==chosen&&bg_target_space(0)==room);WAIT(12000);assert(ee_writes==6);
        /* The buttons read as pressed until their lines are up: nobody holds them. The
         * owner lost the model this way up to 0.15. */
        for(slow_pins=1;slow_pins<=30;){const unsigned ms=slow_pins;POWER(both);assert(!slow_pins&&bg_wind_selected()==chosen);WAIT(4000);assert(ee_writes==6);slow_pins=ms+7;}
        slow_pins=0;
        POWER(1u<<9);assert(bg_wind_selected()==0);             /* a button held: from the start */
        POWER(both);assert(bg_wind_selected()==chosen);
        assert(!memcmp(before,settings,256));                   /* its own calibration is as it was */
        settings[0x90]=0xff;POWER(both);assert(bg_target_calibrated()&&bg_wind_selected()==chosen);settings[0x90]=0xBB; /* from the spare */
        /* Someone else lives there: hands off. */
        memset(settings+0x7f00,0x5a,256);POWER(both);ee_writes=0;WAIT(12000);assert(!ee_writes&&bg_wind_selected()==0);
        /* A memory that does not answer: it plays, from the start. */
        ee_dead=1;POWER(both);WAIT(12000);assert(!ee_writes&&bg_wind_selected()==0&&!bg_target_calibrated());ee_dead=0;
        puts("Model and space survive the power; calibration untouched, and spared.");
    }
    /* A busy start, with buttons still held, does not cost the film. */
    {
        for(unsigned hands=0;hands<2u;++hands){
        static uint8_t film[1024];used=0;*cell(GPIOD+0x10u)=hands?0:(1u<<9)|(1u<<10);main_loop(1);
        cost=2u*262000u;blocks(1000);*cell(GPIOD+0x10u)=(1u<<9)|(1u<<10);unsigned seen=0;
        for(unsigned i=0;i<60;++i){
            blocks(50);pixels=0;(void)bg_display_service();
            for(uint32_t at=1;at<5000u&&pixels==1024;++at)if(bg_splash_draw(film,at)&&!memcmp(film,screen,1024)){++seen;break;}
        }
        cost=0;printf("Opening film after a busy start%s: %u of 60 frames.\n",hands?", buttons held":"",seen);assert(seen>=59);}
    }
    /* Too much to do: one thing after the other is put aside, and comes back. */
    {
        used=0;*cell(GPIOD+0x10u)=(1u<<9)|(1u<<10);main_loop(1);blocks(200);
        assert(bg_target_lighter()==0);
        cost=2u*255000u;blocks(3000);assert(bg_target_lighter()==0&&bg_target_reverb()); /* 96 per cent is busy, but in time */
        cost=2u*262000u;blocks(8);cost=2u*200000u;blocks(600);assert(bg_target_lighter()==0); /* a short peak costs nothing */
        cost=2u*262000u;blocks(20);assert(bg_target_lighter()==1);
        for(unsigned i=2;i<5;++i){blocks(300);assert(bg_target_lighter()==i&&bg_target_reverb());}
        blocks(400);assert(bg_target_lighter()==5&&!bg_target_reverb());                       /* the reverb goes last */
        cost=2u*240000u;blocks(2000);assert(bg_target_lighter()==5);blocks(2500);for(unsigned i=0;i<4;++i)(void)bg_display_service();
        assert(bg_target_lighter()==4&&bg_target_reverb());                                   /* and is the first to return, in a heavy model too */
        blocks(80000);assert(bg_target_lighter()==0);
        cost=2u*262000u;blocks(3000);assert(bg_target_lighter()==5&&!(*cell(GPIOE+0x14u)&(1u<<11))); /* and it still plays */
        unsigned n=0;while(n<200){*cell(DMA2)=0xc00u;++n;if(bg_wind_service()<0)break;}
        assert(n>40&&n<80);                                 /* nothing left to put aside: now it stops and says so */
        cost=0;*cell(DMA2)=0;puts("Overload: puts things aside one by one, takes them back, stops only at the very end.");
    }
    /* A crystal that never starts. */
    used=0;dead_clock=1;*cell(GPIOD+0x10u)=(1u<<9)|(1u<<10);pixels=0;main_loop(1);
    show("no crystal");assert(pixels==1024&&says("ERROR 6",0,0,2)&&(*cell(GPIOE+0x14u)&(1u<<11)));
}
