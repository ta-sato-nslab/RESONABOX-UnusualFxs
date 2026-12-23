#include "../algorithms/unusual-fxs-dsp/src/retrorizer.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

namespace {

void check(bool condition, const char *message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

float measure_tone_rms(momentary_fx::Retrorizer &r, float freq_hz, float fs, int warmup, int measure) {
    constexpr float kTwoPi = 6.2831853f;
    double sum = 0.0;
    for (int i = 0; i < warmup + measure; ++i) {
        const float x = 0.5f * std::sin(kTwoPi * freq_hz * (float(i) / fs));
        const float y = r.process(x, true);
        check(std::isfinite(y) && y >= -8.0f && y <= 8.0f, "tone output finite");
        if (i >= warmup) {
            sum += double(y) * double(y);
        }
    }
    return float(std::sqrt(sum / double(measure)));
}

} // namespace

int main() {
    using namespace momentary_fx;

    // Memory footprint check: <= 8 KB.
    check(sizeof(Retrorizer) <= 8192, "Retrorizer fits <= 8 KB budget");

    constexpr float kFs = 48000.0f;
    constexpr float kTwoPi = 6.2831853f;

    // 1. Dry bypass, mix=0%, and smooth 5ms active/bypass crossfade.
    {
        Retrorizer r;
        r.reset(kFs);
        r.configure(Retrorizer::kBandPhone, 300.0f, 3000.0f, 50.0f, 50.0f, 50.0f, 2.0f, 50.0f, 100.0f);
        for (int i = 0; i < 1000; ++i) {
            const float x = 0.4f * std::sin(kTwoPi * 440.0f * (float(i) / kFs));
            const float y = r.process(x, false);
            check(std::fabs(y - x) < 1e-6f, "idle bypass exact dry");
        }

        // Smooth ramp on toggle.
        const float x_step = 0.7f;
        const float y_first = r.process(x_step, true);
        check(std::fabs(y_first - x_step) < 0.03f, "smooth active fade-in");
        for (int i = 0; i < 600; ++i) r.process(x_step, true);
        for (int i = 0; i < 400; ++i) r.process(x_step, false);
        const float y_after_off = r.process(x_step, false);
        check(std::fabs(y_after_off - x_step) < 1e-5f, "returns to exact dry after release");

        // Mix = 0% always returns dry.
        r.configure(Retrorizer::kBandPhone, 300.0f, 3000.0f, 100.0f, 100.0f, 100.0f, 4.0f, 100.0f, 0.0f);
        for (int i = 0; i < 2000; ++i) {
            const float x = 0.5f * std::sin(kTwoPi * 500.0f * (float(i) / kFs));
            const float y = r.process(x, true);
            check(std::fabs(y - x) < 1e-6f, "mix=0 returns dry");
        }
    }

    // 2. Low Cut and High Cut 2-pole SVF filtering.
    {
        Retrorizer r;
        r.reset(kFs);
        r.configure(Retrorizer::kBandWide, 1000.0f, 12000.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 100.0f);
        const float low_rms = measure_tone_rms(r, 100.0f, kFs, 2400, 4800);
        const float mid_rms = measure_tone_rms(r, 2000.0f, kFs, 2400, 4800);
        check(low_rms < mid_rms * 0.15f, "low cut attenuates 100 Hz");

        r.reset(kFs);
        r.configure(Retrorizer::kBandWide, 60.0f, 1000.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 100.0f);
        const float pass_rms = measure_tone_rms(r, 300.0f, kFs, 2400, 4800);
        const float hi_rms = measure_tone_rms(r, 6000.0f, kFs, 2400, 4800);
        check(hi_rms < pass_rms * 0.15f, "high cut attenuates 6 kHz");
    }

    // 3. Band presets (Wide / Radio / Phone / Lo-Fi) have distinct spectral characters.
    {
        Retrorizer r_wide, r_phone, r_lofi;
        r_wide.reset(kFs);
        r_phone.reset(kFs);
        r_lofi.reset(kFs);
        r_wide.configure(Retrorizer::kBandWide, 100.0f, 10000.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 100.0f);
        r_phone.configure(Retrorizer::kBandPhone, 100.0f, 10000.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 100.0f);
        r_lofi.configure(Retrorizer::kBandLoFi, 100.0f, 10000.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 100.0f);

        const float wide_1k = measure_tone_rms(r_wide, 1250.0f, kFs, 2400, 4800);
        const float wide_6k = measure_tone_rms(r_wide, 6000.0f, kFs, 2400, 4800);
        const float phone_1k = measure_tone_rms(r_phone, 1250.0f, kFs, 2400, 4800);
        const float phone_6k = measure_tone_rms(r_phone, 6000.0f, kFs, 2400, 4800);
        const float lofi_6k = measure_tone_rms(r_lofi, 6000.0f, kFs, 2400, 4800);

        check((phone_1k / (phone_6k + 1e-6f)) > (wide_1k / (wide_6k + 1e-6f)) * 2.0f,
              "Phone band emphasizes mid over highs compared to Wide");
        check(lofi_6k < wide_6k * 0.85f, "Lo-Fi band is darker than Wide at 6 kHz");
    }

    // 4. Drive: saturation with controlled output and zero DC on silence.
    {
        Retrorizer r;
        r.reset(kFs);
        r.configure(Retrorizer::kBandWide, 60.0f, 12000.0f, 100.0f, 0.0f, 0.0f, 1.0f, 0.0f, 100.0f);
        for (int i = 0; i < 2000; ++i) {
            const float y = r.process(0.0f, true);
            check(std::fabs(y) < 1e-5f, "drive produces zero DC on silence");
        }
        float peak = 0.0f;
        for (int i = 0; i < 4800; ++i) {
            const float x = 1.0f * std::sin(kTwoPi * 440.0f * (float(i) / kFs));
            const float y = r.process(x, true);
            if (std::fabs(y) > peak) peak = std::fabs(y);
        }
        check(peak > 0.2f && peak < 1.5f, "drive makeup keeps output bounded");
    }

    // 5. Crush: sample-and-hold creates consecutive identical samples.
    {
        Retrorizer r;
        r.reset(kFs);
        r.configure(Retrorizer::kBandWide, 60.0f, 12000.0f, 0.0f, 100.0f, 0.0f, 1.0f, 0.0f, 100.0f);
        int identical_pairs = 0;
        float prev = 0.0f;
        for (int i = 0; i < 4800; ++i) {
            const float x = 0.6f * std::sin(kTwoPi * 440.0f * (float(i) / kFs));
            const float y = r.process(x, true);
            if (i > 500 && y == prev) ++identical_pairs;
            prev = y;
        }
        check(identical_pairs > 3500, "crush=100% holds samples (sample-rate reduction)");
    }

    // 6. Tape Warble: modulates phase smoothly without clicks.
    {
        Retrorizer r_dry, r_warble;
        r_dry.reset(kFs);
        r_warble.reset(kFs);
        r_dry.configure(Retrorizer::kBandWide, 60.0f, 12000.0f, 0.0f, 0.0f, 0.0f, 3.0f, 0.0f, 100.0f);
        r_warble.configure(Retrorizer::kBandWide, 60.0f, 12000.0f, 0.0f, 0.0f, 80.0f, 3.0f, 0.0f, 100.0f);

        double diff = 0.0;
        float prev = 0.0f;
        float max_delta = 0.0f;
        for (int i = 0; i < 24000; ++i) {
            const float x = 0.5f * std::sin(kTwoPi * 440.0f * (float(i) / kFs));
            const float yd = r_dry.process(x, true);
            const float yw = r_warble.process(x, true);
            check(std::isfinite(yw) && std::fabs(yw) <= 8.0f, "warble finite");
            if (i > 1200) {
                diff += std::fabs(double(yw - yd));
                const float d = std::fabs(yw - prev);
                if (d > max_delta) max_delta = d;
            }
            prev = yw;
        }
        check(diff > 1000.0, "warble visibly modulates signal");
        check(max_delta < 0.15f, "warble modulation is click-free");
    }

    // 7. Dropout: deterministic smooth dips below normal amplitude, no harsh clicks.
    {
        Retrorizer r;
        r.reset(kFs);
        r.configure(Retrorizer::kBandWide, 60.0f, 12000.0f, 0.0f, 0.0f, 0.0f, 1.0f, 95.0f, 100.0f);
        float min_env = 10.0f;
        float max_env = 0.0f;
        float max_step = 0.0f;
        float prev = 0.0f;
        // Measure over 2 seconds of 1 kHz tone in 240-sample windows.
        for (int w = 0; w < 400; ++w) {
            double sq = 0.0;
            for (int i = 0; i < 240; ++i) {
                const int idx = w * 240 + i;
                const float x = 0.5f * std::sin(kTwoPi * 1000.0f * (float(idx) / kFs));
                const float y = r.process(x, true);
                if (idx > 600) {
                    const float step = std::fabs(y - prev);
                    if (step > max_step) max_step = step;
                }
                prev = y;
                sq += double(y) * double(y);
            }
            if (w > 5) {
                const float env = float(std::sqrt(sq / 240.0));
                if (env < min_env) min_env = env;
                if (env > max_env) max_env = env;
            }
        }
        check(max_env > 0.30f && min_env < max_env * 0.70f, "dropout causes measurable dips");
        check(max_step < 0.20f, "dropout dips are smooth without clicks");
    }

    // 8. Off Time (off_time_ms == 0 fast off vs off_time_ms > 0 smooth gradual release) + clean non-warbly default.
    {
        Retrorizer r;
        r.reset(kFs);
        // Clean simple lo-fi default: Band=Radio(1), LowCut=300, HighCut=3200, Drive=25, Crush=0, Warble=0, Dropout=0, Mix=100, OffTime=0
        r.configure(Retrorizer::kBandRadio, 300.0f, 3200.0f, 25.0f, 0.0f, 0.0f, 1.5f, 0.0f, 100.0f, 0.0f);
        check(r.progress() == 0.0f, "initial progress is 0");
        for (int i = 0; i < 480; ++i) {
            r.process(0.5f * std::sin(kTwoPi * 1000.0f * (float(i) / kFs)), true);
        }
        check(r.progress() > 0.999f, "progress reaches 1.0 after 5ms ON");

        // Verify steady, non-warbly periodic output (two consecutive periods of 1 kHz = 48 samples match closely).
        float period_a[48]{};
        float period_b[48]{};
        for (int i = 0; i < 4800; ++i) {
            const float x = 0.5f * std::sin(kTwoPi * 1000.0f * (float(i) / kFs));
            const float y = r.process(x, true);
            if (i >= 4800 - 96 && i < 4800 - 48) period_a[i - (4800 - 96)] = y;
            if (i >= 4800 - 48) period_b[i - (4800 - 48)] = y;
        }
        float max_period_diff = 0.0f;
        for (int i = 0; i < 48; ++i) {
            const float d = std::fabs(period_a[i] - period_b[i]);
            if (d > max_period_diff) max_period_diff = d;
        }
        check(max_period_diff < 1e-3f, "clean non-warbly default has zero pitch wobble or dropouts");

        // Fast OFF (off_time_ms = 0): drops to 0 within ~5 ms (240 samples).
        for (int i = 0; i < 300; ++i) r.process(0.0f, false);
        check(r.progress() == 0.0f, "off_time_ms=0 returns to 0 rapidly");

        // Gradual OFF (off_time_ms = 500 ms = 24000 samples): linear fade of progress() and mix back to dry.
        r.configure(Retrorizer::kBandRadio, 300.0f, 3200.0f, 25.0f, 0.0f, 0.0f, 1.5f, 0.0f, 100.0f, 500.0f);
        for (int i = 0; i < 480; ++i) r.process(0.5f, true);
        check(r.progress() > 0.999f, "active progress is 1.0 before gradual off");

        for (int i = 0; i < 12000; ++i) r.process(0.5f, false); // 250 ms = half of 500 ms
        check(std::fabs(r.progress() - 0.5f) < 0.01f, "off_time_ms=500ms is at ~0.5 progress at 250ms");

        for (int i = 0; i < 12100; ++i) r.process(0.5f, false); // > 500 ms total
        check(r.progress() == 0.0f, "off_time_ms=500ms reaches 0.0 cleanly");
        const float dry_check = r.process(0.42f, false);
        check(std::fabs(dry_check - 0.42f) < 1e-6f, "gradual off returns to exact dry at 0");

        // Long release (off_time_ms = 20000 ms = 20.0 s): after 2.0 s (96000 samples) progress should be ~0.90.
        r.configure(Retrorizer::kBandRadio, 300.0f, 3200.0f, 25.0f, 0.0f, 0.0f, 1.5f, 0.0f, 100.0f, 20000.0f);
        for (int i = 0; i < 480; ++i) r.process(0.5f, true);
        for (int i = 0; i < 96000; ++i) r.process(0.5f, false);
        check(std::fabs(r.progress() - 0.9f) < 0.01f, "off_time_ms=20000ms supports full 20.0s release");
    }

    // 9. NaN / Inf / extreme amplitude resilience across all band presets.
    {
        const float nan_v = std::numeric_limits<float>::quiet_NaN();
        const float inf_v = std::numeric_limits<float>::infinity();
        for (int band = 0; band < 4; ++band) {
            Retrorizer r;
            r.reset(kFs);
            r.configure(band, 1200.0f, 800.0f, 100.0f, 100.0f, 100.0f, 8.0f, 100.0f, 100.0f, 250.0f);
            for (int i = 0; i < 4000; ++i) {
                float x = 0.5f * std::sin(float(i) * 0.07f);
                if (i % 701 == 0) x = nan_v;
                else if (i % 701 == 1) x = inf_v;
                else if (i % 701 == 2) x = -inf_v;
                else if (i % 701 == 3) x = 500.0f;
                const bool active = (i % 1000) >= 300;
                const float y = r.process(x, active);
                check(std::isfinite(y) && y >= -8.0f && y <= 8.0f, "retrorizer NaN/Inf safe");
            }
        }
    }

    std::puts("retrorizer tests passed");
    return 0;
}
