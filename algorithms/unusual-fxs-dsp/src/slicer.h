#pragma once
#include "rhythm.h"

namespace momentary_fx {

// Monophonic gain gate. One instance per audio channel.
class Slicer {
public:
    unsigned step() const { return step_; }
    void reset(float sample_rate) {
        sample_rate_ = sample_rate > 0.0f ? sample_rate : 48000.0f;
        ramp_ = 1.0f / (sample_rate_ * 0.002f);
        phase_ = 0.0;
        step_ = 0;
        gain_ = 1.0f;
        was_active_ = false;
        update_increment();
    }

    void configure(int pattern, float bpm, float step_ms, bool direct_ms) {
        pattern_ = pattern < 0 ? 0 : (pattern > 5 ? 5 : pattern);
        bpm_ = bpm < 40.0f ? 40.0f : (bpm > 300.0f ? 300.0f : bpm);
        step_ms_ = step_ms < 10.0f ? 10.0f : (step_ms > 2000.0f ? 2000.0f : step_ms);
        direct_ms_ = direct_ms;
        update_increment();
    }

    float process(float input, bool active) {
        float target = 1.0f;
        if (active) {
            if (!was_active_) {
                phase_ = 0.0;
                step_ = 0;
            }
            bool marked = slice_step_on(pattern_, step_);
            target = marked && phase_ < 0.5 ? 1.0f : 0.0f;
            phase_ += increment_;
            if (phase_ >= 1.0) {
                phase_ -= 1.0;
                step_ = (step_ + 1u) & 15u;
            }
        }
        was_active_ = active;
        if (gain_ < target) {
            gain_ += ramp_;
            if (gain_ > target) gain_ = target;
        } else if (gain_ > target) {
            gain_ -= ramp_;
            if (gain_ < target) gain_ = target;
        }
        return input * gain_;
    }

private:
    void update_increment() {
        double seconds;
        if (direct_ms_) {
            seconds = static_cast<double>(step_ms_) * 0.001;
        } else {
            const double divisions = pattern_ == 0 ? 8.0 : (pattern_ == 2 ? 2.0 : 4.0);
            seconds = 60.0 / (static_cast<double>(bpm_) * divisions);
        }
        increment_ = 1.0 / (seconds * sample_rate_);
    }

    float sample_rate_ = 48000.0f, bpm_ = 120.0f, step_ms_ = 100.0f;
    float gain_ = 1.0f, ramp_ = 1.0f / 96.0f;
    double phase_ = 0.0, increment_ = 1.0 / 3000.0;
    unsigned step_ = 0;
    int pattern_ = 0;
    bool direct_ms_ = false, was_active_ = false;
};

} // namespace momentary_fx
