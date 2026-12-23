#pragma once

#include <resona/math.h>
#include <stdint.h>

namespace momentary_fx {

// Retrorizer: Radio Voice / Lo-Fi + Built-in Tape Warble & Dropouts.
// Real-time safe, header-only, no heap allocations, NaN-safe.
class Retrorizer {
public:
    static constexpr int kBandWide = 0;
    static constexpr int kBandRadio = 1;
    static constexpr int kBandPhone = 2;
    static constexpr int kBandLoFi = 3;

    float progress() const { return wet_; }

    void reset(float sample_rate) {
        sample_rate_ = sample_rate > 0.0f ? sample_rate : 48000.0f;
        fade_step_ = 1.0f / (sample_rate_ * 0.005f); // 5 ms fast ON/OFF crossfade
        off_step_ = fade_step_;
        wet_ = 0.0f;

        hpf_.reset();
        lpf_.reset();
        peak_.reset();

        hold_sample_ = 0.0f;
        hold_phase_ = 0.0f;

        for (int i = 0; i < kDelayCapacity; ++i) {
            delay_buf_[i] = 0.0f;
        }
        delay_write_ = 0;
        wow_phase_ = 0.0f;
        flutter_phase_ = 0.25f;

        rng_state_ = 0x9E3779B9u;
        drop_env_ = 1.0f;
        drop_target_ = 1.0f;
        drop_step_ = 0.0f;
        drop_timer_ = 0;
        drop_state_ = 0;

        dc_x1_ = 0.0f;
        dc_y1_ = 0.0f;

        update_derived();
    }

    void configure(int band, float low_cut_hz, float high_cut_hz,
                   float drive_percent, float crush_percent,
                   float warble_depth_percent, float warble_rate_hz,
                   float dropout_percent, float mix_percent,
                   float off_time_ms = 0.0f) {
        band_ = clamp_int(band, 0, 3);
        low_cut_hz_ = clamp_f(low_cut_hz, 60.0f, 1200.0f);
        high_cut_hz_ = clamp_f(high_cut_hz, 800.0f, 12000.0f);
        if (high_cut_hz_ < low_cut_hz_ + 100.0f) {
            high_cut_hz_ = low_cut_hz_ + 100.0f;
        }
        drive_ = clamp_f(drive_percent, 0.0f, 100.0f) * 0.01f;
        crush_ = clamp_f(crush_percent, 0.0f, 100.0f) * 0.01f;
        warble_depth_ = clamp_f(warble_depth_percent, 0.0f, 100.0f) * 0.01f;
        warble_rate_hz_ = clamp_f(warble_rate_hz, 0.2f, 8.0f);
        dropout_ = clamp_f(dropout_percent, 0.0f, 100.0f) * 0.01f;
        mix_ = clamp_f(mix_percent, 0.0f, 100.0f) * 0.01f;
        off_time_ms_ = clamp_f(off_time_ms, 0.0f, 20000.0f);
        update_derived();
    }

    float process(float input, bool active) {
        const float dry = sanitize(input);

        if (active) {
            wet_ += fade_step_;
            if (wet_ > 1.0f) wet_ = 1.0f;
        } else {
            wet_ -= off_step_;
            if (wet_ < 0.0f) wet_ = 0.0f;
        }

        const float eff_mix = wet_ * mix_;
        if (eff_mix <= 0.0f) {
            // Keep delay line primed with dry signal so activating warble never clicks.
            delay_buf_[delay_write_] = dry;
            delay_write_ = (delay_write_ + 1) & kDelayMask;
            return dry;
        }

        float x = dry;

        // 1. Clean 2-pole SVF HPF (Low Cut) + 2-pole SVF LPF (High Cut)
        x = hpf_.process_hp(x);
        x = lpf_.process_lp(x);

        // 2. Band preset character (resonant mid-band / lo-fi shaping)
        if (band_ != kBandWide) {
            const float bp = peak_.process_bp(x);
            x = x * band_dry_gain_ + bp * band_bp_gain_;
        }

        // 3. Asymmetric soft tanh saturation + makeup gain
        if (drive_ > 0.001f) {
            const float driven = x * drive_gain_ + drive_bias_;
            const float sat = fast_tanh(driven) - drive_bias_offset_;
            // Gentle 1-pole DC blocker to remove any residual asymmetric DC shift
            const float dc_y = sat - dc_x1_ + 0.995f * dc_y1_;
            dc_x1_ = sat;
            dc_y1_ = dc_y;
            x = dc_y * drive_makeup_;
        }

        // 4. Sample-rate reduction (sample-and-hold) + bit-depth quantization
        if (crush_ > 0.001f) {
            hold_phase_ += 1.0f;
            if (hold_phase_ >= hold_period_) {
                hold_phase_ -= hold_period_;
                float q = x;
                if (quant_steps_ > 0.0f) {
                    const float scaled = q * quant_steps_;
                    const int qi = static_cast<int>(scaled + (scaled >= 0.0f ? 0.5f : -0.5f));
                    q = float(qi) * quant_inv_steps_;
                }
                hold_sample_ = q;
            }
            x = hold_sample_;
        }

        // 5. Built-in Tape Warble: dual-LFO (wow + flutter) fractional delay line
        delay_buf_[delay_write_] = x;
        if (warble_depth_ > 0.001f) {
            wow_phase_ += wow_inc_;
            if (wow_phase_ >= 1.0f) wow_phase_ -= 1.0f;
            flutter_phase_ += flutter_inc_;
            if (flutter_phase_ >= 1.0f) flutter_phase_ -= 1.0f;

            const float lfo = 0.72f * fast_sine(wow_phase_)
                            + 0.28f * fast_sine(flutter_phase_);
            // Base delay ~7.5 ms, modulated up to +/- 5.5 ms (stays within [2 ms, 13 ms]).
            const float delay_samples = warble_base_samples_ + lfo * warble_mod_samples_;
            x = read_delay_hermite(delay_samples);
        }
        delay_write_ = (delay_write_ + 1) & kDelayMask;

        // 6. Deterministic smooth tape/radio dropout dips (never harsh clicks)
        if (dropout_ > 0.001f) {
            x *= process_dropout();
        }

        const float out = dry + eff_mix * (x - dry);
        return sanitize(out);
    }

private:
    static constexpr int kDelayCapacity = 1024; // ~21.3 ms at 48 kHz
    static constexpr int kDelayMask = kDelayCapacity - 1;
    static constexpr float kMaxAmp = 8.0f;

