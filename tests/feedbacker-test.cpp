#include "../algorithms/unusual-fxs-dsp/src/feedbacker.h"
#include <cassert>
#include <cmath>
#include <limits>

int main() {
    using namespace momentary_fx;
    constexpr float kSr = 48000.0f;

    // 1. Bypass / inactive passes input cleanly.
    {
        Feedbacker fb;
        fb.reset(kSr);
        for (int i = 0; i < 1000; ++i) {
            const float x = 0.4f * std::sin(6.2831853f * 330.0f * float(i) / kSr);
            const float y = fb.process(x, false);
            assert(std::fabs(y - x) < 1e-6f);
        }
        assert(fb.envelope() == 0.0f);
    }

    // 2. Silence safety: even at 100% feedback & drive, silence stays silent (no runaway howl).
    {
        Feedbacker fb;
        fb.reset(kSr);
        fb.configure(100.0f, 80.0f, 100.0f, 100.0f, 50.0f, 100.0f, 100.0f);
        float max_abs = 0.0f;
        for (int i = 0; i < 48000; ++i) {
            const float y = fb.process(0.0f, true);
            assert(std::isfinite(y));
            if (std::fabs(y) > max_abs) max_abs = std::fabs(y);
        }
        assert(max_abs < 1e-4f);
    }

    // 3. Acoustic feedback bloom on a plucked/sustained guitar note & bounded output.
    {
        Feedbacker fb;
        fb.reset(kSr);
        fb.configure(90.0f, 65.0f, 140.0f, 60.0f, 200.0f, 200.0f, 100.0f);
        float tail_energy = 0.0f;
        for (int i = 0; i < 48000; ++i) {
            // 0.3s note excitation, then silence while feedbacker stays active
            const float x = (i < 14400)
                ? 0.35f * std::sin(6.2831853f * 220.0f * float(i) / kSr)
                : 0.0f;
            const float y = fb.process(x, true);
            assert(std::isfinite(y) && y >= -8.0f && y <= 8.0f);
            if (i >= 15000 && i < 20000) {
                tail_energy += y * y;
            }
        }
        // Should sustain resonant bloom after excitation stops.
        assert(tail_energy > 0.5f);
        assert(fb.envelope() == 1.0f);

        // Release returns smoothly to 0.
        for (int i = 0; i < 12000; ++i) {
            const float y = fb.process(0.0f, false);
            assert(std::isfinite(y) && y >= -8.0f && y <= 8.0f);
        }
        assert(fb.envelope() == 0.0f);
    }

    // 4. Long rise time (10.0 s = 10000 ms) ramps smoothly at 0.1/s (5.0 s -> 0.5).
    {
        Feedbacker fb;
        fb.reset(kSr);
        fb.configure(60.0f, 55.0f, 160.0f, 45.0f, 10000.0f, 350.0f, 75.0f);
        for (int i = 0; i < 240000; ++i) { // 5.0 s @ 48 kHz
            fb.process(0.0f, true);
        }
        assert(std::fabs(fb.envelope() - 0.5f) < 0.01f);
    }

    // 5. NaN / Inf / extreme input resilience.
    {
        Feedbacker fb;
        fb.reset(kSr);
        fb.configure(100.0f, 100.0f, 80.0f, 100.0f, 50.0f, 50.0f, 100.0f);
        const float nan = std::numeric_limits<float>::quiet_NaN();
        const float inf = std::numeric_limits<float>::infinity();
        for (int i = 0; i < 2000; ++i) {
            float x = (i == 100) ? nan : ((i == 200) ? inf : ((i == 300) ? -inf : 5.0f * std::sin(i * 0.1f)));
            const float y = fb.process(x, true);
            assert(std::isfinite(y) && y >= -8.0f && y <= 8.0f);
        }
    }

    return 0;
}
