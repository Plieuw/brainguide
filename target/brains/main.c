/* SPDX-License-Identifier: GPL-3.0-only
 * BrainGuide SINE-0 / GUIDE-0.41-96K BRAINS audio adapter.
 * Clock and I2S/DMA register sequence adapted from BRAINIAC tone_test,
 * Copyright (c) 2026 Nuno Zimas (MIT; see LICENSE-MIT and UPSTREAM.md).
 * Settings memory is only read. No USB or flash operations. */
#include <stdint.h>
#include "../../core/sine.h"
#ifdef BRAIN_WIND
#include "../../core/wind.h"
#include "../../ui/vector_display.h"
#include "../../ui/controls.h"
#include "../../ui/crash.h"
#include "../../ui/keep.h"
#include "../../ui/splash.h"
#include "../../ui/guests.h"
#include "../../dsp/fixed.h"
#else
#define BG_SELDOM
#endif

#ifdef HOST
extern volatile uint32_t *reg(uint32_t a);
extern void sim_set(uint32_t a, uint32_t v);
#define WR(a, v) sim_set((a), (v))
#define RD(a) (*reg(a))
#else
#define WR(a, v) (*(volatile uint32_t *)(a) = (v))
#define RD(a) (*(volatile uint32_t *)(a))
#endif

#define RCC 0x58024400u
#define SPI3 0x40003C00u
#define PWR 0x58024800u
#define DMA2 0x40020400u
#define GPIOA 0x58020000u
#define GPIOB 0x58020400u
#define GPIOC 0x58020800u
#define GPIOD 0x58020C00u
#define GPIOE 0x58021000u
#define BSRR 0x18u
#define HI(p, n) WR((p) + BSRR, 1u << (n))
#define LO(p, n) WR((p) + BSRR, 1u << ((n) + 16))
#ifdef BRAIN_WIND
#define HALF_FRAMES 64u
#define PARTS 2u           /* blocks at a time, so that a heavy one shares its time with a light one */
#define FRAMES (HALF_FRAMES * PARTS * 2u)
#else
#define FRAMES BG_DEFAULT_LOOP_FRAMES /* 11 exact cycles on both channels */
#endif
#ifdef BRAIN_WIND
/* Eurorack level: the engine's ceiling comes out at 27000 of 32767. If full scale
 * is the published 6.2 V maximum, that is about 5 V peak. BRAINIAC uses the
 * converter's full range as well. */
#define LEVEL 27000
#else
#define LEVEL 3000 /* Q15, about -20.8 dBFS; upstream proven tone-test level */
#endif
/* The loop is deliberately static: phase must close and NDTR must fit. */
#if !defined(BRAIN_WIND) && ((BG_DEFAULT_FREQUENCY_MILLIHZ * UINT64_C(1) * FRAMES) % (BG_DEFAULT_SAMPLE_RATE_HZ * UINT64_C(1000)))
#error "Phase stereo DMA buffer must contain complete cycles"
#endif
#if FRAMES * 2u > 65535u
#error "DMA transfer count exceeds NDTR"
#endif

#ifndef HOST
/* GCC may emit calls to these even with -ffreestanding -fno-builtin (e.g. for
 * zeroed local arrays). There is no libc in this image, so provide them. */
typedef uint32_t __attribute__((__may_alias__)) bg_fill_word;
void *memset(void *to, int value, __SIZE_TYPE__ n);
void *memcpy(void *restrict to, const void *restrict from, __SIZE_TYPE__ n);
__attribute__((used,optimize("no-unroll-loops","no-peel-loops"))) void *memset(void *to, int value, __SIZE_TYPE__ n)
{
    unsigned char *d = to;
    while (n && ((uint32_t)d & 3u)) {*d++ = (unsigned char)value; --n;}
    bg_fill_word *w = (bg_fill_word *)(void *)d;
    const uint32_t v = (uint32_t)(value & 255) * 0x01010101u;
    for (; n >= 4u; n -= 4u) *w++ = v;
    d = (unsigned char *)w;
    while (n--) *d++ = (unsigned char)value;
    return to;
}
__attribute__((used,optimize("no-unroll-loops","no-peel-loops"))) void *memcpy(void *restrict to, const void *restrict from, __SIZE_TYPE__ n)
{
    unsigned char *d = to;
    const unsigned char *s = from;
    while (n--) *d++ = *s++;
    return to;
}
#endif

#ifdef HOST
uint32_t bg_dma[FRAMES * 2u];
#define BUFADDR 0x24001000u
static void clean_region(uint32_t *p, uint32_t words) {(void)p;(void)words;}
#else
/* DMA cannot reach the fast data memory, see link_wind.ld. */
static uint32_t bg_dma[FRAMES * 2u] __attribute__((aligned(32),section(".bss.axi.dma")));
#define BUFADDR ((uint32_t)bg_dma)
static void clean_region(uint32_t *p, uint32_t words)
{
    __asm__ volatile("dsb" ::: "memory");
    const uint32_t base=(uint32_t)p;
    for (uint32_t a = base; a < base + words * 4u; a += 32u)
        WR(0xE000EF68u, a);
    __asm__ volatile("dsb" ::: "memory");
}
#endif

