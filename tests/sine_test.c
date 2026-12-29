/* SPDX-License-Identifier: GPL-3.0-only */
#include "../core/sine.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const double pi = 3.14159265358979323846;

static void test_lut(void)
{
    assert(bg_sine_q15(0u) == 0);
    assert(bg_sine_q15(UINT32_C(0x40000000)) == 32767);
    assert(bg_sine_q15(UINT32_C(0x80000000)) == 0);
    assert(bg_sine_q15(UINT32_C(0xc0000000)) == -32767);
    double max_error = 0.0;
    for (uint32_t i = 0; i < 65536u; ++i) {
        const uint32_t phase = i << 16;
        const double actual = (double)bg_sine_q15(phase) / 32767.0;
        const double ideal = sin(2.0 * pi * i / 65536.0);
        const double error = fabs(actual - ideal);
        if (error > max_error) max_error = error;
        assert(bg_sine_q15(phase + UINT32_C(0x80000000)) == -bg_sine_q15(phase));
    }
    printf("Quarter-wave max normalized error: %.8f\n", max_error);
    assert(max_error < 0.00012);
}

static void test_frequency(uint32_t fs, uint32_t freq)
{
    bg_state state;
    assert(bg_init(&state, fs));
    assert(bg_set_frequency_millihz(&state, freq));
    const double measured_step_hz = (double)state.step * fs / 4294967296.0;
    const double desired_hz = freq * 0.001;
    assert(fabs(measured_step_hz - desired_hz) < 0.00005);

    int crossings = 0;
    int16_t prev = 0;
    int16_t peak = 0;
    double sum = 0.0, sum_sq = 0.0;
    for (uint32_t i = 0; i < fs; ++i) {
        const bg_frame f = bg_tick(&state);
        assert(f.out1 == f.out2);
        assert(abs((int)f.out1) <= 16383);
        if (prev <= 0 && f.out1 > 0) ++crossings;
        prev = f.out1;
        if (abs((int)f.out1) > peak) peak = (int16_t)abs((int)f.out1);
        sum += f.out1;
        sum_sq += (double)f.out1 * f.out1;
    }
    const double rms = sqrt(sum_sq / fs) / 32767.;
    assert(fabs(crossings - desired_hz) <= 1.0);
    assert(fabs(sum / fs) < 3.0);
    assert(peak >= 16380);
    assert(fabs(rms - 0.35355) < 0.001);
    printf("%u Hz sample rate, %.3f Hz pitch: %.8f Hz increment, %d crossings, RMS %.6f\n",
           fs, desired_hz, measured_step_hz, crossings, rms);
}

static void test_control_and_blocks(void)
{
    bg_state a, b;
    bg_frame data[97];
    assert(bg_init(&a, BG_DEFAULT_SAMPLE_RATE_HZ));
    b = a;
    bg_render(&a, data, 97);
    for (size_t i = 0; i < 97; ++i) {
        const bg_frame expected = bg_tick(&b);
        assert(data[i].out1 == expected.out1 && data[i].out2 == expected.out2);
    }
    assert(a.phase == b.phase && a.step == b.step);
    bg_render(&a, NULL, 0);
    assert(a.phase == b.phase);
    const uint32_t phase = a.phase;
    const uint32_t step = a.step;
    assert(!bg_set_frequency_millihz(&a, UINT32_MAX));
    assert(a.step == step && a.phase == phase);
    assert(bg_set_frequency_millihz(&a, 880000u));
    assert(a.phase == phase && a.step != step);
    assert(bg_set_frequency_millihz(&a, 0u));
    assert(bg_tick(&a).out1 == 0 && a.phase == phase);
    assert(bg_set_frequency_millihz(&a, 55000u));
    const bg_frame resumed = bg_tick(&a);
    assert(resumed.out1 == bg_sine_q15(phase) / 2);
    assert(!bg_init(&a, 0u));
    assert(bg_tick(&a).out1 == 0);
    assert(!bg_set_frequency_millihz(&a, 440000u));
}

int main(void)
{
    printf("Core state: %zu bytes; output frame: %zu bytes\n", sizeof(bg_state), sizeof(bg_frame));
    test_lut();
    const uint32_t rates[] = {48000u, 96000u};
    const uint32_t frequencies[] = {55000u, 110000u, 440000u, 880000u, 5000000u, 20000000u};
    for (size_t r = 0; r < sizeof(rates)/sizeof(rates[0]); ++r)
        for (size_t f = 0; f < sizeof(frequencies)/sizeof(frequencies[0]); ++f)
            test_frequency(rates[r], frequencies[f]);
    test_control_and_blocks();
    puts("Sine baseline tests passed.");
    return 0;
}
