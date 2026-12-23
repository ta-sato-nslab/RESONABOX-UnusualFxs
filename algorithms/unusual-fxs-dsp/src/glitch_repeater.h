#pragma once

#include <resona/math.h>
#include <stdint.h>

namespace momentary_fx {

// Glitch / Stutter Repeater + Freeze (MASF RAPITIO / Super Flutter + EHX Freeze).
// Uses a compact int16_t mono ring buffer (65536 samples = 128 KB) to stay within FAST RAM.
class GlitchRepeater {
public:
    static constexpr int kModeRepeat = 0;
    static constexpr int kModeReverse = 1;
    static constexpr int kModeFreeze = 2;
    static constexpr int kModeScatter = 3;

    void reset(float sample_rate) {
        sample_rate_ = sample_rate > 0.0f ? sample_rate : 48000.0f;
        fade_step_ = 1.0f / (sample_rate_ * 0.005f); // 5 ms active crossfade
        xfade_max_samples_ = static_cast<int>(sample_rate_ * 0.003f + 0.5f); // 3 ms loop crossfade
        if (xfade_max_samples_ < 16) xfade_max_samples_ = 16;
        if (xfade_max_samples_ > 256) xfade_max_samples_ = 256;

        for (int i = 0; i < kCapacity; ++i) {
            buffer_[i] = 0;
        }
        write_ = 0;
        fade_ = 0.0f;
        was_active_ = false;
        capture_end_ = 0;
        capture_len_ = 2400;
        cur_start_ = 0;
        cur_len_ = 2400;
        read_pos_ = 0.0f;
        freeze_phase_ = 0.0f;
        freeze_offset_a_ = 0;
        freeze_offset_b_ = 0;
        env_gain_ = 1.0f;
        rng_state_ = 0x51A7C39Du;
        update_derived();
    }

    void configure(int mode, bool clock_direct, float bpm, int div,
                   float length_ms, float speed_st, float jitter_percent,
                   float decay_percent, float dry_percent, float wet_percent) {
        mode_ = clamp_int(mode, 0, 3);
        clock_direct_ = clock_direct;
        bpm_ = clamp_f(bpm, 40.0f, 300.0f);
        div_ = clamp_int(div, 0, 4);
        length_ms_ = clamp_f(length_ms, 10.0f, 500.0f);
        speed_st_ = clamp_f(speed_st, -12.0f, 12.0f);
        jitter_ = clamp_f(jitter_percent, 0.0f, 100.0f) * 0.01f;
        decay_ = clamp_f(decay_percent, 0.0f, 100.0f) * 0.01f;
        dry_gain_ = clamp_f(dry_percent, 0.0f, 100.0f) * 0.01f;
        wet_gain_ = clamp_f(wet_percent, 0.0f, 100.0f) * 0.01f;
        update_derived();
    }

