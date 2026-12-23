#pragma once

#include <resona/math.h>
#include <stdint.h>

namespace momentary_fx {

// Single-sideband (SSB) Frequency Shifter:
// Olli Niemitalo 2x4-stage allpass Hilbert pair + quadrature oscillator
// with smooth Rise/Return frequency ramp and soft-limited Feedback.
class FreqShifter {
public:
    void reset(float sample_rate) {
        rate_ = sample_rate > 0.0f ? sample_rate : 48000.0f;
        fade_step_ = 1.0f / (rate_ * 0.005f);
        env_ = 0.0f;
        wet_ = 0.0f;
        osc_c_ = 1.0f;
        osc_s_ = 0.0f;
        fb_state_ = 0.0f;
        dc_x_ = 0.0f;
        dc_y_ = 0.0f;
        delay_i_ = 0.0f;
        for (int i = 0; i < 4; ++i) {
            ax1_[i] = ax2_[i] = ay1_[i] = ay2_[i] = 0.0f;
            bx1_[i] = bx2_[i] = by1_[i] = by2_[i] = 0.0f;
        }
        // ~15 Hz DC blocker on feedback loop.
        const float wc = 2.0f * RESONA_PI * 15.0f / rate_;
        dc_a_ = 1.0f / (1.0f + wc);
        configure(120.0f, 150.0f, 150.0f, 20.0f, 100.0f);
    }

    void configure(float shift_hz, float rise_ms, float return_ms,
                   float feedback_percent, float mix_percent) {
        shift_hz_ = clampf(shift_hz, -1000.0f, 1000.0f);
        const float r_ms = clampf(rise_ms, 10.0f, 2000.0f);
        const float f_ms = clampf(return_ms, 10.0f, 2000.0f);
        rise_step_ = 1000.0f / (rate_ * r_ms);
        return_step_ = 1000.0f / (rate_ * f_ms);
        fb_gain_ = clampf(feedback_percent, 0.0f, 95.0f) * 0.01f;
        mix_ = clampf(mix_percent, 0.0f, 100.0f) * 0.01f;
    }

    float position() const { return env_; }

    float process(float input, bool active) {
        if (!(input >= -8.0f && input <= 8.0f)) {
            input = (input != input) ? 0.0f : (input < 0.0f ? -8.0f : 8.0f);
        }

        // Smooth Rise/Return ramp.
        if (active) {
            env_ += rise_step_;
            if (env_ > 1.0f) env_ = 1.0f;
        } else {
            env_ -= return_step_;
            if (env_ < 0.0f) env_ = 0.0f;
        }

        // Smooth 5ms wet/dry crossfade.
        if (active || env_ > 0.0f) {
            wet_ += fade_step_;
            if (wet_ > 1.0f) wet_ = 1.0f;
        } else {
            wet_ -= fade_step_;
            if (wet_ < 0.0f) wet_ = 0.0f;
        }

        // Feedback injection with DC blocking and soft limiting.
        const float fb_dc = dc_a_ * (dc_y_ + fb_state_ - dc_x_);
        dc_x_ = fb_state_;
        dc_y_ = flush_denormal(fb_dc);
        const float fb_limited = fast_tanh(dc_y_ * 1.15f) * 0.87f;
        const float x = input + fb_limited * (fb_gain_ * wet_);

        // 4-stage allpass Hilbert pair (Olli Niemitalo coefficients).
        static constexpr float kA[4] = {
            0.6923878f,
            0.9360654322959f,
            0.9882295226860f,
            0.9987488452737f
        };
        static constexpr float kB[4] = {
            0.4021921162426f,
            0.8561710882420f,
            0.9722909545651f,
            0.9952884791278f
        };

        float a = x;
        float b = x;
        for (int i = 0; i < 4; ++i) {
            const float ya = flush_denormal(kA[i] * (ay2_[i] - a) + ax2_[i]);
            ax2_[i] = ax1_[i];
            ax1_[i] = a;
            ay2_[i] = ay1_[i];
            ay1_[i] = ya;
            a = ya;

            const float yb = flush_denormal(kB[i] * (by2_[i] - b) + bx2_[i]);
            bx2_[i] = bx1_[i];
            bx1_[i] = b;
            by2_[i] = by1_[i];
            by1_[i] = yb;
            b = yb;
        }

        // Path A gets an extra 1-sample delay to align phase at 90 degrees with Path B.
        const float in_phase = delay_i_;
        delay_i_ = a;
        const float quad_phase = b;

        // Quadrature oscillator using fast small-angle Taylor step (|w| <= 0.14 rad).
        const float current_hz = shift_hz_ * env_;
        const float w = (2.0f * RESONA_PI * current_hz) / rate_;
        const float w2 = w * w;
        const float sin_d = w * (1.0f - w2 * (0.16666667f - w2 * 0.008333333f));
        const float cos_d = 1.0f - w2 * (0.5f - w2 * 0.041666667f);

        const float next_c = osc_c_ * cos_d - osc_s_ * sin_d;
        const float next_s = osc_s_ * cos_d + osc_c_ * sin_d;
        // Fast amplitude renormalization to prevent drift.
        const float norm = 0.5f * (3.0f - (next_c * next_c + next_s * next_s));
        osc_c_ = next_c * norm;
        osc_s_ = next_s * norm;

        // SSB frequency shift: +shift_hz shifts spectrum up, -shift_hz shifts down.
        const float shifted = in_phase * osc_c_ + quad_phase * osc_s_;
        fb_state_ = clampf(shifted, -4.0f, 4.0f);

        const float mix = wet_ * mix_;
        if (mix <= 0.0f) return input;
        const float out = input + mix * (shifted - input);
        return clampf(out, -8.0f, 8.0f);
    }

private:
    static float clampf(float x, float lo, float hi) {
        return x < lo ? lo : (x > hi ? hi : x);
    }
    static float flush_denormal(float x) {
        return (x > -1.0e-18f && x < 1.0e-18f) ? 0.0f : x;
    }
    static float fast_tanh(float x) {
        if (x > 3.0f) return 1.0f;
        if (x < -3.0f) return -1.0f;
        const float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }

    float ax1_[4]{}, ax2_[4]{}, ay1_[4]{}, ay2_[4]{};
    float bx1_[4]{}, bx2_[4]{}, by1_[4]{}, by2_[4]{};
    float delay_i_ = 0.0f;

    float rate_ = 48000.0f;
    float fade_step_ = 1.0f / 240.0f;
    float shift_hz_ = 120.0f;
    float rise_step_ = 1.0f / 7200.0f;
    float return_step_ = 1.0f / 7200.0f;
    float fb_gain_ = 0.2f;
    float mix_ = 1.0f;
    float dc_a_ = 0.998f;

    float env_ = 0.0f;
    float wet_ = 0.0f;
    float osc_c_ = 1.0f;
    float osc_s_ = 0.0f;
    float fb_state_ = 0.0f;
    float dc_x_ = 0.0f;
    float dc_y_ = 0.0f;
};

} // namespace momentary_fx
