#include "../algorithms/unusual-fxs-dsp/src/freq_shifter.h"
#include <cassert>
#include <cmath>
#include <limits>

namespace {
int measure_shifted_hz(float input_hz, float shift_hz) {
    momentary_fx::FreqShifter fs;
    constexpr float kSr = 48000.0f;
    fs.reset(kSr);
    fs.configure(shift_hz, 10.0f, 10.0f, 0.0f, 100.0f);
    float prev = 0.0f;
    int crossings = 0;
    // Settle for 0.1s (4800 samples), then count zero-crossings over 1.0s (48000 samples).
    for (int i = 0; i < 52800; ++i) {
        const float x = 0.5f * std::sin(6.2831853f * input_hz * float(i) / kSr);
        const float y = fs.process(x, true);
        assert(std::isfinite(y) && y >= -8.0f && y <= 8.0f);
        if (i >= 4800 && prev < 0.0f && y >= 0.0f) {
            ++crossings;
        }
        prev = y;
    }
    return crossings;
}
} // namespace

int main() {
    using namespace momentary_fx;
    constexpr float kSr = 48000.0f;

    // 1. Verify positive and negative SSB frequency shifts accurately!
    const int up_hz = measure_shifted_hz(400.0f, 200.0f);
    assert(std::abs(up_hz - 600) <= 3);

    const int down_hz = measure_shifted_hz(400.0f, -200.0f);
    assert(std::abs(down_hz - 200) <= 3);

    const int extreme_up = measure_shifted_hz(300.0f, 1000.0f);
    assert(std::abs(extreme_up - 1300) <= 5);

    // 2. Rise/Return envelope and Mix=0 dry pass-through.
    {
        FreqShifter fs;
        fs.reset(kSr);
        fs.configure(500.0f, 100.0f, 100.0f, 0.0f, 0.0f);
        for (int i = 0; i < 2400; ++i) {
            const float x = 0.4f * std::sin(i * 0.05f);
            const float y = fs.process(x, true);
            assert(std::fabs(y - x) < 1e-6f);
        }
        assert(std::fabs(fs.position() - 0.5f) < 0.01f);
        for (int i = 0; i < 3000; ++i) {
            fs.process(0.0f, false);
        }
        assert(fs.position() == 0.0f);
    }

    // 3. High feedback (95%) stability & NaN/Inf resilience.
    {
        FreqShifter fs;
        fs.reset(kSr);
        fs.configure(350.0f, 20.0f, 20.0f, 95.0f, 100.0f);
        const float nan = std::numeric_limits<float>::quiet_NaN();
        for (int i = 0; i < 48000; ++i) {
            const float x = (i == 500) ? nan : 0.8f * std::sin(6.2831853f * 300.0f * float(i) / kSr);
            const float y = fs.process(x, (i % 16000) < 12000);
            assert(std::isfinite(y) && y >= -8.0f && y <= 8.0f);
        }
    }

    return 0;
}