    float process(float input, bool active) {
        const float dry = sanitize(input);

        // Rising edge of active: capture the most recent slice from the ring buffer.
        if (active && !was_active_) {
            capture_end_ = write_;
            capture_len_ = base_slice_samples_;
            cur_len_ = capture_len_;
            cur_start_ = (capture_end_ - cur_len_) & kMask;
            read_pos_ = (mode_ == kModeReverse) ? float(cur_len_ - 1) : 0.0f;
            freeze_phase_ = 0.0f;
            freeze_offset_a_ = 0;
            freeze_offset_b_ = 0;
            env_gain_ = 1.0f;
            if (mode_ == kModeScatter) {
                pick_scatter_grain();
            }
        }
        was_active_ = active;

        // Smooth 5 ms wet/dry crossfade on active toggle.
        if (active) {
            fade_ += fade_step_;
            if (fade_ > 1.0f) fade_ = 1.0f;
        } else {
            fade_ -= fade_step_;
            if (fade_ < 0.0f) fade_ = 0.0f;
        }

        // Keep recording live input while inactive so rising edge always has fresh audio.
        // While active, freeze the ring buffer write pointer to preserve captured audio.
        if (!active) {
            buffer_[write_] = encode_sample(dry);
            write_ = (write_ + 1) & kMask;
        }

        if (fade_ <= 0.0f) {
            return dry;
        }

        float wet_sample = 0.0f;
        if (mode_ == kModeFreeze) {
            wet_sample = process_freeze();
        } else if (mode_ == kModeReverse) {
            wet_sample = process_reverse();
        } else {
            // Repeat (mode 0) and Scatter (mode 3)
            wet_sample = process_forward();
        }

        // Apply decay envelope (100% = infinite hold, <100% = smooth exponential fade).
        wet_sample *= env_gain_;
        if (decay_ < 0.995f) {
            env_gain_ *= decay_coeff_;
            if (env_gain_ < 1.0e-6f) env_gain_ = 0.0f;
        }

        const float processed = dry * dry_gain_ + wet_sample * wet_gain_;
        const float out = dry + fade_ * (processed - dry);
        return sanitize(out);
    }

private:
    static constexpr int kCapacity = 65536;
    static constexpr int kMask = kCapacity - 1;
    static constexpr float kMaxAmp = 8.0f;
    static constexpr float kEncodeScale = 32767.0f / kMaxAmp;
    static constexpr float kDecodeScale = kMaxAmp / 32767.0f;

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

    static int16_t encode_sample(float x) {
        const float scaled = x * kEncodeScale;
        const int v = static_cast<int>(scaled + (scaled >= 0.0f ? 0.5f : -0.5f));
        if (v > 32767) return 32767;
        if (v < -32767) return -32767;
        return static_cast<int16_t>(v);
    }

    float read_interp(int base_idx, float offset) const {
        if (offset < 0.0f) offset = 0.0f;
        const int i0 = static_cast<int>(offset);
        const float frac = offset - float(i0);
        const float s0 = float(buffer_[(base_idx + i0) & kMask]) * kDecodeScale;
        const float s1 = float(buffer_[(base_idx + i0 + 1) & kMask]) * kDecodeScale;
        return s0 + frac * (s1 - s0);
    }

    // Deterministic lightweight xorshift32 PRNG returning [-1, 1].
    float next_bipolar() {
        uint32_t x = rng_state_;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        rng_state_ = x ? x : 0x51A7C39Du;
        // Map top 24 bits to [-1, 1].
        const float u = float(rng_state_ >> 8) * (1.0f / 16777215.0f);
        return u * 2.0f - 1.0f;
    }

    void update_derived() {
        float seconds = 0.0f;
        if (clock_direct_) {
            seconds = length_ms_ * 0.001f;
        } else {
            // div: 0=1/4, 1=1/8, 2=1/16, 3=1/32, 4=1/64
            const float subdiv = float(1 << div_);
            seconds = (60.0f / bpm_) / subdiv;
        }
        int samples = static_cast<int>(seconds * sample_rate_ + 0.5f);
        const int min_samples = static_cast<int>(sample_rate_ * 0.005f); // >= 5 ms
        const int max_samples = kCapacity - 512;
        base_slice_samples_ = clamp_int(samples, min_samples < 64 ? 64 : min_samples, max_samples);

        speed_ratio_ = resona_exp2f(speed_st_ * (1.0f / 12.0f));

        // Decay time constant: 0% -> ~0.08 s, 99% -> ~3.5 s, 100% -> infinite hold.
        if (decay_ >= 0.995f) {
            decay_coeff_ = 1.0f;
        } else {
            const float tau_sec = 0.08f + 3.42f * (decay_ * decay_);
            decay_coeff_ = resona_expf(-1.0f / (tau_sec * sample_rate_));
        }
    }

