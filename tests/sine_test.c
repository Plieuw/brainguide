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

static void test_allpass(uint32_t fs, uint32_t freq, uint32_t corner)
{
    bg_state state;
    assert(bg_init(&state,fs));
    assert(bg_set_frequency_millihz(&state,freq));
    assert(bg_set_phase_corner_millihz(&state,corner));
    for (uint32_t i=0;i<fs/10;++i) (void)bg_tick(&state);
    double dry_sin=0,dry_cos=0,wet_sin=0,wet_cos=0;
    double dry_sq=0,wet_sq=0;
    unsigned crossings[2]={0,0};
    int16_t prev[2]={0,0};
    double dc[2]={0,0};
    for(uint32_t i=0;i<fs;++i) {
        const double theta=(double)state.phase*(2*pi/4294967296.0);
        const bg_frame f=bg_tick(&state);
        const double sn=sin(theta),cs=cos(theta);
        dry_sin+=f.out1*sn; dry_cos+=f.out1*cs;
        wet_sin+=f.out2*sn; wet_cos+=f.out2*cs;
        dry_sq+=(double)f.out1*f.out1;
        wet_sq+=(double)f.out2*f.out2;
        const int16_t channels[]={f.out1,f.out2};
        for(unsigned c=0;c<2;++c) {
            assert(abs((int)channels[c])<=16386);
            if(prev[c]<=0 && channels[c]>0) ++crossings[c];
            prev[c]=channels[c]; dc[c]+=channels[c];
        }
    }
    const double measured=(atan2(wet_cos,wet_sin)-atan2(dry_cos,dry_sin))*180/pi;
    const double expected=-2*atan(tan(pi*(freq*.001)/fs)/tan(pi*(corner*.001)/fs))*180/pi;
    const double ratio=sqrt(wet_sq/dry_sq);
    assert(fabs(ratio-1.0)<.0005);
    assert(fabs(measured-expected)<.15);
    assert(abs((int)crossings[0]-(int)(freq/1000))<=1);
    assert(abs((int)crossings[1]-(int)(freq/1000))<=1);
    assert(fabs(dc[0]/fs)<3.0 && fabs(dc[1]/fs)<3.0);
    printf("All-pass %u Hz Fs: %.0f Hz pitch, corner %.0f Hz, phase %.3f deg, gain %.6f\n",
           fs,freq*.001,corner*.001,measured,ratio);
}

static void test_allpass_reusable(void)
{
    bg_allpass ap;
    assert(bg_allpass_init(&ap,96000,440000));
    assert(ap.coefficient_q30<0 && ap.coefficient_q30>-(1<<30));
    double energy=0;
    for(unsigned i=0;i<9600;++i){
        int16_t y=bg_allpass_tick(&ap,i==0?16383:0);
        energy+=(double)y*y;
    }
    assert(fabs(energy/(16383.0*16383.0)-1.0)<.002);
    const int32_t coefficient=ap.coefficient_q30;
    assert(!bg_allpass_set_corner(&ap,96000,UINT32_MAX));
    assert(ap.coefficient_q30==coefficient);
    assert(bg_allpass_set_corner(&ap,96000,880000));
    assert(ap.coefficient_q30!=coefficient);
    /* Standalone filter is safe for full-range transients. */
    for(unsigned i=0;i<10000;++i) (void)bg_allpass_tick(&ap,i&1?INT16_MIN:INT16_MAX);
    bg_allpass_clear(&ap);
    assert(bg_allpass_tick(&ap,0)==0);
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
    assert(a.spatial.x1_q16 == b.spatial.x1_q16 && a.spatial.y1_q16 == b.spatial.y1_q16);
    bg_render(&a, NULL, 0);
    assert(a.phase == b.phase);
    const uint32_t phase = a.phase;
    const uint32_t step = a.step;
    assert(!bg_set_frequency_millihz(&a, UINT32_MAX));
    assert(a.step == step && a.phase == phase);
    assert(bg_set_frequency_millihz(&a, 880000u));
    assert(a.phase == phase && a.step != step);
    assert(bg_set_frequency_millihz(&a, 0u));
    const bg_frame muted=bg_tick(&a);
    assert(muted.out1 == 0 && muted.out2 == 0 && a.phase == phase);
    assert(bg_set_frequency_millihz(&a, 55000u));
    const bg_frame resumed = bg_tick(&a);
    assert(resumed.out1 == bg_sine_q15(phase) / 2);
    assert(!bg_init(&a, 0u));
    const bg_frame invalid=bg_tick(&a);
    assert(invalid.out1 == 0 && invalid.out2 == 0);
    assert(!bg_set_frequency_millihz(&a, 440000u));
}

int main(void)
{
    printf("Core state: %zu bytes; output frame: %zu bytes\n", sizeof(bg_state), sizeof(bg_frame));
    test_lut();
    const uint32_t rates[] = {48000u, 96000u};
    const uint32_t frequencies[] = {55000u, 110000u, 440000u, 880000u, 5000000u, 20000000u};
    for (size_t r = 0; r < sizeof(rates)/sizeof(rates[0]); ++r) {
        const uint32_t pitches[]={110000u,220000u,440000u,880000u,1760000u};
        for(size_t p=0;p<sizeof(pitches)/sizeof(pitches[0]);++p)
            test_allpass(rates[r],pitches[p],BG_DEFAULT_PHASE_CORNER_MILLIHZ);
        test_allpass(rates[r],440000u,880000u);
        for (size_t f = 0; f < sizeof(frequencies)/sizeof(frequencies[0]); ++f)
            test_frequency(rates[r], frequencies[f]);
    }
    test_allpass_reusable();
    test_control_and_blocks();
    puts("Sine baseline tests passed.");
    return 0;
}
