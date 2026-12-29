// SPDX-License-Identifier: GPL-3.0-only
#include "../dsp/waveguide.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <limits>
#include <vector>

using namespace brainguide;
constexpr double pi = 3.14159265358979323846;

// Narrow-band pitch measurement on the response to an impulse.
double power_at(const std::vector<float>& audio, float fs, double hz) {
    double re = 0., im = 0.;
    const double w = 2. * pi * hz / fs;
    for (std::size_t i = 0; i < audio.size(); ++i) {
        const double window = 0.5 - 0.5 * std::cos(2. * pi * i / (audio.size() - 1));
        re += window * audio[i] * std::cos(w * i);
        im += window * audio[i] * std::sin(w * i);
    }
    return re * re + im * im;
}

void test_pitch(float fs, Boundary boundary, float pitch) {
    Waveguide<> wg(fs);
    wg.set_boundary(boundary);
    wg.set_parameters({pitch, 2.f, 0.45f, 0.28f});
    wg.reset();
    std::vector<float> audio;
    const auto count = static_cast<unsigned>(fs * 0.35f);
    double difference = 0., pickup_energy = 0.;
    for (unsigned i = 0; i < count; ++i) {
        const auto y = wg.process(i == 0 ? 1.f : 0.f);
        assert(std::isfinite(y.a) && std::isfinite(y.b));
        difference += std::abs(y.a - y.b);
        pickup_energy += y.b * y.b;
        audio.push_back(y.a);
    }
    assert(difference > 0.1 && pickup_energy > 1e-5);
    double best = 0., found = 0.;
    for (int step = -25; step <= 25; ++step) {
        const double f = pitch * (1. + 0.001 * step);
        const double power = power_at(audio, fs, f);
        if (power > best) { best = power; found = f; }
    }
    const double cents = 1200. * std::log2(found / pitch);
    std::printf("%.0f Hz %s: %.1f -> %.3f Hz (%+.2f cents)\n", fs,
                boundary == Boundary::String ? "string" : "tube", pitch, found, cents);
    assert(best > 1e-5 && std::abs(cents) < 8.);
}

void test_decay() {
    Waveguide<> wg(48000.f);
    wg.set_parameters({240.f, 0.5f, 1.f, 0.28f});
    wg.reset();
    double early = 0., late = 0.;
    for (unsigned i = 0; i < 30000; ++i) {
        const auto y = wg.process(i == 0 ? 1.f : 0.f);
        if (i >= 4000 && i < 4200) early += y.a * y.a;
        if (i >= 28000 && i < 28200) late += y.a * y.a;
    }
    assert(early > 1e-8 && late > 0.);
    const double db = 10. * std::log10(late / early);
    std::printf("Nominal T60 measured over 0.50 s: %.2f dB\n", db);
    assert(std::abs(db + 60.) < 2.);
}

void test_controls() {
    Waveguide<> wg;
    for (int i = 0; i < 200; ++i) {
        const auto y = wg.process();
        assert(y.a == 0.f && y.b == 0.f);
    }
    wg.trigger(Exciter::Pluck);
    double energy = 0.;
    for (int i = 0; i < 5000; ++i) {
        const auto y = wg.process();
        energy += y.a * y.a;
    }
    assert(energy > 0.1);
    wg.set_parameters({110.f, 1.5f, 0.65f, 0.5f});
    wg.reset();
    wg.trigger(Exciter::Strike);
    energy = 0.;
    double second_energy = 0.;
    for (int i = 0; i < 5000; ++i) {
        const auto y = wg.process();
        energy += y.a * y.a;
        second_energy += y.b * y.b;
    }
    assert(energy > 0.01 && second_energy > 0.001);
    for (int i = 0; i < 96000; ++i) {
        if (i % 997 == 0) {
            wg.set_parameters({30.f + static_cast<float>(i % 8000), 20.f,
                            static_cast<float>(i % 100) * 0.01f, 0.99f});
            wg.trigger(Exciter::Strike);
        }
        const auto y = wg.process(static_cast<float>(0.1 * std::sin(i * 0.1)));
        assert(std::isfinite(y.a) && std::isfinite(y.b));
        assert(std::abs(y.a) < 100.f && std::abs(y.b) < 100.f);
    }
    const float nan = std::numeric_limits<float>::quiet_NaN();
    wg.set_parameters({nan, nan, nan, nan});
    wg.reset();
    wg.trigger(Exciter::Pluck, nan);
    auto y = wg.process(nan);
    assert(y.a == 0.f && y.b == 0.f);
    wg.set_parameters({1.f, 1.f, 1.f, 0.3f});
    assert(wg.nominal_pitch_hz() > 20.f);
    wg.reset();
    for (int i = 0; i < 1000; ++i) {
        y = wg.process();
        assert(y.a == 0.f && y.b == 0.f);
    }
}
int main() {
    std::printf("Waveguide<4096> state: %zu bytes\n", sizeof(Waveguide<>));
    for (float fs : {48000.f, 96000.f}) {
        for (auto type : {Boundary::String, Boundary::ClosedOpenTube}) {
            for (float pitch : {55.f, 110.f, 440.f, 880.f}) {
                test_pitch(fs, type, pitch);
            }
        }
    }
    test_decay();
    test_controls();
    std::puts("All waveguide tests passed.");
}
