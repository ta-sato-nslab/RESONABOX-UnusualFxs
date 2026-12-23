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

    // 2. Mode 0 (Stop): decelerates to 0 and holds silent while ON; instant recovery on OFF
    //    (even when Start Time > 0).
    {
        TapeStop ts;
        ts.reset(kSr);
        ts.configure(0, 200.0f, 500.0f, 0.0f, 100.0f);
        for (int i = 0; i < 12000; ++i) {
            const float x = 0.5f * std::sin(6.2831853f * 400.0f * float(i) / kSr);
            const float y = ts.process(x, true);
            assert(std::isfinite(y) && y >= -8.0f && y <= 8.0f);
            if (i >= 10000) {
                assert(std::fabs(y) < 1e-4f);
            }
        }
        assert(ts.progress() == 1.0f);
        ts.process(0.0f, false);
        assert(ts.progress() == 0.0f);
    }

    // 3. Mode 1 (Stop/Start): decelerates to 0 and holds while ON; on OFF at arbitrary timing,
    //    accelerates back up over Start Time (or falls back to Stop Time when Start Time == 0).
    {
        TapeStop ts;
        ts.reset(kSr);
        ts.configure(1, 200.0f, 100.0f, 0.0f, 100.0f);
        for (int i = 0; i < 12000; ++i) {
            const float x = 0.5f * std::sin(6.2831853f * 400.0f * float(i) / kSr);
            const float y = ts.process(x, true);
            assert(std::isfinite(y) && y >= -8.0f && y <= 8.0f);
            if (i >= 10000) {
                assert(std::fabs(y) < 1e-4f);
            }
        }
        assert(ts.progress() == 1.0f);

        // Release => halfway through 100 ms (2400 samples) progress is ~0.5, then reaches 0.0.
        for (int i = 0; i < 2400; ++i) {
            const float x = 0.5f * std::sin(6.2831853f * 400.0f * float(i) / kSr);
            const float y = ts.process(x, false);
            assert(std::isfinite(y) && y >= -8.0f && y <= 8.0f);
        }
        assert(std::fabs(ts.progress() - 0.5f) < 0.02f);
        for (int i = 0; i < 3600; ++i) {
            const float x = 0.5f * std::sin(6.2831853f * 400.0f * float(i) / kSr);
            ts.process(x, false);
        }
        assert(ts.progress() == 0.0f);

        // Fallback when Start Time == 0: uses Stop Time (200 ms) so Stop/Start always ramps up.
        ts.configure(1, 200.0f, 0.0f, 0.0f, 100.0f);
        for (int i = 0; i < 10000; ++i) ts.process(0.3f, true);
        assert(ts.progress() == 1.0f);
        for (int i = 0; i < 4800; ++i) ts.process(0.3f, false); // 100 ms = half of 200 ms
        assert(std::fabs(ts.progress() - 0.5f) < 0.02f);
        for (int i = 0; i < 6000; ++i) ts.process(0.3f, false);
        assert(ts.progress() == 0.0f);
    }

    // 4. Mode 2 (Bounce): decelerates to 1.0 then bounces back to 0.0 while held.
    {
        TapeStop ts;
        ts.reset(kSr);
        ts.configure(2, 100.0f, 100.0f, 0.0f, 100.0f);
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

    // 5. Mode 3 (Half): decelerates to 0.5x speed and holds indefinitely without wrapping crash.
    {
        TapeStop ts;
        ts.reset(kSr);
        ts.configure(3, 50.0f, 50.0f, 0.0f, 100.0f);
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