static void pin(uint32_t port, uint32_t n, uint32_t mode)
{
    WR(port + 0x04, RD(port + 0x04) & ~(1u << n));
    WR(port + 0x0C, (RD(port + 0x0C) & ~(3u << (2u * n))) |
                    ((mode ? 0u : 1u) << (2u * n)));
    WR(port + 0x00, (RD(port + 0x00) & ~(3u << (2u * n))) | (mode << (2u * n)));
}
static int until(uint32_t a, uint32_t mask, uint32_t want)
{
    for (uint32_t n = 0; n < 2000000u; ++n)
        if ((RD(a) & mask) == want) return 1;
    return 0;
}
#ifdef BRAIN_WIND
static unsigned clock_step;              /* which wait gave up, for the error screen */
#define NO_CLOCK(n) (clock_step=(n),0)
#else
#define NO_CLOCK(n) 0
#endif
static BG_SELDOM int clocks(void)
{
    WR(RCC, RD(RCC) | 1u);
    if (!until(RCC, 1u << 2, 1u << 2)) return NO_CLOCK(1);
    WR(RCC + 0x10, RD(RCC + 0x10) & ~7u);
    if (!until(RCC + 0x10, 7u << 3, 0)) return NO_CLOCK(2);
    WR(RCC, RD(RCC) & ~(3u << 3));
    WR(RCC + 0x18, 0); WR(RCC + 0x1C, 0); WR(RCC + 0x20, 0);
    WR(RCC, RD(RCC) & ~((1u << 24) | (1u << 26) | (1u << 28)));
    if (!until(RCC, (1u << 25) | (1u << 27) | (1u << 29), 0)) return NO_CLOCK(3);
#ifdef BRAIN_WIND
    /* Voltage scale 1 before 400 MHz, as BRAINIAC's released firmware does.
     * SINE keeps the 64 MHz sequence of the upstream tone test. */
    WR(PWR + 0x0C, RD(PWR + 0x0C) & ~4u);
    WR(PWR + 0x18, RD(PWR + 0x18) | (3u << 14));
    if (!until(PWR + 0x18, 1u << 13, 1u << 13)) return NO_CLOCK(4);
#endif
    WR(RCC, RD(RCC) | (1u << 16));
    if (!until(RCC, 1u << 17, 1u << 17)) return NO_CLOCK(5);
    WR(RCC + 0x28, (RD(RCC + 0x28) & ~(3u | (0x3Fu << 12))) | 2u | (7u << 12));
    WR(RCC + 0x2C, (RD(RCC + 0x2C) & ~(0xFu << 4)) | (1u << 19));
#ifdef BRAIN_WIND
    /* PLL1: 8 MHz / 4 x 400 / 2 = 400 MHz, P output only. */
    WR(RCC + 0x28, (RD(RCC + 0x28) & ~(0x3Fu << 4)) | (4u << 4));
    WR(RCC + 0x2C, (RD(RCC + 0x2C) & ~0xFu) | (1u << 2) | (1u << 16));
    WR(RCC + 0x30, 399u | (1u << 9) | (1u << 16) | (1u << 24));
    WR(RCC, RD(RCC) | (1u << 24));
    if (!until(RCC, 1u << 25, 1u << 25)) return NO_CLOCK(6);
#endif
    WR(RCC + 0x38, 300u | (1u << 9) | (1u << 16) | (1u << 24));
    WR(RCC, RD(RCC) | (1u << 26));
    if (!until(RCC, 1u << 27, 1u << 27)) return NO_CLOCK(7);
    WR(RCC + 0x50, (RD(RCC + 0x50) & ~(7u << 12)) | (1u << 12));
#ifdef BRAIN_WIND
    /* Dividers first (buses 200 MHz, peripherals 100 MHz), then switch. */
    WR(RCC + 0x18, 0x48u); WR(RCC + 0x1C, 0x440u); WR(RCC + 0x20, 0x40u);
    (void)RD(RCC + 0x20);
    WR(RCC + 0x10, (RD(RCC + 0x10) & ~7u) | 3u);
    if (!until(RCC + 0x10, 7u << 3, 3u << 3)) return NO_CLOCK(8);
#endif
    return 1;
}
static void af6(uint32_t port, uint32_t n)
{
    uint32_t r = port + (n < 8u ? 0x20u : 0x24u), s = 4u * (n & 7u);
    WR(r, (RD(r) & ~(15u << s)) | (6u << s));
    pin(port, n, 2u);
}

/* Both halves of a 32-bit I2S word carry the same signed 16-bit value.
 * The upstream tone test verified this slot mode on the physical module. */
static uint32_t slot(int16_t sample)
{
    uint32_t bits = (uint16_t)sample;
    return (bits << 16) | bits;
}
#ifdef BRAIN_WIND
/* Public BRAINIAC panel evidence: PD10/PD9 active-low buttons; PE4/PE6/PE12
 * latch/data/clock of the 10 model indicators. */
static bg_wind wind;
/* Written by the audio interrupt, read by the display in the foreground. */
static volatile uint32_t halves;
static volatile uint16_t loudest;
static bg_controls controls;
#ifdef HOST
static bg_space space;
#else
static bg_space space __attribute__((section(".bss.axi.space")));
#endif
/* Cycles of the last and the busiest recent block, of 266722 available. */
static volatile uint32_t busy;
static volatile unsigned eased;          /* 1: reverb off, 2: and said so */
#define BLOCK_CYCLES 266722u
#define BUILD "0.19"                     /* also in build.sh and release.json */
static volatile int converters;          /* 0: knobs stay at noon */
static unsigned pending,stable_keys,key_count,key_candidate;
static volatile int wind_fault;          /* the error code once the sound has stopped */
static unsigned late;
static unsigned lighter;                 /* how much was put aside to be in time, 0 to 5 */
static volatile unsigned plain;          /* the picture leaves out what it can do without */
static uint32_t lighter_at,patience=3000;
static unsigned heavy;                   /* how often lately a block came close to the limit */
static volatile uint32_t turns;          /* of the foreground, for the monitor */
static volatile unsigned rinse,crash_test;
static uint32_t film;                    /* milliseconds into the opening film; zero once it is over */
static unsigned chord_latched;
static void short_wait(void){for(volatile unsigned i=0;i<40u;++i){}}
uint32_t bg_model_indicator_word(unsigned model){
    if(model>=BG_ALL_MODELS)return UINT32_C(0xf00000);
    /* Two bits per light: one colour, the other, and both for the third bank. */
    return ((model/BG_WIND_MODELS+1u)<<((model%BG_WIND_MODELS)*2u))|UINT32_C(0xf00000);
}
static void indicator(unsigned model){
    const uint32_t bits=bg_model_indicator_word(model);
    LO(GPIOE,4);
    for(unsigned i=24;i>0;--i){
        if(bits&(UINT32_C(1)<<(i-1u))) HI(GPIOE,6); else LO(GPIOE,6);
        short_wait();HI(GPIOE,12);short_wait();LO(GPIOE,12);
    }
    HI(GPIOE,4);
}
static unsigned read_keys(void){
    const uint32_t r=RD(GPIOD+0x10u);
    return ((r&(1u<<10))?0u:1u)|((r&(1u<<9))?0u:2u);
}
static void rest(unsigned ms);
static void panel(void){
    WR(RCC+0xE0,RD(RCC+0xE0)|(1u<<3)|(1u<<4));
    HI(GPIOE,4);LO(GPIOE,6);LO(GPIOE,12);
    pin(GPIOE,4,1);pin(GPIOE,6,1);pin(GPIOE,12,1);
    pin(GPIOD,10,0);pin(GPIOD,9,0);
    /* The pull-ups need some milliseconds, and until then both read as pressed. That
     * passed for a button held at power on, which starts at the first model. */
    unsigned free_=0;
    for(unsigned i=0;i<60u&&free_<5u;++i){rest(1);free_=read_keys()?0u:free_+1u;}
    stable_keys=key_candidate=free_<5u?read_keys():0u;key_count=24;chord_latched=stable_keys!=0u; /* held at power on: letting go does nothing */
    indicator(wind.model);
}
/* A short press acts when it is let go. Held, MODEL turns the knobs into the
 * reverb's; held for half a second, BANK shows the processor load. */