    // Cytomic / TPT 2-pole State Variable Filter (unconditionally stable).
    struct Svf {
        float g = 0.1f;
        float k = 1.41421356f;
        float a1 = 0.8f;
        float a2 = 0.08f;
        float a3 = 0.008f;
        float ic1eq = 0.0f;
        float ic2eq = 0.0f;

        void reset() {
            ic1eq = 0.0f;
            ic2eq = 0.0f;
        }

        void set(float fc_hz, float q, float fs) {
            float fc = fc_hz;
            const float max_fc = fs * 0.42f;
            if (fc < 20.0f) fc = 20.0f;
            if (fc > max_fc) fc = max_fc;
            const float w = RESONA_PI * (fc / fs);
            const float s = resona_sinf(w);
            const float c = resona_cosf(w);
            g = (c > 1.0e-4f) ? (s / c) : 100.0f;
            k = 1.0f / (q > 0.2f ? q : 0.2f);
            a1 = 1.0f / (1.0f + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
        }

        float process_lp(float v0) {
            const float v3 = v0 - ic2eq;
            const float v1 = a1 * ic1eq + a2 * v3;
            const float v2 = ic2eq + a2 * ic1eq + a3 * v3;
            ic1eq = 2.0f * v1 - ic1eq;
            ic2eq = 2.0f * v2 - ic2eq;
            return v2;
        }

        float process_bp(float v0) {
            const float v3 = v0 - ic2eq;
            const float v1 = a1 * ic1eq + a2 * v3;
            const float v2 = ic2eq + a2 * ic1eq + a3 * v3;
            ic1eq = 2.0f * v1 - ic1eq;
            ic2eq = 2.0f * v2 - ic2eq;
            return v1;
        }

        float process_hp(float v0) {
            const float v3 = v0 - ic2eq;
            const float v1 = a1 * ic1eq + a2 * v3;
            const float v2 = ic2eq + a2 * ic1eq + a3 * v3;
            ic1eq = 2.0f * v1 - ic1eq;
            ic2eq = 2.0f * v2 - ic2eq;
            return v0 - k * v1 - v2;
        }
    };

    static int clamp_int(int v, int lo, int hi) {
        return v < lo ? lo : (v > hi ? hi : v);
    }

    static float clamp_f(float v, float lo, float hi) {
        if (!(v >= lo)) return lo;
        return v > hi ? hi : v;
    }

    static float sanitize(float x) {
        if (!(x >= -kMaxAmp && x <= kMaxAmp)) {
            return (x != x) ? 0.0f : (x < 0.0f ? -kMaxAmp : kMaxAmp);
        }
        return x;
    }

    // Fast C1-continuous Padé rational tanh approximation.
    static float fast_tanh(float x) {
        if (x >= 3.0f) return 1.0f;
        if (x <= -3.0f) return -1.0f;
        const float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }

    // Fast smooth sine approximation for phase in [0, 1).
    static float fast_sine(float phase) {
        // Map [0, 1) -> [-1, 1)
        const float x = phase * 2.0f - 1.0f;
        const float abs_x = x < 0.0f ? -x : x;
        const float y = 4.0f * x * (1.0f - abs_x);
        const float abs_y = y < 0.0f ? -y : y;
        return 0.225f * (y * abs_y - y) + y;
    }