    void pick_next_repeat_grain() {
        int target_len = base_slice_samples_;
        int start_jitter = 0;
        if (jitter_ > 0.001f) {
            const float len_scale = 1.0f + 0.40f * jitter_ * next_bipolar();
            target_len = static_cast<int>(float(base_slice_samples_) * len_scale + 0.5f);
            const int max_shift = static_cast<int>(float(base_slice_samples_) * 0.25f * jitter_);
            if (max_shift > 0) {
                start_jitter = static_cast<int>(float(max_shift) * next_bipolar());
            }
        }
        const int min_len = 128;
        const int max_len = kCapacity - 512;
        cur_len_ = clamp_int(target_len, min_len, max_len);
        int back = cur_len_ + (start_jitter > 0 ? start_jitter : 0);
        if (back > kCapacity - 512) back = kCapacity - 512;
        cur_start_ = (capture_end_ - back) & kMask;
    }

    void pick_scatter_grain() {
        // Scatter always introduces some micro-stutter randomization, scaled by jitter.
        const float amount = 0.20f + 0.80f * jitter_;
        const float len_scale = 0.35f + 0.85f * (0.5f + 0.5f * next_bipolar()) * amount
                                + (1.0f - amount) * 0.65f;
        int target_len = static_cast<int>(float(base_slice_samples_) * len_scale + 0.5f);
        const int min_len = 128;
        const int max_len = kCapacity - 512;
        cur_len_ = clamp_int(target_len, min_len, max_len);

        // Pick a start position within a recent history window (up to 4x base slice).
        int search_span = base_slice_samples_ * 4;
        if (search_span > kCapacity / 2) search_span = kCapacity / 2;
        if (search_span < cur_len_) search_span = cur_len_;
        const float u = 0.5f + 0.5f * next_bipolar(); // [0, 1]
        const int extra_back = static_cast<int>(float(search_span - cur_len_) * u * amount);
        cur_start_ = (capture_end_ - cur_len_ - extra_back) & kMask;
    }

    float process_forward() {
        const float len_f = float(cur_len_);
        int xfade = cur_len_ / 4;
        if (xfade > xfade_max_samples_) xfade = xfade_max_samples_;
        if (xfade < 8) xfade = 8;

        float sample = read_interp(cur_start_, read_pos_);
        // Crossfade the tail of the slice into pre-head history so wrap to 0 is seamless
        // while preserving exact BPM-synced slice period.
        const float remain = len_f - read_pos_;
        if (remain < float(xfade)) {
            const float t = 1.0f - (remain / float(xfade)); // 0 -> 1
            const int pre_start = (cur_start_ - xfade) & kMask;
            const float pre = read_interp(pre_start, t * float(xfade));
            sample = sample * (1.0f - t) + pre * t;
        }

        read_pos_ += speed_ratio_;
        if (read_pos_ >= len_f) {
            read_pos_ -= len_f;
            if (read_pos_ >= len_f) read_pos_ = 0.0f;
            if (mode_ == kModeScatter) {
                pick_scatter_grain();
                read_pos_ = 0.0f;
            } else {
                pick_next_repeat_grain();
            }
        }
        return sample;
    }

    float process_reverse() {
        const float len_f = float(cur_len_);
        int xfade = cur_len_ / 4;
        if (xfade > xfade_max_samples_) xfade = xfade_max_samples_;
        if (xfade < 8) xfade = 8;

        float sample = read_interp(cur_start_, read_pos_);
        // Crossfade near start (offset -> 0) into tail-xfade so wrap to len-xfade is seamless.
        if (read_pos_ < float(xfade)) {
            const float t = 1.0f - (read_pos_ / float(xfade)); // 0 -> 1
            const float tail_pos = (len_f - float(xfade)) + read_pos_;
            const float tail = read_interp(cur_start_, tail_pos > 0.0f ? tail_pos : 0.0f);
            sample = sample * (1.0f - t) + tail * t;
        }

        read_pos_ -= speed_ratio_;
        if (read_pos_ < 0.0f) {
            pick_next_repeat_grain();
            const float next_len = float(cur_len_);
            int next_xf = cur_len_ / 4;
            if (next_xf > xfade_max_samples_) next_xf = xfade_max_samples_;
            if (next_xf < 8) next_xf = 8;
            read_pos_ = next_len - float(next_xf) + read_pos_;
            if (read_pos_ < 0.0f || read_pos_ >= next_len) {
                read_pos_ = next_len - 1.0f;
            }
        }
        return sample;
    }