static unsigned held_for;
static volatile unsigned show_load;
static void keys(void){
    const unsigned k=read_keys();
    if(held_for<60000u)++held_for;
    if(stable_keys==1u&&!chord_latched&&held_for>750u)show_load=1;
    if(stable_keys==3u&&k==3u&&held_for>15000u)crash_test=1; /* both for ten seconds: try the error screen */
    if(k!=key_candidate){key_candidate=k;key_count=0;return;}
    if(key_count<24u){++key_count;return;}
    if(k==stable_keys)return;
    const unsigned was=stable_keys;
    stable_keys=k;
    if(k==0u){
        const int used=bg_controls_shift(&controls,0);
        if(!chord_latched&&held_for<=750u&&!used){
            /* BANK keeps the ten-position slot; MODEL steps within the bank. */
            if(was==1u)bg_controls_bank(&controls);
            else if(was==2u)bg_controls_model(&controls);
        }
        chord_latched=0;show_load=0;return;
    }
    held_for=0;
    if(chord_latched)return;
    if(k==3u){chord_latched=1;show_load=0;(void)bg_controls_shift(&controls,0);bg_controls_strike(&controls);return;}
    if(k==2u)(void)bg_controls_shift(&controls,1);
}
/* ---------------------------------------------------- knobs and jacks ---
 * Pins, channels, converter set-up and the jack selector are from BRAINIAC
 * (docs/wiring.md, firmware/brains/main.c; MIT). */
#define ADC1 0x40022000u
#define ADC2 0x40022100u
#define ADC3 0x58026000u
#define I2C1 0x40005400u
static uint16_t reading[BG_INPUTS];
static unsigned jacks,jack_turn;
static const uint8_t slow_channel[13]={14,10,16,11,15,17,4,3,8,7,9,5,18}; /* BG_IN_FREQ .. BG_IN_MODEL_CV */
/* Sets a converter to work on a channel, summing 2^deep readings into one. */
static void launch(uint32_t adc,unsigned channel,unsigned deep){
    WR(adc+0x10u,deep?((1u<<deep)-1u)<<16|deep<<5|1u:0u);
    WR(adc+0x30u,channel<<6);WR(adc+0x08u,RD(adc+0x08u)|4u);
}
/* What it found; what was there stays if it never answers. */
static void collect(uint32_t adc,uint16_t *to){
    for(unsigned n=0;n<4000u;++n)if(RD(adc)&4u){*to=(uint16_t)RD(adc+0x40u);return;}
}
static void jack_select(unsigned k){       /* selector inputs 3 to 7 */
    HI(GPIOD,3);
    for(unsigned b=0;b<3u;++b){if(((k+3u)>>b)&1u)HI(GPIOD,b);else LO(GPIOD,b);}
    LO(GPIOD,3);
}
static void jack_read(void){
    static uint16_t found;
    collect(ADC3,&found);
    if(found>0xE000u)jacks|=1u<<jack_turn;else jacks&=~(1u<<jack_turn);
    jack_turn=(jack_turn+1u)%5u;jack_select(jack_turn);
}
/* The knobs are read between the blocks, while nobody waits: one of six and
 * HARMONICS are left at work here, 64 readings each in some 80 us, and picked up
 * by the next block. The voltages are read at the block itself, the three
 * converters side by side. */
