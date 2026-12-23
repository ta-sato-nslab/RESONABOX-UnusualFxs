#pragma once

#include <resona/math.h>
#include <stdint.h>

namespace momentary_fx {

// Amp-like acoustic feedback model:
// 3 mutually prime short delay lines (FDN) + in-loop HPF (Low Cut) + LPF (Tone)
// + soft-clip saturation (Drive) + input-gated AGC so silence never howls.
class Feedbacker {
public:
    void reset(float sample_rate) {
        rate_ = sample_rate > 0.0f ? sample_rate : 48000.0f;
        fade_step_ = 1.0f / (rate_ * 0.005f);
        env_ = 0.0f;
        wet_ = 0.0f;
        in_env_ = 0.0f;
        loop_env_ = 0.0f;
        for (int i = 0; i < 3; ++i) {
            write_[i] = 0;
            hpf_x_[i] = 0.0f;
            hpf_y_[i] = 0.0f;
            lpf_y_[i] = 0.0f;
            for (int j = 0; j < kDelayCapacity; ++j) {
                delay_[i][j] = 0.0f;
            }
        }
        for (int i = 0; i < 2; ++i) {
            ap_write_[i] = 0;
            for (int j = 0; j < kApCapacity; ++j) {
                ap_buf_[i][j] = 0.0f;
            }
        }
        // Mutually prime delay lengths scaled to sample rate (~2.73ms, 4.10ms, 5.90ms).
        const float scale = rate_ / 48000.0f;
        base_len_[0] = clamp_len(static_cast<int>(131.0f * scale + 0.5f));
        base_len_[1] = clamp_len(static_cast<int>(197.0f * scale + 0.5f));
        base_len_[2] = clamp_len(static_cast<int>(283.0f * scale + 0.5f));
        ap_len_[0] = clamp_ap_len(static_cast<int>(29.0f * scale + 0.5f));
        ap_len_[1] = clamp_ap_len(static_cast<int>(53.0f * scale + 0.5f));

        // Envelope follower coefficients (~10ms attack / 600ms release for input,
        // ~5ms attack / 120ms release for loop AGC).
        in_atk_ = 1.0f - resona_expf(-1.0f / (rate_ * 0.010f));
        in_rel_ = 1.0f - resona_expf(-1.0f / (rate_ * 0.600f));
        loop_atk_ = 1.0f - resona_expf(-1.0f / (rate_ * 0.005f));
        loop_rel_ = 1.0f - resona_expf(-1.0f / (rate_ * 0.120f));

        configure(80.0f, 55.0f, 160.0f, 50.0f, 3000.0f, 50.0f, 100.0f);
    }

    void configure(float feedback_percent, float tone_percent, float low_cut_hz,
                   float drive_percent, float rise_ms, float return_ms,
                   float mix_percent) {
        const float fb = clampf(feedback_percent, 0.0f, 100.0f) * 0.01f;
        const float tone = clampf(tone_percent, 0.0f, 100.0f) * 0.01f;
        const float lc = clampf(low_cut_hz, 80.0f, 600.0f);
        const float drv = clampf(drive_percent, 0.0f, 100.0f) * 0.01f;
        const float r_ms = clampf(rise_ms, 50.0f, 10000.0f);
        const float f_ms = clampf(return_ms, 50.0f, 2000.0f);
        mix_ = clampf(mix_percent, 0.0f, 100.0f) * 0.01f;

        // Feedback gain range:
        //   0%   -> ~0.65 (subtle warm resonance)
        //   60%  -> ~1.12 (self-sustaining bloom in passband)
        //   100% -> ~1.43 (aggressive amp feedback)
        fb_gain_ = 0.65f + 0.78f * fb;
        drive_gain_ = 1.0f + 2.4f * drv;
        drive_makeup_ = 1.0f / (0.70f + 0.30f * drive_gain_);

        // 1-pole HPF coefficient for Low Cut.
        const float wc_hp = 2.0f * RESONA_PI * lc / rate_;
        hpf_a_ = 1.0f / (1.0f + wc_hp);

        // 1-pole LPF cutoff mapped exponentially from 800 Hz to 7500 Hz via Tone.
        const float lpf_hz = 800.0f * resona_exp2f(tone * 3.2288f);
        const float wc_lp = 2.0f * RESONA_PI * lpf_hz / rate_;
        lpf_a_ = wc_lp / (1.0f + wc_lp);

        // Slightly shift effective delay lengths with Tone for brighter/darker harmonic bloom.
        const float len_mult = 1.15f - 0.30f * tone;
        for (int i = 0; i < 3; ++i) {
            len_[i] = clamp_len(static_cast<int>(base_len_[i] * len_mult + 0.5f));
        }

        rise_step_ = 1000.0f / (rate_ * r_ms);
        return_step_ = 1000.0f / (rate_ * f_ms);
    }

