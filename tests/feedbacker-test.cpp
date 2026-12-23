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

    // 2. Silence safety: even at 100% feedback & drive, pure silence for 3s stays silent (no phantom howl).
    {
        Feedbacker fb;
        fb.reset(kSr);
        fb.configure(100.0f, 80.0f, 100.0f, 100.0f, 50.0f, 100.0f, 100.0f);
        float max_abs = 0.0f;
        for (int i = 0; i < 144000; ++i) { // 3.0 s
            const float y = fb.process(0.0f, true);
            assert(std::isfinite(y));
            if (std::fabs(y) > max_abs) max_abs = std::fabs(y);
        }
        assert(max_abs < 1e-4f);
    }

    // 3. Real-world guitar scenario with defaults (Feedback=75%, Drive=50%, Rise=3.0s, Return=50ms, Mix=100%):
    //    0.35s guitar-like tone burst (amp 0.25), then 3.5s silence while active=true.
    //    Output at t = 3.0..3.5s must be strongly sustained (no fading out / 尻つぼみ),
    //    and releasing (active=false) decays cleanly over Return (50 ms).
    {
        Feedbacker fb;
        fb.reset(kSr);
        fb.configure(75.0f, 55.0f, 160.0f, 50.0f, 3000.0f, 50.0f, 100.0f);
        const int burst_samples = int(0.35f * kSr);
        const int total_on = int(3.85f * kSr); // 0.35s burst + 3.5s silence
        const int measure_start = int(3.35f * kSr); // t = 3.0..3.5s into silence
        double sum_sq = 0.0;
        int measure_count = 0;
        for (int i = 0; i < total_on; ++i) {
            const float x = (i < burst_samples)
                ? 0.25f * std::sin(6.2831853f * 330.0f * float(i) / kSr)
                : 0.0f;
            const float y = fb.process(x, true);
            assert(std::isfinite(y) && y >= -8.0f && y <= 8.0f);
            if (i >= measure_start) {
                sum_sq += double(y) * double(y);
                ++measure_count;
            }
        }
        const double rms = std::sqrt(sum_sq / double(measure_count));
        assert(rms > 0.20 && rms < 0.95);
        assert(fb.envelope() == 1.0f);

        // Release returns smoothly to 0 over Return (50 ms = 2400 samples).
        float end_max = 0.0f;
        for (int i = 0; i < 6000; ++i) {
            const float y = fb.process(0.0f, false);
            assert(std::isfinite(y) && y >= -8.0f && y <= 8.0f);
            if (i >= 4000 && std::fabs(y) > end_max) end_max = std::fabs(y);
        }
        assert(fb.envelope() == 0.0f);
        assert(end_max < 1e-4f);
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
