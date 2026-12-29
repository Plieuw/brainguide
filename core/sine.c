/* SPDX-License-Identifier: GPL-3.0-only */
#include "sine.h"

/* Original quarter-wave table, Q15, generated from sin(pi*i/128).
 * 65 entries (130 bytes); no dependency on manufacturer resources. */
static const int16_t quarter[65] = {
    0, 804, 1608, 2410, 3212, 4011, 4808, 5602,
    6393, 7179, 7962, 8739, 9512, 10278, 11039, 11793,
    12539, 13279, 14010, 14732, 15446, 16151, 16846, 17530,
    18204, 18868, 19519, 20159, 20787, 21403, 22005, 22594,
    23170, 23731, 24279, 24811, 25329, 25832, 26319, 26790,
    27245, 27683, 28105, 28510, 28898, 29268, 29621, 29956,
    30273, 30571, 30852, 31113, 31356, 31580, 31785, 31971,
    32137, 32285, 32412, 32521, 32609, 32678, 32728, 32757,
    32767,
};

int16_t bg_sine_q15(uint32_t phase)
{
    const uint32_t quadrant = phase >> 30;
    uint32_t offset = phase & UINT32_C(0x3fffffff);
    if (quadrant & 1u) offset = UINT32_C(0x40000000) - offset;
    const uint32_t index = offset >> 24;
    /* At the quarter-wave endpoint, avoid reading index + 1. */
    int32_t y = quarter[index];
    if (index < 64u) {
        const int32_t frac = (int32_t)((offset & UINT32_C(0xffffff)) >> 8);
        const int32_t diff = (int32_t)quarter[index + 1u] - y;
        y += (diff * frac + 32768) / 65536;
    }
    return (int16_t)(quadrant & 2u ? -y : y);
}

static uint32_t phase_step(uint32_t sample_rate_hz, uint32_t frequency_millihz)
{
    const uint64_t denominator = (uint64_t)sample_rate_hz * 1000u;
    /* Round to nearest phase increment; called only at control rate. */
    return (uint32_t)((((uint64_t)frequency_millihz << 32)
                      + denominator / 2u) / denominator);
}

int bg_init(bg_state *state, uint32_t sample_rate_hz)
{
    state->phase = 0u;
    state->step = 0u;
    state->sample_rate_hz = 0u;
    if (sample_rate_hz < 8000u || sample_rate_hz > 192000u) return 0;
    state->sample_rate_hz = sample_rate_hz;
    return bg_set_frequency_millihz(state, BG_DEFAULT_FREQUENCY_MILLIHZ);
}

int bg_set_frequency_millihz(bg_state *state, uint32_t frequency_millihz)
{
    if (state->sample_rate_hz < 8000u || state->sample_rate_hz > 192000u) return 0;
    /* Strictly below Nyquist; invalid input leaves previous pitch intact. */
    if (frequency_millihz >= state->sample_rate_hz * 500u) return 0;
    state->step = phase_step(state->sample_rate_hz, frequency_millihz);
    return 1;
}

bg_frame bg_tick(bg_state *state)
{
    /* Zero frequency is mute, not a held DC offset. */
    const int16_t sample = state->step ? (int16_t)(bg_sine_q15(state->phase) / 2) : 0;
    state->phase += state->step; /* Defined unsigned wrap. */
    const bg_frame result = {sample, sample};
    return result;
}

void bg_render(bg_state *state, bg_frame *frames, size_t count)
{
    for (size_t i = 0; i < count; ++i) frames[i] = bg_tick(state);
}