    float envelope() const { return env_; }

    float process(float input, bool active) {
        if (!(input >= -8.0f && input <= 8.0f)) {
            input = (input != input) ? 0.0f : (input < 0.0f ? -8.0f : 8.0f);
        }

        // Update Rise/Return envelope.
        if (active) {
            env_ += rise_step_;
            if (env_ > 1.0f) env_ = 1.0f;
        } else {
            env_ -= return_step_;
            if (env_ < 0.0f) env_ = 0.0f;
        }

        // Smooth 5ms wet/dry crossfade to avoid clicks.
        if (active || env_ > 0.0f) {
            wet_ += fade_step_;
            if (wet_ > 1.0f) wet_ = 1.0f;
        } else {
            wet_ -= fade_step_;
            if (wet_ < 0.0f) wet_ = 0.0f;
        }

        // Track input level for safe silence gating.
        const float abs_in = resona_fabsf(input);
        in_env_ += (abs_in > in_env_ ? in_atk_ : in_rel_) * (abs_in - in_env_);
        if (in_env_ < 1.0e-12f) in_env_ = 0.0f;

        if (wet_ <= 0.0f) {
            // Gently clear delay & diffuser energy while inactive so next engagement blooms cleanly.
            for (int i = 0; i < 3; ++i) {
                delay_[i][write_[i]] = 0.0f;
                write_[i] = (write_[i] + 1) & kDelayMask;
                hpf_x_[i] = 0.0f;
                hpf_y_[i] = 0.0f;
                lpf_y_[i] = 0.0f;
            }
            for (int i = 0; i < 2; ++i) {
                ap_buf_[i][ap_write_[i]] = 0.0f;
                ap_write_[i] = (ap_write_[i] + 1) & kApMask;
            }
            loop_env_ *= 0.99f;
            return input;
        }

        // Read 3 delay lines.
        float d[3];
        for (int i = 0; i < 3; ++i) {
            const int r = (write_[i] - len_[i]) & kDelayMask;
            d[i] = delay_[i][r];
        }

        // Track loop amplitude for soft AGC self-limiting.
        const float loop_mag = (resona_fabsf(d[0]) + resona_fabsf(d[1]) + resona_fabsf(d[2])) * 0.3333333f;
        loop_env_ += (loop_mag > loop_env_ ? loop_atk_ : loop_rel_) * (loop_mag - loop_env_);
        if (loop_env_ < 1.0e-12f) loop_env_ = 0.0f;

        // Energy-latched silence guard: suppress self-oscillation only when BOTH
        // input and loop are at the silence floor, so real guitar notes latch and
        // sustain indefinitely after the dry string decays, while pure silence stays quiet.
        const float energy = in_env_ > loop_env_ ? in_env_ : loop_env_;
        float gate = energy * 2000.0f;
        if (gate > 1.0f) gate = 1.0f;
        // Catch & sustain loop energy immediately on ON while env_ swells audible bloom over Rise.
        const float loop_catch = active ? (0.94f + 0.06f * env_) : (0.55f + 0.45f * env_);
        const float eff_fb = fb_gain_ * loop_catch * (0.45f + 0.55f * gate) / (1.0f + 0.16f * loop_env_);

        // 2-stage short Schroeder Allpass Diffuser smears pick transients & FDN pulses
        // into a continuous, seamless amp-like bloom without audible repeat boundaries.
        const float raw_householder = 0.6666667f * (d[0] + d[1] + d[2]);
        const float diffused_bus = diffuse(raw_householder + input * 0.35f);
        const float householder = diffused_bus - input * 0.35f;
        float wet_sum = 0.0f;

        for (int i = 0; i < 3; ++i) {
            float s = householder - d[i];

            // In-loop 1-pole HPF (Low Cut).
            const float hp = hpf_a_ * (hpf_y_[i] + s - hpf_x_[i]);
            hpf_x_[i] = s;
            hpf_y_[i] = flush_denormal(hp);

            // In-loop 1-pole LPF (Tone).
            lpf_y_[i] = flush_denormal(lpf_y_[i] + lpf_a_ * (hpf_y_[i] - lpf_y_[i]));

            // Soft-clipping amp saturation (Drive).
            const float sat = fast_tanh(lpf_y_[i] * drive_gain_) * drive_makeup_;

            // Inject diffused input + feedback back into delay line.
            const float next = flush_denormal(diffused_bus * 0.12f + input * 0.33f + sat * eff_fb);
            delay_[i][write_[i]] = clampf(next, -4.0f, 4.0f);
            write_[i] = (write_[i] + 1) & kDelayMask;

            wet_sum += sat;
        }

        // Parallel-biased Mix: swell feedback bloom on top without hollowing out dry guitar core.
        const float fb_out = fast_tanh(wet_sum * 0.42f) * 0.85f;
        const float blend = wet_ * mix_ * env_;
        float out = input * (1.0f - 0.30f * blend) + fb_out * blend;
        return clampf(out, -8.0f, 8.0f);
    }

private:
    static constexpr int kDelayCapacity = 1024;
    static constexpr int kDelayMask = kDelayCapacity - 1;
    static constexpr int kApCapacity = 128;
    static constexpr int kApMask = kApCapacity - 1;