#define DEEP 6u
static unsigned knob_turn;
static void knobs_ahead(void){launch(ADC1,slow_channel[knob_turn],DEEP);launch(ADC3,0,DEEP);}
static BG_SELDOM void knobs_first(void){
    for(knob_turn=0;knob_turn<6u;++knob_turn){launch(ADC1,slow_channel[knob_turn],DEEP);collect(ADC1,&reading[knob_turn]);}
    knob_turn=0;launch(ADC3,0,DEEP);collect(ADC3,&reading[BG_IN_HARMONICS]);
    knobs_ahead();
}
static void read_inputs(void){             /* about 12 us */
    collect(ADC1,&reading[knob_turn]);collect(ADC3,&reading[BG_IN_HARMONICS]);
    knob_turn=(knob_turn+1u)%6u;
    launch(ADC2,19,2);launch(ADC3,1,0);
    for(unsigned i=6;i<13u;++i){launch(ADC1,slow_channel[i],0);collect(ADC1,&reading[i]);}
    collect(ADC2,&reading[BG_IN_VOCT]);
    jack_read();                           /* one jack per block, settled since the last */
    knobs_ahead();
}
static int16_t scale(int32_t v){
    int32_t x=v*LEVEL/16383;
    if(x>LEVEL)x=LEVEL;
    if(x<-LEVEL)x=-LEVEL;
    return (int16_t)x;
}
static void wind_half(uint32_t *to){
    if(converters)read_inputs();
    pending=bg_controls_update(&controls,&wind,reading,jacks);
    wind.leaving=pending!=wind.model; /* only the instrument goes: the reverb rings on */
    if(wind.leaving&&wind.hush==32768u){
        bg_wind_select(&wind,pending);
        bg_controls_selected(&controls,&wind);
        wind.leaving=0;wind.hush=0;  /* the new model starts from silence, and at once */
        if(eased)rinse=1;  /* and may have everything back */
        lighter=0;wind.thrift=0;patience=3000;late=0;heavy=0;
        indicator(wind.model);
    }
    bg_frame made[HALF_FRAMES];bg_wind_run(&wind,made,HALF_FRAMES); /* at the converter's own rate */
    for(unsigned n=0;n<HALF_FRAMES;++n){
        const bg_frame f=made[n];
        const int32_t size=f.out1<0?-f.out1:f.out1;
        if(size>loudest)loudest=(uint16_t)size;
        to[2u*n]=slot(scale(f.out1));to[2u*n+1u]=slot(scale(f.out2));
    }
    clean_region(to,HALF_FRAMES*2u);
}
static BG_SELDOM int fill(void){
    if(!bg_wind_init(&wind,BG_WIND_RATE))return 0;
    bg_space_init(&space);wind.space=&space;busy=0;eased=0;held_for=0;show_load=0;
    WR(0xE000EDFCu,RD(0xE000EDFCu)|(1u<<24));WR(0xE0001FB0u,0xC5ACCE55u);WR(0xE0001000u,RD(0xE0001000u)|1u); /* cycle counter */
    pending=0;wind_fault=0;late=0;heavy=0;lighter=0;patience=3000;turns=0;rinse=0;crash_test=0;film=1;converters=0;jacks=0;jack_turn=0;
    /* Until the converters run: all knobs at noon, nothing patched, C3. */
    bg_controls_init(&controls);
    for(unsigned i=0;i<BG_INPUTS;++i)reading[i]=32768u;
    reading[BG_IN_VOCT]=46810u;
    panel();for(unsigned i=0;i<2u*PARTS;++i)wind_half(bg_dma+i*HALF_FRAMES*2u);
    return 1;
}
unsigned bg_wind_selected(void){return wind.model;}
#ifdef HOST
int32_t bg_target_knob(unsigned k){return bg_wind_knob_value(&wind,k);}
unsigned bg_target_lighter(void){return lighter;}
int32_t bg_target_space(unsigned i){return controls.space[i];}
int bg_target_reverb(void){return wind.space!=0;}
int bg_target_calibrated(void){return controls.calibrated&&converters;}
#endif
/* 128 x 64 OLED on PB12 CS, PB13 clock, PB14 data/command, PB15 data, PD8
 * reset. Wiring, start-up bytes and the two-column offset are from BRAINIAC. */
static bg_ui ui;
/* What runs once or waits for a wire may be small instead of fast. */
#pragma GCC push_options
#pragma GCC optimize("Os","no-unroll-loops","no-peel-loops")
static void oled(unsigned data,uint8_t byte){
    if(data)HI(GPIOB,14);else LO(GPIOB,14);
    LO(GPIOB,12);
    for(unsigned i=8;i>0;--i){
        if((byte>>(i-1u))&1u)HI(GPIOB,15);else LO(GPIOB,15);
        short_wait();HI(GPIOB,13);short_wait();LO(GPIOB,13);
    }
    HI(GPIOB,12);
}
static void rest(unsigned ms){
    for(unsigned i=0;i<ms;++i){
        for(unsigned k=0;k<1600u;++k)short_wait();
        WR(0x58004800u,0xAAAAu);           /* the watchdog, if the loader left one on */
    }
}
static void analog(uint32_t port,uint32_t n){pin(port,n,3);WR(port+0x0Cu,RD(port+0x0Cu)&~(3u<<(2u*n)));}
static int converter_on(uint32_t adc,uint32_t channels){
    WR(adc+0x08u,0);WR(adc+0x08u,1u<<28);rest(1);                 /* wake, regulator */
    WR(adc+0x08u,(1u<<28)|(3u<<8)|(1u<<16));
    WR(adc+0x08u,RD(adc+0x08u)|(1u<<31));
    if(!until(adc+0x08u,1u<<31,0))return 0;                        /* self-calibration */
    WR(adc,1u);WR(adc+0x08u,RD(adc+0x08u)|1u);
    if(!until(adc,1u,1u))return 0;
    WR(adc+0x1Cu,channels);WR(adc+0x0Cu,1u<<12);WR(adc+0x10u,0);
    WR(adc+0x14u,0x24924924u);WR(adc+0x18u,0x24924924u);           /* 32.5 clocks to settle */
    return 1;
}
static BG_SELDOM int inputs_start(void){
    uint32_t channels=0;
    WR(RCC+0x4Cu,RD(RCC+0x4Cu)&~(3u<<28));                         /* "per" clock: internal 64 MHz */
    WR(RCC+0x58u,(RD(RCC+0x58u)&~(3u<<16))|(2u<<16));              /* .. for the converters */
    WR(RCC+0xE0u,RD(RCC+0xE0u)|0x1Fu|(1u<<24));
    WR(RCC+0xD8u,RD(RCC+0xD8u)|(1u<<5));
    WR(RCC+0xF4u,RD(RCC+0xF4u)|(1u<<1));(void)RD(RCC+0xF4u);
    for(unsigned i=0;i<8u;++i)analog(GPIOA,i);
    analog(GPIOC,0);analog(GPIOC,1);analog(GPIOC,4);analog(GPIOC,5);analog(GPIOB,0);analog(GPIOB,1);
    for(unsigned i=0;i<4u;++i)pin(GPIOD,i,1);
    WR(0x58000404u,RD(0x58000404u)|(3u<<26));                      /* PC2_C, PC3_C straight to ADC3 */
    WR(RCC+0x80u,RD(RCC+0x80u)|(1u<<5));WR(RCC+0x80u,RD(RCC+0x80u)&~(1u<<5));
    WR(RCC+0x88u,RD(RCC+0x88u)|(1u<<24));WR(RCC+0x88u,RD(RCC+0x88u)&~(1u<<24));
    WR(0x40022308u,1u<<18);WR(0x58026308u,1u<<18);                 /* 64 MHz / 2 */
    for(unsigned i=0;i<13u;++i)channels|=1u<<slow_channel[i];
    if(!converter_on(ADC1,channels)||!converter_on(ADC2,1u<<19)||!converter_on(ADC3,3u))return 0;
    jack_select(0);
    for(unsigned i=0;i<5u;++i){rest(1);launch(ADC3,1,0);jack_read();}
    knobs_first();
    return 1;
}
static void settings_start(void){WR(I2C1,0);WR(I2C1+0x10u,0x009034B6u);WR(I2C1,1u);}
/* The settings memory. Reading sends an address and nothing else. */
static int settings_read(uint32_t at,uint8_t *to,uint32_t n){
    WR(I2C1+0x1Cu,0x3F38u);
    WR(I2C1+0x04u,0xA0u|(2u<<16)|(1u<<13));
    for(unsigned i=0;i<2u;++i){
        if(!until(I2C1+0x18u,2u,2u))return 0;
        WR(I2C1+0x28u,i?at&255u:at>>8);
    }
    if(!until(I2C1+0x18u,1u<<6,1u<<6))return 0;
    WR(I2C1+0x04u,0xA0u|(1u<<10)|(n<<16)|(1u<<13)|(1u<<25));
    for(uint32_t i=0;i<n;++i){
        if(!until(I2C1+0x18u,4u,4u))return 0;
        to[i]=(uint8_t)RD(I2C1+0x24u);
    }
    return until(I2C1+0x18u,1u<<5,1u<<5);
}
/* The only place that writes. It holds the module's calibration too, so anything
 * outside BrainGuide's own last 256 bytes is refused here, whoever asks. */
