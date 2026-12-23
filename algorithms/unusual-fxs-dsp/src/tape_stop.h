#pragma once

#include <resona/math.h>
#include <stdint.h>

namespace momentary_fx {

// Tape Stop effect with compact int16_t ring buffer (64 KB).
// Modes:
//   0 = Stop       : decelerate over Stop Time to silence while ON; instant recovery on OFF.
//   1 = Stop/Start : decelerate over Stop Time to silence while ON; accelerate back over Start Time (or Stop Time if 0) on OFF.
//   2 = Bounce     : decelerate to 0, then automatically bounce back up to 1.0x speed over Start Time (or Stop Time if 0).
//   3 = Half       : decelerate to 0.5x speed and hold while ON; return to 1.0x over Start Time (or instant if 0).
class TapeStop {
public:
    static float curve(float t, float percent) {
        float y = t + (percent * 0.01f) * t * (1.0f - t);
        if (y < 0.0f) y = 0.0f;
        if (y > 1.0f) y = 1.0f;
        return y;
    }

    void reset(float sample_rate) {
        rate_ = sample_rate > 0.0f ? sample_rate : 48000.0f;
        fade_step_ = 1.0f / (rate_ * 0.005f);
        write_ = 0;
        lag_ = 0.0f;
        progress_ = 0.0f;
        wet_ = 0.0f;
        was_active_ = false;
        bounce_phase_ = 0;
        for (int i = 0; i < kCapacity; ++i) {
            ring_[i] = 0;
        }
        configure(0, 450.0f, 200.0f, 0.0f, 100.0f);
    }

    void configure(int mode, float stop_ms, float start_ms,
                   float curve_percent, float mix_percent) {
        mode_ = mode < 0 ? 0 : (mode > 3 ? 3 : mode);
        stop_ms_ = clampf(stop_ms, 50.0f, 2000.0f);
        start_ms_ = clampf(start_ms, 0.0f, 2000.0f);
        curve_percent_ = clampf(curve_percent, -100.0f, 100.0f);
        mix_ = clampf(mix_percent, 0.0f, 100.0f) * 0.01f;

        stop_step_ = 1000.0f / (rate_ * stop_ms_);
        start_step_ = start_ms_ > 0.5f ? (1000.0f / (rate_ * start_ms_)) : 0.0f;
    }

    float progress() const { return progress_; }

