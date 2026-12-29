/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef BRAINGUIDE_SINE_H
#define BRAINGUIDE_SINE_H

#include <stddef.h>
#include <stdint.h>
#include "allpass.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BG_DEFAULT_SAMPLE_RATE_HZ UINT32_C(96000)
#define BG_DEFAULT_FREQUENCY_MILLIHZ UINT32_C(440000)
#define BG_DEFAULT_PHASE_CORNER_MILLIHZ UINT32_C(440000)
/* At 96 kHz: 11 complete cycles in 25 ms. */
#define BG_DEFAULT_LOOP_FRAMES UINT32_C(2400)

typedef struct {
    uint32_t phase;
    uint32_t step;
    uint32_t sample_rate_hz;
    bg_allpass spatial;
} bg_state;

/* Signed Q15 normalized samples; not DAC register values or actual volts. */
typedef struct {
    int16_t out1;
    int16_t out2;
} bg_frame;

/* One owner of state: the audio task. Initialize before processing.
 * The caller must pass valid pointers. No I/O, heap or OS is required. */
int bg_init(bg_state *state, uint32_t sample_rate_hz);
/* Shared oscillator pitch, preserving phase and the filter history.
 * Returns zero for invalid frequency/state; frequency zero mutes both. */
int bg_set_frequency_millihz(bg_state *state, uint32_t frequency_millihz);
/* Set the -90 degree all-pass corner, independently of oscillator pitch. */
int bg_set_phase_corner_millihz(bg_state *state, uint32_t corner_millihz);
int16_t bg_sine_q15(uint32_t phase);
bg_frame bg_tick(bg_state *state);
void bg_render(bg_state *state, bg_frame *frames, size_t count);

#ifdef __cplusplus
}
#endif
#endif
