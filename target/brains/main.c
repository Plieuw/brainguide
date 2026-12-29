/* SPDX-License-Identifier: GPL-3.0-only
 * BrainGuide SINE-0, minimal BRAINS audio adapter.
 * Clock and I2S/DMA register sequence adapted from BRAINIAC tone_test,
 * Copyright (c) 2026 Nuno Zimas (MIT; see LICENSE-MIT and UPSTREAM.md).
 * No display, ADC, settings, USB or flash operations. */
#include <stdint.h>
#include "../../core/sine.h"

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
#define DMA2 0x40020400u
#define GPIOA 0x58020000u
#define GPIOC 0x58020800u
#define GPIOE 0x58021000u
#define BSRR 0x18u
#define HI(p, n) WR((p) + BSRR, 1u << (n))
#define LO(p, n) WR((p) + BSRR, 1u << ((n) + 16))
#define FRAMES BG_DEFAULT_LOOP_FRAMES /* 11 exact cycles on both channels */
#define LEVEL 3000 /* Q15, about -20.8 dBFS; upstream proven tone-test level */
/* The loop is deliberately static: phase must close and NDTR must fit. */
#if ((BG_DEFAULT_FREQUENCY_MILLIHZ * UINT64_C(1) * FRAMES) % (BG_DEFAULT_SAMPLE_RATE_HZ * UINT64_C(1000)))
#error "Phase stereo DMA buffer must contain complete cycles"
#endif
#if FRAMES * 2u > 65535u
#error "DMA transfer count exceeds NDTR"
#endif

#ifdef HOST
uint32_t bg_dma[FRAMES * 2u];
#define BUFADDR 0x24001000u
static void clean(void) {}
#else
static uint32_t bg_dma[FRAMES * 2u] __attribute__((aligned(32)));
#define BUFADDR ((uint32_t)bg_dma)
static void clean(void)
{
    __asm__ volatile("dsb" ::: "memory");
    for (uint32_t a = BUFADDR; a < BUFADDR + sizeof bg_dma; a += 32u)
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
    WR(RCC, RD(RCC) | (1u << 16));
    if (!until(RCC, 1u << 17, 1u << 17)) return 0;
    WR(RCC + 0x28, (RD(RCC + 0x28) & ~(3u | (0x3Fu << 12))) | 2u | (7u << 12));
    WR(RCC + 0x2C, (RD(RCC + 0x2C) & ~(0xFu << 4)) | (1u << 19));
    WR(RCC + 0x38, 300u | (1u << 9) | (1u << 16) | (1u << 24));
    WR(RCC, RD(RCC) | (1u << 26));
    if (!until(RCC, 1u << 27, 1u << 27)) return 0;
    WR(RCC + 0x50, (RD(RCC + 0x50) & ~(7u << 12)) | (1u << 12));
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
    clean();
    return 1;
}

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
    WR(DMA2 + 0x30, SPI3 + 0x20);
    WR(DMA2 + 0x34, BUFADDR);
    WR(DMA2 + 0x3C, 0);
    WR(DMA2 + 0x28, (1u << 6) | (1u << 8) | (1u << 10) | (2u << 11) | (2u << 13) | (2u << 16));
    WR(SPI3 + 0x50, 1u | (2u << 1) | (1u << 4) | (2u << 8) | (1u << 10) |
       (1u << 14) | (3u << 16) | (1u << 24) | (1u << 25));
    WR(SPI3 + 0x08, RD(SPI3 + 0x08) & ~(15u << 5));
    WR(SPI3 + 0x0C, RD(SPI3 + 0x0C) | (1u << 31));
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
    audio();
    LO(GPIOE, 11u);
    idle(once);
}