    float process(float input, bool active) {
        if (!(input >= -8.0f && input <= 8.0f)) {
            input = (input != input) ? 0.0f : (input < 0.0f ? -8.0f : 8.0f);
        }

        // Write incoming sample to compact int16_t ring buffer.
        ring_[write_] = to_i16(input);

        const bool rising = active && !was_active_;
        was_active_ = active;

        if (rising) {
            if (progress_ <= 0.0f) {
                lag_ = 0.0f;
            }
            if (mode_ == 2) {
                bounce_phase_ = 1; // 1 = decelerating, 2 = bouncing back, 0 = done
            }
        }

        // Advance progress_ according to mode.
        if (mode_ == 0) {
            // Mode 0 (Stop): decelerate to 1.0 while ON, instant recovery on OFF.
            if (active) {
                progress_ += stop_step_;
                if (progress_ > 1.0f) progress_ = 1.0f;
            } else {
                progress_ = 0.0f;
            }
        } else if (mode_ == 1) {
            // Mode 1 (Stop/Start): decelerate while ON, always ramp back up on OFF.
            if (active) {
                progress_ += stop_step_;
                if (progress_ > 1.0f) progress_ = 1.0f;
            } else {
                const float step = start_step_ > 0.0f ? start_step_ : stop_step_;
                progress_ -= step;
                if (progress_ < 0.0f) progress_ = 0.0f;
            }
        } else if (mode_ == 2) {
            // Mode 2 (Bounce): decelerate to 1.0 then bounce back to 0.0 automatically.
            if (active) {
                if (bounce_phase_ == 1) {
                    progress_ += stop_step_;
                    if (progress_ >= 1.0f) {
                        progress_ = 1.0f;
                        bounce_phase_ = 2;
                    }
                } else if (bounce_phase_ == 2) {
                    const float step = start_step_ > 0.0f ? start_step_ : stop_step_;
                    progress_ -= step;
                    if (progress_ <= 0.0f) {
                        progress_ = 0.0f;
                        bounce_phase_ = 0;
                    }
                }
            } else {
                bounce_phase_ = 0;
                if (start_step_ > 0.0f) {
                    progress_ -= start_step_;
                    if (progress_ < 0.0f) progress_ = 0.0f;
                } else {
                    progress_ = 0.0f;
                }
            }
        } else {
            // Mode 3 (Half): decelerate to 0.5x while ON, return over Start Time (or instant if 0).
            if (active) {
                progress_ += stop_step_;
                if (progress_ > 1.0f) progress_ = 1.0f;
            } else {
                if (start_step_ > 0.0f) {
                    progress_ -= start_step_;
                    if (progress_ < 0.0f) progress_ = 0.0f;
                } else {
                    progress_ = 0.0f;
                }
            }
        }

        // Smooth wet crossfade.
        const bool engaged = (mode_ == 2) ? (bounce_phase_ != 0 || progress_ > 0.0f)
                                          : (active || progress_ > 0.0f);
        if (engaged) {
            wet_ += fade_step_;
            if (wet_ > 1.0f) wet_ = 1.0f;
        } else {
            wet_ -= fade_step_;
            if (wet_ < 0.0f) wet_ = 0.0f;
        }

        if (wet_ <= 0.0f) {
            lag_ = 0.0f;
            advance_write();
            return input;
        }

        // Compute instantaneous tape playback speed.
        const float c = curve(progress_, curve_percent_);
        const float min_speed = (mode_ == 3) ? 0.5f : 0.0f;
        const float speed = 1.0f - (1.0f - min_speed) * c;

        // Advance read lag relative to write pointer.
        lag_ += (1.0f - speed);
        if (lag_ < 0.0f) lag_ = 0.0f;

        constexpr float kMaxLag = static_cast<float>(kCapacity - 4);
        float wet_sample = 0.0f;

        if (mode_ == 3) {
            // In Half mode, if held indefinitely, wrap smoothly over a 512-sample overlap window.
            constexpr float kWrapSpan = static_cast<float>(kCapacity - 1024);
            if (lag_ >= kWrapSpan) {
                const float over = lag_ - kWrapSpan;
                constexpr float kXfade = 512.0f;
                if (over >= kXfade) {
                    lag_ -= kWrapSpan;
                    wet_sample = read_lag(lag_);
                } else {
                    const float t = over / kXfade;
                    const float a = read_lag(lag_);
                    const float b = read_lag(over);
                    wet_sample = a * (1.0f - t) + b * t;
                }
            } else {
                wet_sample = read_lag(lag_);
            }
        } else {
            if (lag_ > kMaxLag) lag_ = kMaxLag;
            wet_sample = read_lag(lag_);
            // Smoothly mute near zero speed so a stopped tape is silent without DC pop.
            if (speed < 0.03f) {
                wet_sample *= (speed / 0.03f);
            }
        }

        advance_write();

        const float blend = wet_ * mix_;
        const float out = input + blend * (wet_sample - input);
        return clampf(out, -8.0f, 8.0f);
    }

private:
    static constexpr int kCapacity = 32768; // 64 KB in int16_t (~682 ms lag @ 48 kHz)
    static constexpr int kMask = kCapacity - 1;
    static constexpr float kToI16 = 32767.0f / 8.0f;
    static constexpr float kFromI16 = 8.0f / 32767.0f;

    static float clampf(float x, float lo, float hi) {
        return x < lo ? lo : (x > hi ? hi : x);
    }
    static int16_t to_i16(float x) {
        const float scaled = clampf(x, -8.0f, 8.0f) * kToI16;
        return static_cast<int16_t>(scaled >= 0.0f ? scaled + 0.5f : scaled - 0.5f);
    }
    void advance_write() {
        write_ = (write_ + 1) & kMask;
    }
    float read_lag(float lag) const {
        const int whole = static_cast<int>(lag);
        const float frac = lag - static_cast<float>(whole);
        const float a = static_cast<float>(ring_[(write_ - whole) & kMask]) * kFromI16;
        const float b = static_cast<float>(ring_[(write_ - whole - 1) & kMask]) * kFromI16;
        return a + frac * (b - a);
    }

    int16_t ring_[kCapacity]{};
    int write_ = 0;
    float rate_ = 48000.0f;
    float fade_step_ = 1.0f / 240.0f;
    int mode_ = 0;
    float stop_ms_ = 450.0f;
    float start_ms_ = 200.0f;
    float curve_percent_ = 0.0f;
    float mix_ = 1.0f;
    float stop_step_ = 1.0f / 21600.0f;
    float start_step_ = 1.0f / 9600.0f;

    float lag_ = 0.0f;
    float progress_ = 0.0f;
    float wet_ = 0.0f;
    bool was_active_ = false;
    int bounce_phase_ = 0;
};

} // namespace momentary_fx
