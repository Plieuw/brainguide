#pragma once

// SPDX-License-Identifier: GPL-3.0-only
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace brainguide {

enum class Boundary { String, ClosedOpenTube };
enum class Exciter { Pluck, Strike };

struct Parameters {
    float pitch_hz = 110.0f;
    float decay_seconds = 1.5f; // nominal low-frequency T60
    float brightness = 0.65f;
    float pickup = 0.28f;       // normalized unfolded-loop tap
};

struct Stereo { float a; float b; };

// Reduced digital waveguide: a single unfolded round-trip propagation
// line. Reflection sign selects the periodic or antiperiodic boundary.
// Not a complete acoustic instrument or a hardware I/O adapter.
template <std::size_t Capacity = 4096>
class Waveguide {
    static_assert(Capacity >= 64 && (Capacity & (Capacity - 1)) == 0,
                  "Capacity must be a power of two");
public:
    explicit Waveguide(float sample_rate = 96000.0f)
        : fs_(std::clamp(finite_or(sample_rate, 96000.f), 8000.f, 192000.f)),
          smoothing_(1.f - std::exp(-1.f / (0.005f * fs_))),
          dc_pole_(std::exp(-6.28318530718f * 8.f / fs_)) {
        set_parameters(Parameters{});
        reset();
    }

    // Call at control rate, not every audio sample. Delay, gain and tone
    // are smoothed in process(); the pitch range depends on capacity.
    void set_parameters(const Parameters& p) {
        const float factor = boundary_ == Boundary::String ? 1.f : 2.f;
        const float period = fs_ / (factor *
            std::clamp(finite_or(p.pitch_hz, 110.f), 1.f, fs_ / 8.f));
        const float loss = 0.5f * (1.f - std::clamp(finite_or(p.brightness, 0.65f), 0.f, 1.f));
        target_delay_ = std::clamp(period - loss, 4.f, static_cast<float>(Capacity - 3));
        target_loss_ = loss;
        const float t60 = std::clamp(finite_or(p.decay_seconds, 1.5f), 0.03f, 20.f);
        target_gain_ = std::min(0.99995f,
            std::exp(-6.907755279f * (target_delay_ + loss) / (fs_ * t60)));
        target_pickup_ = std::clamp(finite_or(p.pickup, 0.28f), 0.05f, 0.95f);
        params_ = p;
    }

    // Boundary changes deliberately clear the resonant state.
    // Use between notes, never in the sample-processing callback.
    void set_boundary(Boundary boundary) {
        if (boundary != boundary_) {
            boundary_ = boundary;
            set_parameters(params_);
            reset();
        }
    }

    void reset() {
        line_.fill(0.f);
        write_ = 0;
        previous_return_ = 0.f;
        previous_input_ = 0.f;
        previous_hp_ = 0.f;
        delay_ = target_delay_;
        loss_ = target_loss_;
        gain_ = target_gain_;
        pickup_ = target_pickup_;
        burst_remaining_ = 0;
        burst_total_ = 1;
    }

    // A repeatable short noise exciter. Existing resonant energy survives.
    void trigger(Exciter type, float strength = 0.7f) {
        const float duration = type == Exciter::Pluck ? 0.80f : 0.12f;
        const float max_duration = fs_ * (type == Exciter::Pluck ? 0.025f : 0.004f);
        burst_total_ = static_cast<unsigned>(std::clamp(
            target_delay_ * duration, 4.f, max_duration));
        burst_remaining_ = burst_total_;
        burst_strength_ = std::clamp(finite_or(strength, 0.f), 0.f, 1.f);
    }

    // External signal is normalized audio, not voltage. No allocation,
    // trig, exponentials, modulo division or bulk buffer clears here.
    Stereo process(float external = 0.f) {
        delay_ += smoothing_ * (target_delay_ - delay_);
        loss_ += smoothing_ * (target_loss_ - loss_);
        gain_ += smoothing_ * (target_gain_ - gain_);
        pickup_ += smoothing_ * (target_pickup_ - pickup_);

        float excitation = std::clamp(finite_or(external, 0.f), -1.f, 1.f);
        if (burst_remaining_) {
            const float envelope = static_cast<float>(burst_remaining_) /
                                   static_cast<float>(burst_total_);
            excitation += burst_strength_ * envelope * noise();
            --burst_remaining_;
        }
        // DC cancellation on the injection path, not inside the feedback loop.
        const float hp = excitation - previous_input_ + dc_pole_ * previous_hp_;
        previous_input_ = excitation;
        previous_hp_ = hp;

        const float returned = read(delay_);
        const float filtered = (1.f - loss_) * returned + loss_ * previous_return_;
        previous_return_ = returned;
        const float sign = boundary_ == Boundary::String ? 1.f : -1.f;
        const float a = returned;
        const float b = 0.65f * read(delay_ * pickup_) -
                        0.35f * read(delay_ * (1.f - pickup_));
        line_[write_] = 0.5f * hp + sign * gain_ * filtered;
        write_ = (write_ + 1) & (Capacity - 1);
        return {a, b};
    }

    float nominal_pitch_hz() const {
        return fs_ / ((boundary_ == Boundary::String ? 1.f : 2.f) *
                      (target_delay_ + target_loss_));
    }

private:
    static float finite_or(float value, float fallback) {
        return std::isfinite(value) ? value : fallback;
    }
    float read(float delay) const {
        delay = std::clamp(delay, 1.f, static_cast<float>(Capacity - 2));
        const auto whole = static_cast<std::size_t>(delay);
        const float frac = delay - static_cast<float>(whole);
        const float a = line_[(write_ - whole) & (Capacity - 1)];
        const float b = line_[(write_ - whole - 1) & (Capacity - 1)];
        return a + frac * (b - a);
    }
    float noise() {
        rng_ ^= rng_ << 13;
        rng_ ^= rng_ >> 17;
        rng_ ^= rng_ << 5;
        return static_cast<float>(rng_ >> 8) * (2.f / 16777216.f) - 1.f;
    }

    std::array<float, Capacity> line_{};
    std::size_t write_ = 0;
    float fs_, smoothing_, dc_pole_;
    Boundary boundary_ = Boundary::String;
    Parameters params_{};
    float target_delay_ = 4.f, target_loss_ = 0.f;
    float target_gain_ = 0.f, target_pickup_ = 0.28f;
    float delay_ = 4.f, loss_ = 0.f, gain_ = 0.f, pickup_ = 0.28f;
    float previous_return_ = 0.f, previous_input_ = 0.f, previous_hp_ = 0.f;
    std::uint32_t rng_ = 0xb61d2349u;
    unsigned burst_remaining_ = 0, burst_total_ = 1;
    float burst_strength_ = 0.f;
};
} // namespace brainguide