static int settings_write(uint32_t at,const uint8_t piece[BG_KEEP_PIECE]){
    uint8_t back[BG_KEEP_PIECE];
    if(at<BG_KEEP_AT||at>=BG_KEEP_AT+BG_KEEP_BYTES||at%BG_KEEP_PIECE)return 0;
    WR(I2C1+0x1Cu,0x3F38u);
    WR(I2C1+0x04u,0xA0u|((2u+BG_KEEP_PIECE)<<16)|(1u<<13)|(1u<<25));
    for(uint32_t i=0;i<2u+BG_KEEP_PIECE;++i){
        if(!until(I2C1+0x18u,2u,2u))return 0;
        WR(I2C1+0x28u,i==0u?at>>8:i==1u?at&255u:piece[i-2u]);
    }
    if(!until(I2C1+0x18u,1u<<5,1u<<5))return 0;
    rest(20);                              /* it needs five to ten milliseconds to write */
    if(!settings_read(at,back,BG_KEEP_PIECE))return 0;
    for(unsigned i=0;i<BG_KEEP_PIECE;++i)if(back[i]!=piece[i])return 0;
    return 1;
}
static bg_keep keep;
static uint8_t own_calibration[BG_CAL_BYTES];
static int unreadable;
static unsigned misses;                    /* writes in a row that did not take */
static unsigned spares;                    /* pieces of the spare calibration still to be written */
/* Picks up where it was switched off, unless a button is held at power on. */
static void remember(int measured,int resume){
    static uint8_t all[BG_KEEP_BYTES];     /* the stack is small here */
    for(unsigned i=0;i<BG_KEEP_BYTES;++i)all[i]=0; /* neither blank nor ours: not to be used */
    bg_keep_open(&keep,all);spares=0;
    misses=0;unreadable=1;
    for(unsigned i=0;i<BG_KEEP_BYTES;i+=BG_KEEP_PIECE)for(unsigned n=0;!settings_read(BG_KEEP_AT+i,all+i,BG_KEEP_PIECE);){
        if(++n==3u)return;
        settings_start();
    }
    unreadable=0;
    bg_keep_open(&keep,all);
    if(measured){
        int same=keep.spare;
        for(unsigned i=0;i<BG_CAL_BYTES;++i)same&=keep.calibration[i]==own_calibration[i];
        spares=same?0u:BG_KEEP_SPARES;
    }
    if(keep.known&&resume)bg_controls_resume(&controls,keep.last.model,keep.last.space);
}
static void missed_one(void){              /* again in a while, on a fresh bus; five times is enough */
    settings_start();
    if(++misses>=5u){keep.usable=0;bg_ui_notice(&ui,"NO SAVE 3");}
}
/* One piece at a time, from the foreground. The spare calibration goes first; the
 * state follows once it has been the same for a second and a half. */