    float process_freeze() {
        // Dual overlapping smoothstep-windowed grains (50% phase offset) for seamless sustain.
        int grain_len = capture_len_;
        const int min_grain = static_cast<int>(sample_rate_ * 0.025f); // >= 25 ms for lush freeze
        if (grain_len < min_grain) grain_len = min_grain;
        if (grain_len > kCapacity - 512) grain_len = kCapacity - 512;
        const float len_f = float(grain_len);

        const float prev_a = freeze_phase_;
        const float prev_b = prev_a >= 0.5f ? prev_a - 0.5f : prev_a + 0.5f;

        freeze_phase_ += speed_ratio_ / len_f;
        if (freeze_phase_ >= 1.0f) {
            freeze_phase_ -= 1.0f;
            if (freeze_phase_ >= 1.0f) freeze_phase_ = 0.0f;
        }
        const float phase_a = freeze_phase_;
        const float phase_b = phase_a >= 0.5f ? phase_a - 0.5f : phase_a + 0.5f;

        // Perturb grain start at zero-amplitude wrap points when jitter > 0.
        const int max_jitter_shift = static_cast<int>(float(grain_len) * 0.35f * jitter_);
        if (phase_a < prev_a) {
            freeze_offset_a_ = max_jitter_shift > 0
                ? static_cast<int>(float(max_jitter_shift) * (0.5f + 0.5f * next_bipolar()))
                : 0;
        }
        if (phase_b < prev_b) {
            freeze_offset_b_ = max_jitter_shift > 0
                ? static_cast<int>(float(max_jitter_shift) * (0.5f + 0.5f * next_bipolar()))
                : 0;
        }

        const int base_a = (capture_end_ - grain_len - freeze_offset_a_) & kMask;
        const int base_b = (capture_end_ - grain_len - freeze_offset_b_) & kMask;

        const float sa = read_interp(base_a, phase_a * len_f);
        const float sb = read_interp(base_b, phase_b * len_f);

        // Smoothstep triangle window: w(p) + w(p + 0.5) == 1.0 identically.
        float wa = phase_a < 0.5f ? phase_a * 2.0f : (1.0f - phase_a) * 2.0f;
        wa = wa * wa * (3.0f - 2.0f * wa);
        return sa * wa + sb * (1.0f - wa);
    }

    int16_t buffer_[kCapacity]{};
    float sample_rate_ = 48000.0f;
    float fade_step_ = 1.0f / 240.0f;
    int xfade_max_samples_ = 144;

    int mode_ = kModeRepeat;
    bool clock_direct_ = false;
    float bpm_ = 120.0f;
    int div_ = 2; // 1/16
    float length_ms_ = 125.0f;
    float speed_st_ = 0.0f;
    float jitter_ = 0.0f;
    float decay_ = 1.0f;
    float dry_gain_ = 0.0f;
    float wet_gain_ = 1.0f;

    int base_slice_samples_ = 6000;
    float speed_ratio_ = 1.0f;
    float decay_coeff_ = 1.0f;

    int write_ = 0;
    int capture_end_ = 0;
    int capture_len_ = 6000;
    int cur_start_ = 0;
    int cur_len_ = 6000;
    float read_pos_ = 0.0f;
    float freeze_phase_ = 0.0f;
    int freeze_offset_a_ = 0;
    int freeze_offset_b_ = 0;
    float env_gain_ = 1.0f;
    float fade_ = 0.0f;
    bool was_active_ = false;
    uint32_t rng_state_ = 0x51A7C39Du;
};

} // namespace momentary_fx
