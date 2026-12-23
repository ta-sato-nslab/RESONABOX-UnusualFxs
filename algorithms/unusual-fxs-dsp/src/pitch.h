#pragma once
#include <resona/math.h>

namespace momentary_fx {

// Two overlapping variable-delay taps share a fixed-size mono history.
class Pitch {
public:
    static float curve(float t, float percent) {
        return t + (percent * .01f) * t * (1.f - t);
    }

    float position() const { return position_; }

    void reset(float sample_rate) {
        rate_ = sample_rate;
        window_ = rate_ * .04f;
        fade_step_ = 1.f / (rate_ * .005f);
        position_ = wet_ = phase_ = 0.f;
        write_ = 0;
        for (float &sample : history_) sample = 0.f;
        for (int i = 0; i <= 480; ++i)
            ratios_[i] = resona_exp2f((i * .1f - 24.f) / 12.f);
    }

    float process(float input, bool active, float semitones, float time_ms,
                  float mix_percent, float curve_percent) {
        const float step = 1000.f / (rate_ * time_ms);
        if (active) {
            position_ += step;
            if (position_ > 1.f) position_ = 1.f;
        } else {
            position_ -= step;
            if (position_ < 0.f) position_ = 0.f;
        }
        if (active || position_ > 0.f) {
            wet_ += fade_step_;
            if (wet_ > 1.f) wet_ = 1.f;
        } else {
            wet_ -= fade_step_;
            if (wet_ < 0.f) wet_ = 0.f;
        }

        history_[write_] = input;
        const float mix = wet_ * (mix_percent * .01f);
        if (mix == 0.f || semitones == 0.f) {
            advance_write();
            return input;
        }
        float index = (semitones * curve(position_, curve_percent) + 24.f) * 10.f;
        if (index < 0.f) index = 0.f;
        if (index > 480.f) index = 480.f;
        const int k = static_cast<int>(index);
        const float ratio = k == 480 ? ratios_[480] :
            ratios_[k] + (index - k) * (ratios_[k+1] - ratios_[k]);
        phase_ += (1.f - ratio) / window_;
        if (phase_ >= 1.f) phase_ -= 1.f;
        if (phase_ < 0.f) phase_ += 1.f;
        float other = phase_ + .5f;
        if (other >= 1.f) other -= 1.f;

        const float a = tap(phase_);
        const float b = tap(other);
        // Smoothstep of a triangular window; the second tap is complementary.
        float weight = phase_ < .5f ? phase_ * 2.f : (1.f - phase_) * 2.f;
        weight = weight * weight * (3.f - 2.f * weight);
        const float shifted = a * weight + b * (1.f - weight);
        advance_write();
        return input + mix * (shifted - input);
    }

private:
    // A 40 ms window is 3840 samples at 96 kHz, plus tap interpolation.
    static constexpr int capacity = 4096;
    void advance_write() { write_ = (write_ + 1) & (capacity - 1); }
    float tap(float phase) const {
        const float delay = 2.f + phase * window_;
        const int whole = static_cast<int>(delay);
        const float fraction = delay - whole;
        const float a = history_[(write_ - whole) & (capacity - 1)];
        const float b = history_[(write_ - whole - 1) & (capacity - 1)];
        return a + fraction * (b - a);
    }

    float history_[capacity]{};
    float ratios_[481]{};
    float rate_ = 48000.f, window_ = 1920.f, fade_step_ = 1.f / 240.f;
    float position_ = 0.f, wet_ = 0.f, phase_ = 0.f;
    int write_ = 0;
};

} // namespace momentary_fx