static void keep_up(void){
    static bg_kept seen;static uint32_t since;static unsigned told;
    uint8_t piece[BG_KEEP_PIECE];
    bg_kept now;now.model=controls.anchor;for(unsigned i=0;i<BG_ROOM;++i)now.space[i]=controls.space[i];
    if(!bg_keep_same(&now,&seen)||halves<since){if(halves<since)told=0;seen=now;since=halves;return;}
    if(!keep.usable||wind_fault||controls.shift||halves-since<2250u)return;
    if(spares){
        const unsigned n=BG_KEEP_SPARES-spares;
        bg_keep_spare(piece,own_calibration,n);
        if(settings_write(BG_KEEP_AT+(BG_KEEP_SPARE+n)*BG_KEEP_PIECE,piece)){--spares;misses=0;}else{since=halves;missed_one();}
    }else if(!keep.known||!bg_keep_same(&now,&keep.last)){
        bg_keep_state(&keep,piece,&now);
        if(settings_write(BG_KEEP_AT+keep.next*BG_KEEP_PIECE,piece)){
            bg_keep_stored(&keep,&now);misses=0;
            if(!told){told=1;bg_ui_notice(&ui,"SAVED");} /* once, so that it is known to work */
        }else{since=halves;missed_one();}
    }
}
static int calibration(void){
    uint8_t mark=0,*const raw=own_calibration;
    WR(RCC+0x54u,RD(RCC+0x54u)&~(3u<<12));WR(RCC+0xE8u,RD(RCC+0xE8u)|(1u<<21));(void)RD(RCC+0xE8u);
    WR(GPIOB+0x20u,(RD(GPIOB+0x20u)&0x00FFFFFFu)|0x44000000u);     /* PB6, PB7: I2C1, open drain */
    WR(GPIOB+0x04u,RD(GPIOB+0x04u)|(3u<<6));WR(GPIOB+0x0Cu,RD(GPIOB+0x0Cu)&~(15u<<12));
    WR(GPIOB,(RD(GPIOB)&~(15u<<12))|(10u<<12));
    WR(RCC+0x90u,RD(RCC+0x90u)|(1u<<21));WR(RCC+0x90u,RD(RCC+0x90u)&~(1u<<21));
    settings_start();
    return settings_read(0x90u,&mark,1u)&&mark==0xBBu&&settings_read(0x40u,raw,BG_CAL_BYTES)&&
        bg_controls_calibrate(&controls,raw);
}
static void oled_wake(void){
    static const uint8_t start[]={0xAE,0x00,0x10,0x40,0x81,0x80,0xA1,0xC8,0xA6,0xA8,0x3F,0xD3,0x01,0xD5,
        0x80,0xD9,0xF1,0xDA,0x12,0xDB,0x40,0x20,0x10,0x8D,0x14,0xA4,0xA6,0xAF};
    WR(RCC+0xE0,RD(RCC+0xE0)|(1u<<1)|(1u<<3));(void)RD(RCC+0xE0);
    HI(GPIOB,12);LO(GPIOB,13);HI(GPIOD,8);
    pin(GPIOB,12,1);pin(GPIOB,13,1);pin(GPIOB,14,1);pin(GPIOB,15,1);pin(GPIOD,8,1);
    rest(2);LO(GPIOD,8);rest(10);HI(GPIOD,8);rest(10);
    for(unsigned i=0;i<sizeof start;++i)oled(0,start[i]);
}
static void oled_start(void){oled_wake();bg_ui_init(&ui);}
static void oled_send(void){
    for(unsigned page=0;page<8u;++page){
        oled(0,(uint8_t)(0xB0u+page));oled(0,0x10);oled(0,0x02);
        for(unsigned x=0;x<128u;++x)oled(1,ui.frame[page*128u+x]);
    }
}
/* The film plays while the module already sounds. A button or a turned knob ends
 * it, and so does whatever the display has to say. */
static int opening(uint32_t ms){
    static int16_t from[7];static unsigned held;
    if(film<=1u)held=1u;                    /* whoever installs holds the buttons while it starts */
    if(!stable_keys)held=0;
    if(film<1500u)for(unsigned i=0;i<7u;++i)from[i]=controls.dial[i]; /* the knobs settle first */
    int touched=stable_keys!=0u&&!held;     /* only a hand ends it, never a busy start */
    for(unsigned i=0;i<7u;++i){const int32_t d=controls.dial[i]-from[i];if(d>6000||d<-6000)touched=1;}
    film+=ms>250u?250u:ms;                  /* a slow start does not skip any of it */
    if(touched||!bg_splash_draw(ui.frame,film)){film=0;return 0;}
    oled_send();
    return 1;
}
/* The error screen, from whatever state the program is in. frame: what the
 * processor put on the stack, or zero. Stays until the power goes. */
#ifndef HOST
uint8_t bg_crash_stack[2048] __attribute__((aligned(8),section(".bss.axi.crash")));
#endif
static void crash(unsigned code,const uint32_t *frame,unsigned detail){
#ifndef HOST
    __asm__ volatile("cpsid i" ::: "memory");
#endif
    WR(0xE000E010u,0);                     /* the monitor has done its work */
    HI(GPIOE,11);WR(DMA2+0x28u,RD(DMA2+0x28u)&~1u);
    static bg_crash c;                     /* the stack is small here */
    c.code=(uint8_t)code;c.detail=(uint16_t)detail;c.build=BUILD;
    c.pc=c.lr=0;if(frame){c.lr=frame[5];c.pc=frame[6];}
    c.cfsr=RD(0xE000ED28u);c.hfsr=RD(0xE000ED2Cu);
    c.address=c.cfsr&0x8000u?RD(0xE000ED38u):c.cfsr&0x80u?RD(0xE000ED34u):0u;
    c.model=(uint8_t)wind.model;c.seconds=halves/1500u;
    const uint32_t percent=busy/(BLOCK_CYCLES/100u);
    c.load=(uint8_t)(percent>255u?255u:percent);
    for(unsigned i=0;i<7u;++i)c.dial[i]=(uint8_t)((controls.dial[i]+32768)>>8);
    bg_crash_draw(ui.frame,&c);
    oled_wake();oled_send();
#ifndef HOST
    for(;;)WR(0x58004800u,0xAAAAu);        /* or a watchdog would wipe it */
#endif
}
#ifndef HOST
void bg_fault(uint32_t sp,uint32_t exception);
__attribute__((used)) void bg_fault(uint32_t sp,uint32_t exception){
    const int sane=!(sp&3u)&&sp>=0x20000000u&&sp<=0x20020000u-32u;
    crash(crash_test?BG_CRASH_TEST:exception<=6u?BG_CRASH_CPU:BG_CRASH_IRQ,sane?(const uint32_t *)sp:0,exception);
}
#endif
/* SysTick, 25 times a second and above the audio: is the sound still being made,
 * and does the foreground still come round? The stacked address says where not. */
void bg_monitor(const uint32_t *frame);
#ifndef HOST
__attribute__((used))
#endif
void bg_monitor(const uint32_t *frame){
    static uint32_t blocks,rounds;
    static unsigned quiet,frozen;
    quiet=halves!=blocks||wind_fault?0u:quiet+1u;blocks=halves;
    frozen=turns!=rounds?0u:frozen+1u;rounds=turns;
    if(quiet>=8u){quiet=0;crash(BG_CRASH_SOUND,frame,0);}           /* a third of a second */
    else if(frozen>=50u){frozen=0;crash(BG_CRASH_SCREEN,frame,0);}  /* two seconds */
}
/* Foreground only: at most about 30 frames a second. The audio interrupt cuts
 * in at any point, so drawing never costs an audio deadline. */
