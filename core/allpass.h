/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef BRAINGUIDE_ALLPASS_H
#define BRAINGUIDE_ALLPASS_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* First-order, unity-gain all-pass. Reusable independently of the oscillator.
 * Coefficient is Q2.30; delayed input/output have 16 fractional bits.
 * Corner updates preserve the filter history; clear explicitly when needed. */
typedef struct {
    int32_t coefficient_q30;
    int32_t x1_q16;
    int32_t y1_q16;
} bg_allpass;

int bg_allpass_init(bg_allpass *ap, uint32_t fs_hz, uint32_t corner_millihz);
int bg_allpass_set_corner(bg_allpass *ap, uint32_t fs_hz, uint32_t corner_millihz);
void bg_allpass_clear(bg_allpass *ap);
int16_t bg_allpass_tick(bg_allpass *ap, int16_t input);

#ifdef __cplusplus
}
#endif
#endif