    // Deterministic xorshift32 PRNG returning [0, 1].
    float next_unipolar() {
        uint32_t x = rng_state_;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        rng_state_ = x ? x : 0x9E3779B9u;
        return float(rng_state_ >> 8) * (1.0f / 16777215.0f);
    }

    float read_delay_hermite(float delay_samples) const {
        if (delay_samples < 2.0f) delay_samples = 2.0f;
        const float max_d = float(kDelayCapacity - 4);
        if (delay_samples > max_d) delay_samples = max_d;

        const int i0 = static_cast<int>(delay_samples);
        const float t = delay_samples - float(i0);

        const float y_m1 = delay_buf_[(delay_write_ - i0 + 1) & kDelayMask];
        const float y_0  = delay_buf_[(delay_write_ - i0)     & kDelayMask];
        const float y_1  = delay_buf_[(delay_write_ - i0 - 1) & kDelayMask];
        const float y_2  = delay_buf_[(delay_write_ - i0 - 2) & kDelayMask];

        const float c0 = y_0;
        const float c1 = 0.5f * (y_1 - y_m1);
        const float c2 = y_m1 - 2.5f * y_0 + 2.0f * y_1 - 0.5f * y_2;
        const float c3 = 0.5f * (y_2 - y_m1) + 1.5f * (y_0 - y_1);
        return ((c3 * t + c2) * t + c1) * t + c0;
    }

    float process_dropout() {
        if (drop_state_ == 0) {
            // Waiting for next dropout event
            if (drop_timer_ > 0) {
                --drop_timer_;
            } else {
                // Schedule a smooth dip
                drop_state_ = 1;
                // Dip depth scales with dropout_: subtle at low, deeper at high (floor >= 0.15)
                const float depth = dropout_ * (0.35f + 0.50f * next_unipolar());
                drop_target_ = 1.0f - depth;
                if (drop_target_ < 0.15f) drop_target_ = 0.15f;
                const float ramp_ms = 12.0f + 20.0f * next_unipolar();
                const float ramp_samples = sample_rate_ * (ramp_ms * 0.001f);
                drop_step_ = (1.0f - drop_target_) / (ramp_samples > 1.0f ? ramp_samples : 1.0f);
            }
        } else if (drop_state_ == 1) {
            // Ramping down smoothly
            drop_env_ -= drop_step_;
            if (drop_env_ <= drop_target_) {
                drop_env_ = drop_target_;
                drop_state_ = 2;
                const float hold_ms = 5.0f + 25.0f * next_unipolar();
                drop_timer_ = static_cast<int>(sample_rate_ * (hold_ms * 0.001f));
            }
        } else if (drop_state_ == 2) {
            // Brief hold at dipped level
            if (drop_timer_ > 0) {
                --drop_timer_;
            } else {
                drop_state_ = 3;
                const float rec_ms = 15.0f + 30.0f * next_unipolar();
                const float rec_samples = sample_rate_ * (rec_ms * 0.001f);
                drop_step_ = (1.0f - drop_env_) / (rec_samples > 1.0f ? rec_samples : 1.0f);
            }
        } else {
            // Ramping back up smoothly to 1.0
            drop_env_ += drop_step_;
            if (drop_env_ >= 1.0f) {
                drop_env_ = 1.0f;
                drop_state_ = 0;
                // Interval between dropouts: shorter as dropout_ increases
                const float min_sec = 0.08f + (1.0f - dropout_) * 0.70f;
                const float span_sec = 0.20f + (1.0f - dropout_) * 1.40f;
                const float wait_sec = min_sec + span_sec * next_unipolar();
                drop_timer_ = static_cast<int>(sample_rate_ * wait_sec);
            }
        }
        return drop_env_;
    }