int bg_display_service(void){
    static uint32_t before;
    const uint32_t passed=halves-before;
    ++turns;
    static int told;
    if(!wind_fault)told=0;
    else{if(told)return 0;told=1;crash((unsigned)wind_fault,0,0);return 1;}
    if(crash_test){
#ifdef HOST
        crash_test=0;crash(BG_CRASH_TEST,0,0);return 1;
#else
        __asm__ volatile("udf #0");         /* a real fault, so that all of the way is tried */
#endif
    }
    if(rinse){                              /* a model later the reverb gets another chance, empty */
        rinse=0;wind.space=0;bg_space_init(&space);eased=0;wind.space=&space;
    }
    /* Whatever is drawn pushes the sound out of the cache, so the picture gives way
     * long before the sound does: no guest or small one, and fewer frames. The greys
     * stay: they are more work here, but push no more out than the lines do. */
    static uint32_t since;
    if(busy>BLOCK_CYCLES/100u*88u||lighter){plain=1;since=halves;}
    else if(plain&&halves-since>4500u)plain=0;                      /* three easy seconds */
    if(passed<(film?50u:lighter?150u:plain?75u:50u))return 0;        /* 2/3 ms each; the film goes on */
    before+=passed;
    keep_up();
    if(film&&opening(passed*2u/3u))return 1;
    bg_ui_input in;
    for(unsigned i=0;i<7u;++i)in.dial[i]=controls.dial[i];
    for(unsigned i=0;i<BG_KNOBS;++i)in.knob[i]=(int16_t)bg_wind_knob_alive(&wind,i);
    in.effort=wind.effort;in.shift=controls.shift;in.surface=0;in.plain=(uint8_t)plain;in.gill=(int16_t)bg_wind_gill(&wind);
    for(unsigned i=0;i<5u;++i)in.space[i]=controls.space[i];
    for(unsigned i=0;i<5u;++i)in.ring[i]=(uint16_t)bg_wind_string(&wind,i);
    in.gliss=(uint8_t)bg_controls_gliss(wind.model);in.beat=controls.hold>1u;
    static int8_t surface[81];
    if(wind.model>=BG_MODEL_COUNT){bg_solid_shape(&wind.solid,surface);in.surface=surface;}
    static char load[]="CPU 00";
    if(show_load){
        const uint32_t percent=busy/(BLOCK_CYCLES/100u);
        load[4]=(char)('0'+(percent>99u?9u:percent/10u));load[5]=(char)('0'+(percent>99u?9u:percent%10u));
        bg_ui_notice(&ui,load);
    }else if(eased==1u){eased=2;bg_ui_notice(&ui,"REVERB OFF");}
    in.energy=loudest;loudest=0;in.model=wind.model;in.notes=(uint8_t)bg_wind_notes(&wind);
    bg_ui_begin(&ui,&in,passed*2u/3u);
    if(!in.shift&&!plain)bg_guests_draw(ui.frame,in.model,ui.time,0);
    while(bg_ui_raster(&ui,32u)){}
    if(!in.shift&&!plain){                  /* a visitor now and then, but never on top of a word */
        static uint8_t words[256];
        for(unsigned i=0;i<256u;++i)words[i]=ui.frame[768u+i];
        bg_guests_draw(ui.frame,in.model,ui.time,(uint8_t *)ui.line); /* those lines are drawn by now */
        if(ui.label_ms)for(unsigned i=0;i<256u;++i)ui.frame[768u+i]=words[i];
    }
    bg_ui_sign(&ui);
    oled_send();
    return 1;
}
#pragma GCC pop_options
static int stop_audio(int code){
    HI(GPIOE,11);WR(DMA2+0x28u,RD(DMA2+0x28u)&~1u);
    wind_fault=code;return -1;
}
/* Too much to do: something goes, one thing at a time, what is missed least first.
 * Most of the picture, old notes, the feedback points and the partner, the network,
 * and only then the reverb. */
enum {ALL_PUT_ASIDE=5};
static uint8_t thrift(void){return (uint8_t)(lighter<2u?0u:lighter>4u?3u:lighter-1u);}
static void lighten(uint32_t apart){
    if(lighter>=ALL_PUT_ASIDE||(lighter&&halves-lighter_at<apart))return;
    ++lighter;lighter_at=halves;busy=0;late=0;heavy=0;
    if(lighter==ALL_PUT_ASIDE&&!eased){eased=1;wind.space=0;}
    wind.thrift=thrift();
}
/* When it has been easy for a while it comes back, last one first. Each time it
 * goes wrong again the wait is twice as long. The heavy models take up to 93 of
 * themselves: a lower limit than that would keep their reverb away for good. */
static void fuller(void){
    if(!lighter||halves-lighter_at<patience||busy>BLOCK_CYCLES/100u*94u)return;
    if(lighter==ALL_PUT_ASIDE&&eased)rinse=1;
    --lighter;lighter_at=halves;wind.thrift=thrift();
    if(patience<24000u)patience*=2u;
}
/* A missed deadline is a click. Only when there is nothing left to put aside and
 * most blocks still come late, for about a tenth of a second, does the sound stop. */
