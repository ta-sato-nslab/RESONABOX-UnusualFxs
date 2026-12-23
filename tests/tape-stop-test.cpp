#include "../algorithms/unusual-fxs-dsp/src/tape_stop.h"
#include <cassert>
#include <cmath>
#include <limits>

int main() {
    using namespace momentary_fx;
    constexpr float kSr = 48000.0f;

    // 1. Curve math sanity.
    assert(TapeStop::curve(0.0f, 100.0f) == 0.0f);
    assert(TapeStop::curve(1.0f, -100.0f) == 1.0f);
    assert(std::fabs(TapeStop::curve(0.5f, 100.0f) - 0.75f) < 1e-6f);
    assert(std::fabs(TapeStop::curve(0.5f, -100.0f) - 0.25f) < 1e-6f);

    // 2. Mode 0 (Stop): decelerates to 0 and holds silent, then restarts on release.
    {
        TapeStop ts;
        ts.reset(kSr);
        ts.configure(0, 200.0f, 100.0f, 0.0f, 100.0f);
        // Feed 400 Hz tone while stopped
        for (int i = 0; i < 12000; ++i) {
            const float x = 0.5f * std::sin(6.2831853f * 400.0f * float(i) / kSr);
            const float y = ts.process(x, true);
            assert(std::isfinite(y) && y >= -8.0f && y <= 8.0f);
            if (i >= 10000) {
                // Fully stopped => muted near 0.
                assert(std::fabs(y) < 1e-4f);
            }
        }
        assert(ts.progress() == 1.0f);

        // Release => accelerates back to progress 0 in 100 ms (4800 samples).
        for (int i = 0; i < 6000; ++i) {
            const float x = 0.5f * std::sin(6.2831853f * 400.0f * float(i) / kSr);
            const float y = ts.process(x, false);
            assert(std::isfinite(y) && y >= -8.0f && y <= 8.0f);
        }
        assert(ts.progress() == 0.0f);
    }

    // 3. Mode 0 with Start Time = 0 ms: instant reset on release.
    {
        TapeStop ts;
        ts.reset(kSr);
        ts.configure(0, 100.0f, 0.0f, 0.0f, 100.0f);
        for (int i = 0; i < 6000; ++i) {
            ts.process(0.4f * std::sin(i * 0.05f), true);
        }
        assert(ts.progress() == 1.0f);
        ts.process(0.0f, false);
        assert(ts.progress() == 0.0f);
    }

    // 4. Mode 1 (Bounce): decelerates to 1.0 then bounces back to 0.0 while held.
    {
        TapeStop ts;
        ts.reset(kSr);
        ts.configure(1, 100.0f, 100.0f, 0.0f, 100.0f);
        float max_prog = 0.0f;
        for (int i = 0; i < 12000; ++i) {
            const float x = 0.5f * std::sin(6.2831853f * 300.0f * float(i) / kSr);
            const float y = ts.process(x, true);
            assert(std::isfinite(y) && y >= -8.0f && y <= 8.0f);
            if (ts.progress() > max_prog) max_prog = ts.progress();
        }
        assert(max_prog >= 0.99f);
        assert(ts.progress() == 0.0f);
    }

    // 5. Mode 2 (Half): decelerates to 0.5x speed and holds indefinitely without wrapping crash.
    {
        TapeStop ts;
        ts.reset(kSr);
        ts.configure(2, 50.0f, 50.0f, 0.0f, 100.0f);
        float prev = 0.0f;
        int crossings = 0;
        // Run 2.5 seconds (120000 samples) to also exercise Half-mode smooth buffer wrap!
        for (int i = 0; i < 120000; ++i) {
            const float x = 0.5f * std::sin(6.2831853f * 400.0f * float(i) / kSr);
            const float y = ts.process(x, true);
            assert(std::isfinite(y) && y >= -8.0f && y <= 8.0f);
            // Measure frequency during steady 0.5x window (samples 4800..28800 = 0.5s)
            if (i >= 4800 && i < 28800 && prev < 0.0f && y >= 0.0f) {
                ++crossings;
            }
            prev = y;
        }
        // 400 Hz at 0.5x speed over 0.5s => ~100 cycles.
        assert(std::abs(crossings - 100) <= 3);
    }

    // 6. NaN resilience.
    {
        TapeStop ts;
        ts.reset(kSr);
        const float nan = std::numeric_limits<float>::quiet_NaN();
        for (int i = 0; i < 2000; ++i) {
            const float y = ts.process(i == 50 ? nan : 0.3f, true);
            assert(std::isfinite(y) && y >= -8.0f && y <= 8.0f);
        }
    }

    return 0;
}
