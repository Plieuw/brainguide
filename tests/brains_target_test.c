/* SPDX-License-Identifier: GPL-3.0-only
 * Register-model checks only; not a cycle-accurate emulator. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define RCC 0x58024400u
#define DMA2 0x40020400u
#define SPI3 0x40003C00u
#define GPIOE 0x58021000u
#include "../core/sine.h"
#define FRAMES BG_DEFAULT_LOOP_FRAMES

static struct { uint32_t a, v; } cells[128];
static size_t used;
static int dead_crystal, order_errors;
extern uint32_t bg_dma[];
extern void main_loop(int);

static uint32_t *cell(uint32_t address)
{
    for (size_t i = 0; i < used; ++i)
        if (cells[i].a == address) return &cells[i].v;
    assert(used < sizeof(cells)/sizeof(cells[0]));
    cells[used].a = address;
    cells[used].v = 0;
    return &cells[used++].v;
}
volatile uint32_t *reg(uint32_t a) { return cell(a); }
void sim_set(uint32_t a, uint32_t v)
{
    /* The adapter must never write flash, QSPI storage, ADC or EEPROM. */
    assert((a >= RCC && a < RCC + 0x100u) ||
           (a >= 0x58020000u && a < 0x58021400u) ||
           (a >= SPI3 && a < SPI3 + 0x100u) ||
           (a >= DMA2 && a < DMA2 + 0x100u) ||
           a == 0x40020824u || a == 0x58004800u);
    if (a == GPIOE + 0x18u) {
        uint32_t *o = cell(GPIOE + 0x14u);
        if (v & (1u << 27)) {
            assert((*cell(DMA2 + 0x28u) & 1u) && (*cell(SPI3) & (1u << 9)));
        }
        *o = (*o | (v & 0xFFFFu)) & ~(v >> 16);
        return;
    }
    if (a == RCC) {
        v &= ~((1u << 2) | (1u << 17) | (1u << 25) | (1u << 27) | (1u << 29));
        if (v & 1u) v |= 1u << 2;
        if ((v & (1u << 16)) && !dead_crystal) v |= 1u << 17;
        for (unsigned p = 24u; p <= 28u; p += 2u)
            if (v & (1u << p)) v |= 1u << (p + 1u);
    }
    if (a == RCC + 0x10u) v = (v & ~(7u << 3)) | ((v & 7u) << 3);
    if ((a == RCC + 0x28u || a == RCC + 0x38u) && (*cell(RCC) & (5u << 24)))
        ++order_errors;
    *cell(a) = v;
}

static void run(int dead)
{
    used = 0; dead_crystal = dead; order_errors = 0;
    memset(bg_dma, 0, FRAMES * 2u * sizeof(uint32_t));
    /* Representative loader state: PLL1 running. */
    *cell(RCC) = (1u << 24) | (1u << 25) | (1u << 16) | (1u << 17);
    *cell(RCC + 0x10) = 3u | (3u << 3);
    *cell(RCC + 0x28) = 0x02020200u;
    *cell(RCC + 0x2C) = 0x01FF0000u;
    *cell(SPI3 + 0x08) = 0x00070007u;
    main_loop(1);
    assert(order_errors == 0);
    assert(*cell(0x58004800u) == 0xAAAAu);
    if (dead) {
        assert((*cell(GPIOE + 0x14) & (1u << 11)) != 0u);
        assert((*cell(DMA2 + 0x28) & 1u) == 0u);
        puts("Crystal failure: muted; DMA not started.");
        return;
    }
    assert((*cell(GPIOE + 0x14) & (1u << 11)) == 0u);
    assert(*cell(DMA2 + 0x2c) == FRAMES * 2u);
    assert(*cell(DMA2 + 0x30) == SPI3 + 0x20u);
    assert(*cell(0x40020824u) == 62u);
    assert((*cell(DMA2 + 0x28) & 1u) != 0u);
    assert((*cell(SPI3) & (1u << 9)) != 0u);
    const uint32_t ck = *cell(RCC + 0x28u), d2 = *cell(RCC + 0x38u), i2 = *cell(SPI3 + 0x50u);
    const double pll = 8000000.0 / ((ck >> 12) & 63u) * ((d2 & 511u) + 1u) / (((d2 >> 9) & 127u) + 1u);
    const double rate = pll / 256.0 / (2u * ((i2 >> 16) & 255u) + ((i2 >> 24) & 1u));
    assert(rate > 95980.0 && rate < 95984.0);
    int peak[2] = {0,0}, crossings[2] = {0,0}, max_step[2] = {0,0}, differences = 0;
    int64_t dot=0, energy[2]={0,0};
    int prev[2] = {(int16_t)bg_dma[2u * (FRAMES - 1u)],
                   (int16_t)bg_dma[2u * (FRAMES - 1u) + 1u]};
    for (unsigned i = 0; i < FRAMES; ++i) {
        differences += bg_dma[2u*i] != bg_dma[2u*i+1u];
        dot+=(int64_t)(int16_t)bg_dma[2u*i]*(int16_t)bg_dma[2u*i+1u];
        for (unsigned c = 0; c < 2; ++c) {
            const uint32_t w = bg_dma[i * 2u + c];
            assert((uint16_t)w == (uint16_t)(w >> 16));
            const int s = (int16_t)w;
            energy[c]+=(int64_t)s*s;
            if (s >= 0 && prev[c] < 0) ++crossings[c];
            if (abs(s) > peak[c]) peak[c] = abs(s);
            if (abs(s - prev[c]) > max_step[c]) max_step[c] = abs(s - prev[c]);
            prev[c] = s;
        }
    }
    assert(crossings[0] == 11 && crossings[1] == 11);
    assert(llabs(dot)*1000 < energy[0]); /* quadrature at default pitch */
    assert(llabs(energy[1]-energy[0])*1000 < energy[0]); /* all-pass unity gain */
    assert(abs((int16_t)bg_dma[0])<2 && (int16_t)bg_dma[1]<-2990);
    assert(differences > (int)FRAMES * 9 / 10);
    for(unsigned c=0;c<2;++c) {
        assert(peak[c] >= 2998 && peak[c] <= 3001 && max_step[c] <= 92);
    }
    printf("DMA: %u frames, %d/%d cycles, peaks %d/%d, max steps %d/%d; "
           "%.3f / %.3f Hz, quadrature at %.3f Hz sample rate.\n",
           FRAMES,crossings[0],crossings[1],peak[0],peak[1],max_step[0],max_step[1],
           rate*crossings[0]/FRAMES,rate*crossings[1]/FRAMES,rate);
}
int main(void) {
    run(0); run(1); puts("BRAINS target register-model tests passed.");
    return 0;
}