static int missed(void){
    lighten(96u);
    late+=8u;
    return lighter>=ALL_PUT_ASIDE&&late>=480u?stop_audio(BG_CRASH_HEAVY):1;
}
int bg_wind_service(void){
    const uint32_t flags=RD(DMA2)&0xfc0u;
    if(wind_fault){WR(DMA2+0x08u,flags);return -1;} /* stopping sets a flag too; left alone it would call for ever */
    if(!flags)return 0;
    WR(DMA2+0x08u,flags);
    halves+=PARTS;
    WR(0x58004800u,0xAAAAu);
    /* A transfer error stops the stream by itself. The FIFO flag (0x40) may come
     * up in direct mode without anything being wrong, so it is only cleared. */
    if(flags&0x300u)return stop_audio(BG_CRASH_DMA);
    /* Both halves pending: which one plays is unknown, so leave both alone. */
    if((flags&0xc00u)==0xc00u)return missed();
    if(flags&0xc00u){
        const uint32_t began=RD(0xE0001004u);
        uint32_t *const to=bg_dma+((flags&0x800u)?HALF_FRAMES*PARTS*2u:0u);
        for(unsigned i=0;i<PARTS;++i){keys();wind_half(to+i*HALF_FRAMES*2u);}
        const uint32_t took=(RD(0xE0001004u)-began)/PARTS;
        if(RD(DMA2)&0xc00u)return missed();
        if(late)--late;
        busy=took>busy?took:busy-(busy>>9);
        /* Too close to the limit: something gives way before the sound breaks. */
        if(took>BLOCK_CYCLES/100u*97u)heavy=heavy<192u?heavy+32u:192u;else if(heavy)--heavy; /* one peak at a start is no load */
        if(heavy>=192u)lighten(300u);else fuller();
        return 1;
    }
    return 0;
}
#else
static int fill(void)
{
    bg_state state;
    if (!bg_init(&state, BG_DEFAULT_SAMPLE_RATE_HZ)) return 0;
    /* Let the all-pass settle for one 25 ms loop before writing the buffer.
     * Both channels share 11 exact cycles; relative phase ~ -90 degrees.
     * Stock-like clock rate gives ~439.918 Hz on each. No runtime DSP/IRQ. */
    for (uint32_t i = 0; i < FRAMES; ++i) (void)bg_tick(&state);
    for (uint32_t i = 0; i < FRAMES; ++i) {
        bg_frame f = bg_tick(&state);
        bg_dma[i * 2u] = slot((int16_t)((int32_t)f.out1 * LEVEL / 16383));
        bg_dma[i * 2u + 1u] = slot((int16_t)((int32_t)f.out2 * LEVEL / 16383));
    }
    clean_region(bg_dma,FRAMES*2u);
    return 1;
}
#endif

#ifdef BRAIN_WIND
#define AUDIO_IRQ ((1u << 2) | (1u << 3) | (1u << 4)) /* error, half, complete */
void bg_audio_irq(void);
void bg_audio_irq(void){(void)bg_wind_service();}
#else
#define AUDIO_IRQ 0u
#endif
static BG_SELDOM void audio(void)
{
    WR(RCC + 0xE0, RD(RCC + 0xE0) | 5u);
    WR(RCC + 0xD8, RD(RCC + 0xD8) | (1u << 1));
    WR(RCC + 0xE8, RD(RCC + 0xE8) | (1u << 15));
    (void)RD(RCC + 0xE8);
    WR(RCC + 0x90, RD(RCC + 0x90) | (1u << 15));
    WR(RCC + 0x90, RD(RCC + 0x90) & ~(1u << 15));
    WR(RCC + 0x80, RD(RCC + 0x80) | (1u << 1));
    WR(RCC + 0x80, RD(RCC + 0x80) & ~(1u << 1));
    af6(GPIOC, 7u); af6(GPIOC, 10u); af6(GPIOC, 12u); af6(GPIOA, 15u);
    WR(0x40020824u, 62u);
    WR(DMA2 + 0x2C, FRAMES * 2u);
#ifdef BRAIN_WIND
    WR(DMA2 + 0x08u, 0xfc0u);
#endif
    WR(DMA2 + 0x30, SPI3 + 0x20);
    WR(DMA2 + 0x34, BUFADDR);
    WR(DMA2 + 0x3C, 0);
    WR(DMA2 + 0x28, AUDIO_IRQ | (1u << 6) | (1u << 8) | (1u << 10) | (2u << 11) | (2u << 13) | (2u << 16));
    WR(SPI3 + 0x50, 1u | (2u << 1) | (1u << 4) | (2u << 8) | (1u << 10) |
       (1u << 14) | (3u << 16) | (1u << 24) | (1u << 25));
    WR(SPI3 + 0x08, RD(SPI3 + 0x08) & ~(15u << 5));
    WR(SPI3 + 0x0C, RD(SPI3 + 0x0C) | (1u << 31));
#ifdef BRAIN_WIND
    WR(0xE000ED20u, RD(0xE000ED20u) & 0x00FFFFFFu);                    /* the monitor first, */
    WR(0xE000E438u, (RD(0xE000E438u) & ~0xFF00u) | 0x4000u);           /* then the audio */
    WR(0xE000E014u, 16000000u - 1u); WR(0xE000E018u, 0); WR(0xE000E010u, 7u); /* 40 ms */
    WR(0xE000E104u, 1u << 25);   /* interrupt 57: DMA2 stream 1 */
#ifndef HOST
    __asm__ volatile("cpsie i" ::: "memory");
#endif
#endif
    WR(DMA2 + 0x28, RD(DMA2 + 0x28) | 1u);
    WR(SPI3 + 0x08, RD(SPI3 + 0x08) | (1u << 15));
    WR(SPI3, RD(SPI3) | 1u);
    WR(SPI3, RD(SPI3) | (1u << 9));
}
#pragma GCC push_options
#pragma GCC optimize("Os","no-unroll-loops","no-peel-loops")
static void idle(int once)
{
    do { WR(0x58004800u, 0xAAAAu); } while (!once);
}

void main_loop(int once)
{
    /* Stock analog output enable is active low. Remain muted until ready. */
    WR(RCC + 0xE0, RD(RCC + 0xE0) | (1u << 4));
    (void)RD(RCC + 0xE0);
    HI(GPIOE, 11u);
    pin(GPIOE, 11u, 1u);
    if (!clocks() || !fill()) {
#ifdef BRAIN_WIND
        crash(BG_CRASH_CLOCK, 0, clock_step);
#endif
        idle(once);
        return;
    }
#ifdef BRAIN_WIND
    oled_start();
    int measured=calibration();
    remember(measured,stable_keys==0u);
    if(!measured&&keep.spare)measured=bg_controls_calibrate(&controls,keep.calibration);
    controls.started=0;                    /* take the first real readings as they are */
    converters=inputs_start();
    if(!converters)bg_ui_notice(&ui,"NO KNOBS");
    else if(!measured)bg_ui_notice(&ui,"NO CAL");  /* tuning is approximate */
    else if(!keep.usable)bg_ui_notice(&ui,unreadable?"NO SAVE 1":"NO SAVE 2"); /* no answer, or somebody else lives there */
#endif
    audio();
    LO(GPIOE, 11u);
#ifdef BRAIN_WIND
    do {
        WR(0x58004800u,0xAAAAu);
        (void)bg_display_service();
    } while(!once);
#else
    idle(once);
#endif
}
#pragma GCC pop_options
