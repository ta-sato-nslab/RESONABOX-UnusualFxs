#pragma once
#include <stdint.h>
#include <resona/math.h>
#include "parameters.h"

namespace momentary_fx {

struct StrobeFrame {
    int note;
    int cents_tenths;
    uint16_t phase;
    bool needle_centered;
};

class Strobe {
public:
    void reset() {
        last_word_ = 0;
        last_reference_ = 0;
        note_ = -1;
        cents_ = 0;
        raw_cents_ = 0.f;
        phase_ = 0.f;
        publish();
    }

    // Called by the audio thread. The UI reads only the packed atomic frame.
    void advance(uint32_t pitch_word, uint32_t frames, float sample_rate,
                 int reference_tenths = kA4DefaultTenths) {
        if (!pitch_word || reference_tenths < kA4MinTenths || reference_tenths > kA4MaxTenths) {
            reset();
            return;
        }
        if (pitch_word != last_word_ || reference_tenths != last_reference_) {
            last_word_ = pitch_word;
            last_reference_ = reference_tenths;
            const float ratio = (5.f * float(pitch_word)) / (16.f * float(reference_tenths));
            const float relative = 12.f * resona_log2f(ratio);
            const float midi = 69.f + relative;
            if (!(midi >= -0.5f && midi < 127.5f)) {
                reset();
                return;
            }
            const int note = (int)(midi + .5f);
            raw_cents_ = (relative - (float)(note - 69)) * 100.f;
            const float delta = raw_cents_ * 10.f;
            int cents = (int)(delta + (delta >= 0.f ? .5f : -.5f));
            if (cents < -500) cents = -500;
            if (cents > 500) cents = 500;
            if (note != note_) phase_ = 0.f;
            note_ = note;
            cents_ = cents;
        }
        if (sample_rate >= 1000.f && sample_rate <= 1000000.f && raw_cents_ != 0.f) {
            // Reversed direction with sensitive soft-saturating speed curve near 0 cents
            // (~0.59 periods/s at ±1 cent, capped ~5.42 periods/s at ±50 cents).
            const float rate = -(raw_cents_ * 0.65f) / (1.0f + resona_fabsf(raw_cents_) * 0.10f);
            float turns = rate * ((float)frames / sample_rate);
            turns -= (float)(int32_t)turns;
            phase_ += turns;
            if (phase_ >= 1.f) phase_ -= 1.f;
            if (phase_ < 0.f) phase_ += 1.f;
        }
        publish();
    }

    StrobeFrame snapshot() const {
        const uint32_t word = __atomic_load_n(&published_, __ATOMIC_RELAXED);
        const int note = (int)((word >> 20) & 255u);
        return {note == 255 ? -1 : note, (int)((word >> 10) & 1023u) - 500,
                (uint16_t)(word & 1023u), (word & (1u << 28)) != 0};
    }

private:
    static_assert(__atomic_always_lock_free(sizeof(uint32_t), nullptr), "32-bit atomics required");
    void publish() {
        const uint32_t note = note_ < 0 ? 255u : (uint32_t)note_;
        uint32_t phase = (uint32_t)(phase_ * 1024.f);
        if (phase > 1023u) phase = 1023u;
        const uint32_t word = (note << 20) | ((uint32_t)(cents_ + 500) << 10) | phase |
            ((note_ >= 0 && raw_cents_ >= -1.f && raw_cents_ <= 1.f) ? (1u << 28) : 0u);
        __atomic_store_n(&published_, word, __ATOMIC_RELAXED);
    }
    uint32_t last_word_ = 0;
    int last_reference_ = 0;
    int note_ = -1;
    int cents_ = 0;
    float raw_cents_ = 0.f;
    float phase_ = 0.f;
    uint32_t published_ = (255u << 20) | (500u << 10);
};

} // namespace momentary_fx