    void update_derived() {
        // Band preset biases Q and resonant bandpass shaping while respecting Low/High Cut.
        float hp_q = 0.7071f;
        float lp_q = 0.7071f;
        float hp_fc = low_cut_hz_;
        float lp_fc = high_cut_hz_;

        if (band_ == kBandWide) {
            band_dry_gain_ = 1.0f;
            band_bp_gain_ = 0.0f;
        } else if (band_ == kBandRadio) {
            hp_q = 1.15f;
            lp_q = 1.15f;
            peak_.set(1500.0f, 1.8f, sample_rate_);
            band_dry_gain_ = 0.65f;
            band_bp_gain_ = 0.85f;
        } else if (band_ == kBandPhone) {
            hp_q = 1.45f;
            lp_q = 1.45f;
            if (hp_fc < 300.0f) hp_fc = 0.5f * (hp_fc + 300.0f);
            if (lp_fc > 3400.0f) lp_fc = 0.5f * (lp_fc + 3400.0f);
            peak_.set(1250.0f, 2.4f, sample_rate_);
            band_dry_gain_ = 0.35f;
            band_bp_gain_ = 1.25f;
        } else {
            // kBandLoFi: warm dark vintage cassette/vinyl character
            hp_q = 0.80f;
            lp_q = 0.7071f;
            if (lp_fc > 3200.0f) lp_fc = 0.25f * lp_fc + 0.75f * 2800.0f;
            peak_.set(720.0f, 1.2f, sample_rate_);
            band_dry_gain_ = 0.78f;
            band_bp_gain_ = 0.55f;
        }

        hpf_.set(hp_fc, hp_q, sample_rate_);
        lpf_.set(lp_fc, lp_q, sample_rate_);

        // Drive: asymmetric soft saturation + automatic makeup
        drive_gain_ = 1.0f + drive_ * drive_ * 11.0f; // 1x .. 12x
        drive_bias_ = drive_ * 0.22f;
        drive_bias_offset_ = fast_tanh(drive_bias_);
        // Compensate gain so output stays well-controlled across 0..100% drive
        drive_makeup_ = 1.0f / (1.0f + drive_ * 1.35f) * (1.0f + drive_ * 0.35f);

        // Crush: sample-rate reduction (1 .. 22 samples) + bit depth (16 .. 4 bits)
        hold_period_ = 1.0f + crush_ * crush_ * 21.0f;
        const float bits = 16.0f - crush_ * 12.0f; // 16 -> 4 bits
        quant_steps_ = resona_exp2f(bits - 1.0f);
        quant_inv_steps_ = quant_steps_ > 0.0f ? (1.0f / quant_steps_) : 0.0f;

        // Tape Warble: dual-LFO increments and delay range (stays <= 15 ms)
        wow_inc_ = warble_rate_hz_ / sample_rate_;
        flutter_inc_ = (warble_rate_hz_ * 2.73f) / sample_rate_;
        warble_base_samples_ = sample_rate_ * 0.0075f; // 7.5 ms center
        warble_mod_samples_ = sample_rate_ * (0.0055f * warble_depth_); // up to +/- 5.5 ms
        const float max_safe = float(kDelayCapacity - 8) * 0.45f;
        if (warble_base_samples_ > max_safe) warble_base_samples_ = max_safe;
        if (warble_mod_samples_ > warble_base_samples_ - 2.0f) {
            warble_mod_samples_ = warble_base_samples_ - 2.0f;
        }

        // Smooth OFF release ramp: <= 5 ms uses fast 5 ms crossfade; > 5 ms ramps linearly over off_time_ms_.
        if (off_time_ms_ <= 5.0f) {
            off_step_ = fade_step_;
        } else {
            off_step_ = 1000.0f / (sample_rate_ * off_time_ms_);
        }
    }

    float sample_rate_ = 48000.0f;
    float fade_step_ = 1.0f / 240.0f;
    float off_step_ = 1.0f / 240.0f;
    float wet_ = 0.0f;

    int band_ = kBandWide;
    float low_cut_hz_ = 120.0f;
    float high_cut_hz_ = 5000.0f;
    float drive_ = 0.0f;
    float crush_ = 0.0f;
    float warble_depth_ = 0.0f;
    float warble_rate_hz_ = 1.5f;
    float dropout_ = 0.0f;
    float mix_ = 1.0f;
    float off_time_ms_ = 0.0f;

    Svf hpf_{};
    Svf lpf_{};
    Svf peak_{};
    float band_dry_gain_ = 1.0f;
    float band_bp_gain_ = 0.0f;

    float drive_gain_ = 1.0f;
    float drive_bias_ = 0.0f;
    float drive_bias_offset_ = 0.0f;
    float drive_makeup_ = 1.0f;
    float dc_x1_ = 0.0f;
    float dc_y1_ = 0.0f;

    float hold_period_ = 1.0f;
    float hold_phase_ = 0.0f;
    float hold_sample_ = 0.0f;
    float quant_steps_ = 32768.0f;
    float quant_inv_steps_ = 1.0f / 32768.0f;

    float delay_buf_[kDelayCapacity]{};
    int delay_write_ = 0;
    float wow_phase_ = 0.0f;
    float flutter_phase_ = 0.25f;
    float wow_inc_ = 1.5f / 48000.0f;
    float flutter_inc_ = (1.5f * 2.73f) / 48000.0f;
    float warble_base_samples_ = 360.0f;
    float warble_mod_samples_ = 0.0f;

    uint32_t rng_state_ = 0x9E3779B9u;
    float drop_env_ = 1.0f;
    float drop_target_ = 1.0f;
    float drop_step_ = 0.0f;
    int drop_timer_ = 0;
    int drop_state_ = 0;
};

} // namespace momentary_fx
