/* SPDX-License-Identifier: GPL-3.0-only
 * BrainGuide SINE-0 / GUIDE-0.6-acoustic-dev BRAINS audio adapter.
 * Clock and I2S/DMA register sequence adapted from BRAINIAC tone_test,
 * Copyright (c) 2026 Nuno Zimas (MIT; see LICENSE-MIT and UPSTREAM.md).
 * No ADC, settings, USB or flash operations. */
#include <stdint.h>
#include "../../core/sine.h"
#ifdef BRAIN_WIND
#include "../../core/wind.h"
#include "../../ui/vector_display.h"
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
#define FRAMES (HALF_FRAMES * 2u)
#else
#define FRAMES BG_DEFAULT_LOOP_FRAMES /* 11 exact cycles on both channels */
#endif
#define LEVEL 3000 /* Q15, about -20.8 dBFS; upstream proven tone-test level */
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
void *memset(void *to, int value, __SIZE_TYPE__ n);
void *memcpy(void *restrict to, const void *restrict from, __SIZE_TYPE__ n);
__attribute__((used)) void *memset(void *to, int value, __SIZE_TYPE__ n)
{
    unsigned char *d = to;
    while (n--) *d++ = (unsigned char)value;
    return to;
}
__attribute__((used)) void *memcpy(void *restrict to, const void *restrict from, __SIZE_TYPE__ n)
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
static uint32_t bg_dma[FRAMES * 2u] __attribute__((aligned(32)));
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
static int clocks(void)
{
    WR(RCC, RD(RCC) | 1u);
    if (!until(RCC, 1u << 2, 1u << 2)) return 0;
    WR(RCC + 0x10, RD(RCC + 0x10) & ~7u);
    if (!until(RCC + 0x10, 7u << 3, 0)) return 0;
    WR(RCC, RD(RCC) & ~(3u << 3));
    WR(RCC + 0x18, 0); WR(RCC + 0x1C, 0); WR(RCC + 0x20, 0);
    WR(RCC, RD(RCC) & ~((1u << 24) | (1u << 26) | (1u << 28)));
    if (!until(RCC, (1u << 25) | (1u << 27) | (1u << 29), 0)) return 0;
#ifdef BRAIN_WIND
    /* Voltage scale 1 before 400 MHz, as BRAINIAC's released firmware does.
     * SINE keeps the 64 MHz sequence of the upstream tone test. */
    WR(PWR + 0x0C, RD(PWR + 0x0C) & ~4u);
    WR(PWR + 0x18, RD(PWR + 0x18) | (3u << 14));
    if (!until(PWR + 0x18, 1u << 13, 1u << 13)) return 0;
#endif
    WR(RCC, RD(RCC) | (1u << 16));
    if (!until(RCC, 1u << 17, 1u << 17)) return 0;
    WR(RCC + 0x28, (RD(RCC + 0x28) & ~(3u | (0x3Fu << 12))) | 2u | (7u << 12));
    WR(RCC + 0x2C, (RD(RCC + 0x2C) & ~(0xFu << 4)) | (1u << 19));
#ifdef BRAIN_WIND
    /* PLL1: 8 MHz / 4 x 400 / 2 = 400 MHz, P output only. */
    WR(RCC + 0x28, (RD(RCC + 0x28) & ~(0x3Fu << 4)) | (4u << 4));
    WR(RCC + 0x2C, (RD(RCC + 0x2C) & ~0xFu) | (1u << 2) | (1u << 16));
    WR(RCC + 0x30, 399u | (1u << 9) | (1u << 16) | (1u << 24));
    WR(RCC, RD(RCC) | (1u << 24));
    if (!until(RCC, 1u << 25, 1u << 25)) return 0;
#endif
    WR(RCC + 0x38, 300u | (1u << 9) | (1u << 16) | (1u << 24));
    WR(RCC, RD(RCC) | (1u << 26));
    if (!until(RCC, 1u << 27, 1u << 27)) return 0;
    WR(RCC + 0x50, (RD(RCC + 0x50) & ~(7u << 12)) | (1u << 12));
#ifdef BRAIN_WIND
    /* Dividers first (buses 200 MHz, peripherals 100 MHz), then switch. */
    WR(RCC + 0x18, 0x48u); WR(RCC + 0x1C, 0x440u); WR(RCC + 0x20, 0x40u);
    (void)RD(RCC + 0x20);
    WR(RCC + 0x10, (RD(RCC + 0x10) & ~7u) | 3u);
    if (!until(RCC + 0x10, 7u << 3, 3u << 3)) return 0;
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
 * latch/data/clock of the 10 model indicators. No ADC or EEPROM access.
 * Polling DMA half flags avoids a new interrupt vector in first bring-up. */
static bg_wind wind;
static bg_frame last;
static uint32_t fade;
/* Written by the audio interrupt, read by the display in the foreground. */
static volatile uint32_t halves;
static volatile uint16_t loudest;
static unsigned pending,stable_keys,key_count,key_candidate;
static int wind_fault;
static unsigned chord_latched;
static void short_wait(void){for(volatile unsigned i=0;i<40u;++i){}}
uint32_t bg_model_indicator_word(unsigned model){
    if(model>=BG_MODEL_COUNT)return UINT32_C(0xf00000);
    return (UINT32_C(1)<<((model%BG_WIND_MODELS)*2u+model/BG_WIND_MODELS))|UINT32_C(0xf00000);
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
static void panel(void){
    WR(RCC+0xE0,RD(RCC+0xE0)|(1u<<3)|(1u<<4));
    HI(GPIOE,4);LO(GPIOE,6);LO(GPIOE,12);
    pin(GPIOE,4,1);pin(GPIOE,6,1);pin(GPIOE,12,1);
    pin(GPIOD,10,0);pin(GPIOD,9,0);
    stable_keys=key_candidate=read_keys();key_count=24;chord_latched=stable_keys==3u;
    indicator(wind.model);
}
static void keys(void){
    const unsigned k=read_keys();
    if(k!=key_candidate){key_candidate=k;key_count=0;return;}
    if(key_count<24u){++key_count;return;}
    if(k==stable_keys)return;
    stable_keys=k;
    if(k==0u){chord_latched=0;return;}
    if(chord_latched)return;
    if(k==3u){chord_latched=1;if(pending==wind.model)bg_wind_retrigger(&wind);return;}
    /* BANK preserves the ten-position slot; MODEL advances in that bank. */
    if(k==1u)pending=(pending+BG_WIND_MODELS)%BG_MODEL_COUNT;
    else if(k==2u)pending=(pending/BG_WIND_MODELS)*BG_WIND_MODELS+
        (pending%BG_WIND_MODELS+1u)%BG_WIND_MODELS;
}
static int16_t scale(int32_t v){
    int32_t x=v*LEVEL/16383;
    if(x>LEVEL)x=LEVEL;
    if(x<-LEVEL)x=-LEVEL;
    return (int16_t)x;
}
static void wind_half(uint32_t *to){
    if(pending!=wind.model&&fade==0){
        bg_wind_select(&wind,pending);
        last=(bg_frame){0,0};
        indicator(wind.model);
    }
    for(unsigned n=0;n<HALF_FRAMES/2u;++n){
        /* 48 kHz model -> 96 kHz stereo via symmetric linear interpolation. */
        const bg_frame f=bg_wind_tick(&wind);
        const int32_t size=f.out1<0?-f.out1:f.out1;
        if(size>loudest)loudest=(uint16_t)size;
        if(pending!=wind.model)fade=fade>64u?fade-64u:0;
        else fade=fade<32703u?fade+64u:32767u;
        bg_frame v={(int16_t)((int32_t)f.out1*(int32_t)fade/32768),
                    (int16_t)((int32_t)f.out2*(int32_t)fade/32768)};
        to[4u*n]=slot(scale(((int32_t)last.out1+v.out1)/2));
        to[4u*n+1u]=slot(scale(((int32_t)last.out2+v.out2)/2));
        to[4u*n+2u]=slot(scale(v.out1));to[4u*n+3u]=slot(scale(v.out2));
        last=v;
    }
    clean_region(to,HALF_FRAMES*2u);
}
static int fill(void){
    if(!bg_wind_init(&wind,BG_WIND_RATE))return 0;
    pending=0;fade=0;wind_fault=0;last=(bg_frame){0,0};
    panel();wind_half(bg_dma);wind_half(bg_dma+HALF_FRAMES*2u);
    return 1;
}
unsigned bg_wind_selected(void){return wind.model;}
/* 128 x 64 OLED on PB12 CS, PB13 clock, PB14 data/command, PB15 data, PD8
 * reset. Wiring, start-up bytes and the two-column offset are from BRAINIAC. */
static bg_ui ui;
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
    for(unsigned i=0;i<ms*400u;++i)short_wait();
}
static void oled_start(void){
    static const uint8_t start[]={0xAE,0x00,0x10,0x40,0x81,0x80,0xA1,0xC8,0xA6,0xA8,0x3F,0xD3,0x01,0xD5,
        0x80,0xD9,0xF1,0xDA,0x12,0xDB,0x40,0x20,0x10,0x8D,0x14,0xA4,0xA6,0xAF};
    WR(RCC+0xE0,RD(RCC+0xE0)|(1u<<1)|(1u<<3));(void)RD(RCC+0xE0);
    HI(GPIOB,12);LO(GPIOB,13);HI(GPIOD,8);
    pin(GPIOB,12,1);pin(GPIOB,13,1);pin(GPIOB,14,1);pin(GPIOB,15,1);pin(GPIOD,8,1);
    rest(2);LO(GPIOD,8);rest(10);HI(GPIOD,8);rest(10);
    for(unsigned i=0;i<sizeof start;++i)oled(0,start[i]);
    bg_ui_init(&ui);
}
/* Foreground only: at most about 30 frames a second. The audio interrupt cuts
 * in at any point, so drawing never costs an audio deadline. */
int bg_display_service(void){
    static uint32_t before;
    const uint32_t passed=halves-before;
    if(passed<50u)return 0;                 /* 2/3 ms each */
    before+=passed;
    bg_ui_input in;
    for(unsigned i=0;i<BG_KNOBS;++i)in.knob[i]=(int16_t)bg_wind_knob_value(&wind,i);
    in.energy=loudest;loudest=0;in.model=wind.model;in.notes=(uint8_t)bg_wind_notes(&wind);
    bg_ui_begin(&ui,&in,passed*2u/3u);
    while(bg_ui_raster(&ui,32u)){}
    for(unsigned page=0;page<8u;++page){
        oled(0,(uint8_t)(0xB0u+page));oled(0,0x10);oled(0,0x02);
        for(unsigned x=0;x<128u;++x)oled(1,ui.frame[page*128u+x]);
    }
    return 1;
}
int bg_wind_service(void){
    if(wind_fault)return -1;
    const uint32_t flags=RD(DMA2)&0xfc0u;
    if(!flags)return 0;
    WR(DMA2+0x08u,flags);
    ++halves;
    /* Both halves pending or transfer errors mean a missed deadline.
     * Fail muted rather than overwrite a half currently playing. */
    if((flags&0x340u)||((flags&0xc00u)==0xc00u)){
        HI(GPIOE,11);WR(DMA2+0x28u,RD(DMA2+0x28u)&~1u);
        wind_fault=1;return -1;
    }
    if(flags&0xc00u){
        keys();
        wind_half(bg_dma+((flags&0x800u)?HALF_FRAMES*2u:0u));
        if(RD(DMA2)&0xfc0u){
            HI(GPIOE,11);WR(DMA2+0x28u,RD(DMA2+0x28u)&~1u);
            wind_fault=1;return -1;
        }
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
static void audio(void)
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
        idle(once);
        return;
    }
#ifdef BRAIN_WIND
    oled_start();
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