    static float clampf(float x, float lo, float hi) {
        return x < lo ? lo : (x > hi ? hi : x);
    }
    static int clamp_len(int n) {
        return n < 16 ? 16 : (n > kDelayCapacity - 4 ? kDelayCapacity - 4 : n);
    }
    static int clamp_ap_len(int n) {
        return n < 7 ? 7 : (n > kApCapacity - 4 ? kApCapacity - 4 : n);
    }
    float diffuse(float x) {
        constexpr float kApG = 0.55f;
        float s = x;
        for (int i = 0; i < 2; ++i) {
            const int r = (ap_write_[i] - ap_len_[i]) & kApMask;
            const float delayed = ap_buf_[i][r];
            const float v = flush_denormal(s + kApG * delayed);
            ap_buf_[i][ap_write_[i]] = clampf(v, -4.0f, 4.0f);
            ap_write_[i] = (ap_write_[i] + 1) & kApMask;
            s = delayed - kApG * v;
        }
        return s;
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

    float delay_[3][kDelayCapacity]{};
    int write_[3]{};
    int base_len_[3]{131, 197, 283};
    int len_[3]{131, 197, 283};
    float ap_buf_[2][kApCapacity]{};
    int ap_write_[2]{};
    int ap_len_[2]{29, 53};
    float hpf_x_[3]{};
    float hpf_y_[3]{};
    float lpf_y_[3]{};

    float rate_ = 48000.0f;
    float fade_step_ = 1.0f / 240.0f;
    float rise_step_ = 1.0f / 28800.0f;
    float return_step_ = 1.0f / 16800.0f;
    float fb_gain_ = 0.75f;
    float drive_gain_ = 3.0f;
    float drive_makeup_ = 0.8f;
    float hpf_a_ = 0.98f;
    float lpf_a_ = 0.25f;
    float mix_ = 0.75f;

    float in_atk_ = 0.002f;
    float in_rel_ = 0.00003f;
    float loop_atk_ = 0.004f;
    float loop_rel_ = 0.0002f;

    float env_ = 0.0f;
    float wet_ = 0.0f;
    float in_env_ = 0.0f;
    float loop_env_ = 0.0f;
};

} // namespace momentary_fx
