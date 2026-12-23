#include "../algorithms/unusual-fxs-dsp/src/glitch_repeater.h"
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

float rms_sine(const float *buf, int n) {
    double sum = 0.0;
    for (int i = 0; i < n; ++i) sum += double(buf[i]) * double(buf[i]);
    return float(std::sqrt(sum / double(n)));
}

} // namespace

int main() {
    using namespace momentary_fx;

    // Memory footprint check: compact int16_t ring buffer (~128 KB).
    check(sizeof(GlitchRepeater) <= 135000, "GlitchRepeater fits compact FAST RAM budget");

    constexpr float kFs = 48000.0f;
    constexpr float kTwoPi = 6.2831853f;

    // 1. Dry bypass & separate Dry/Wet level behavior.
    {
        GlitchRepeater g;
        g.reset(kFs);
        g.configure(GlitchRepeater::kModeRepeat, true, 120.0f, 2, 100.0f, 0.0f, 0.0f, 100.0f, 0.0f, 100.0f);
        for (int i = 0; i < 2000; ++i) {
            const float x = 0.6f * std::sin(kTwoPi * 330.0f * (float(i) / kFs));
            const float y = g.process(x, false);
            check(std::fabs(y - x) < 1e-6f, "idle bypass matches dry input");
        }

        // Dry = 100%, Wet = 0% returns pure dry even while active.
        g.configure(GlitchRepeater::kModeRepeat, true, 120.0f, 2, 100.0f, 12.0f, 50.0f, 100.0f, 100.0f, 0.0f);
        for (int i = 0; i < 4000; ++i) {
            const float x = 0.5f * std::sin(kTwoPi * 440.0f * (float(i) / kFs));
            const float y = g.process(x, true);
            check(std::fabs(y - x) < 1e-6f, "Dry=100/Wet=0 returns pure dry");
        }

        // Dry = 100%, Wet = 100% sums live dry input + captured wet loop simultaneously.
        g.reset(kFs);
        g.configure(GlitchRepeater::kModeRepeat, true, 120.0f, 2, 50.0f, 0.0f, 0.0f, 100.0f, 100.0f, 100.0f);
        for (int i = 0; i < 4800; ++i) {
            g.process(0.5f, false); // capture constant +0.5
        }
        // Now play live dry +0.4 over captured +0.5 loop -> expect ~+0.9 after 5ms fade-in.
        for (int i = 0; i < 500; ++i) g.process(0.4f, true);
        const float sum_out = g.process(0.4f, true);
        check(std::fabs(sum_out - 0.9f) < 0.02f, "Dry=100/Wet=100 sums live dry + captured loop");
    }

    // 2. Smooth 5ms active/bypass crossfade (no sudden jump when toggling).
    {
        GlitchRepeater g;
        g.reset(kFs);
        g.configure(GlitchRepeater::kModeRepeat, true, 120.0f, 2, 50.0f, 0.0f, 0.0f, 100.0f, 0.0f, 100.0f);
        for (int i = 0; i < 4800; ++i) {
            g.process(0.8f, false);
        }
        // Toggle active with live input = -0.8f; first sample should barely move from -0.8f.
        const float first_on = g.process(-0.8f, true);
        check(std::fabs(first_on - (-0.8f)) < 0.02f, "smooth rising crossfade");
        for (int i = 0; i < 500; ++i) g.process(-0.8f, true);
        const float full_on = g.process(-0.8f, true);
        check(full_on > 0.7f, "full wet after 5ms fade-in");

        // Toggle off; should smoothly return to dry (-0.8f) over 5ms.
        const float first_off = g.process(-0.8f, false);
        check(std::fabs(first_off - full_on) < 0.02f, "smooth falling crossfade");
        for (int i = 0; i < 300; ++i) g.process(-0.8f, false);
        const float full_off = g.process(-0.8f, false);
        check(std::fabs(full_off - (-0.8f)) < 1e-5f, "returns to dry after release");
    }

    // 3. Mode 0 (Repeat): infinite hold at decay=100%, fade at decay=20%, and speed_st pitch shift.
    {
        GlitchRepeater g;
        g.reset(kFs);
        // BPM mode: 120 BPM, div=2 (1/16) => 125 ms = 6000 samples.
        g.configure(GlitchRepeater::kModeRepeat, false, 120.0f, 2, 100.0f, 0.0f, 0.0f, 100.0f, 0.0f, 100.0f);
        for (int i = 0; i < 12000; ++i) {
            g.process(0.5f * std::sin(kTwoPi * 400.0f * (float(i) / kFs)), false);
        }
        // Hold active for 2 seconds with silent input; decay=100% must sustain strongly with zero fadeout.
        float early_buf[2400]{};
        float late_buf[2400]{};
        for (int i = 0; i < 96000; ++i) {
            const float y = g.process(0.0f, true);
            check(std::isfinite(y) && std::fabs(y) <= 8.0f, "repeat finite");
            if (i >= 1200 && i < 3600) early_buf[i - 1200] = y;
            if (i >= 96000 - 2400) late_buf[i - (96000 - 2400)] = y;
        }
        const float early_rms = rms_sine(early_buf, 2400);
        const float hold_rms = rms_sine(late_buf, 2400);
        check(early_rms > 0.30f, "repeat captures pre-ON audio at full level");
        check(hold_rms > 0.30f && std::fabs(hold_rms - early_rms) < 0.02f,
              "repeat decay=100% sustains endlessly with zero attenuation");

        // Distinct pre-ON burst immediately before active=true must repeat endlessly while input is silent.
        g.reset(kFs);
        g.configure(GlitchRepeater::kModeRepeat, true, 120.0f, 2, 125.0f, 0.0f, 0.0f, 100.0f, 0.0f, 100.0f);
        // Feed 0.5s of silence, then a 125ms (6000-sample) 500 Hz burst right before ON.
        for (int i = 0; i < 24000; ++i) g.process(0.0f, false);
        for (int i = 0; i < 6000; ++i) {
            g.process(0.6f * std::sin(kTwoPi * 500.0f * (float(i) / kFs)), false);
        }
        // Now hold active for 2.5 seconds with silence as live input.
        float burst_early[2400]{};
        float burst_late[2400]{};
        for (int i = 0; i < 120000; ++i) {
            const float y = g.process(0.0f, true);
            if (i >= 600 && i < 3000) burst_early[i - 600] = y;
            if (i >= 120000 - 2400) burst_late[i - (120000 - 2400)] = y;
        }
        const float be_rms = rms_sine(burst_early, 2400);
        const float bl_rms = rms_sine(burst_late, 2400);
        check(be_rms > 0.35f && std::fabs(bl_rms - be_rms) < 0.02f,
              "pre-ON burst loops endlessly at full level");

        // Now test decay=20% fades out.
        g.reset(kFs);
        g.configure(GlitchRepeater::kModeRepeat, true, 120.0f, 2, 100.0f, 0.0f, 0.0f, 20.0f, 0.0f, 100.0f);
        for (int i = 0; i < 10000; ++i) {
            g.process(0.5f * std::sin(kTwoPi * 400.0f * (float(i) / kFs)), false);
        }
        for (int i = 0; i < 48000; ++i) {
            const float y = g.process(0.0f, true);
            if (i >= 48000 - 2400) late_buf[i - (48000 - 2400)] = y;
        }
        const float faded_rms = rms_sine(late_buf, 2400);
        check(faded_rms < 0.05f, "repeat decay=20% fades out");

        // Speed +12 st doubles zero-crossing rate of a 250 Hz tone -> ~500 Hz.
        g.reset(kFs);
        g.configure(GlitchRepeater::kModeRepeat, true, 120.0f, 2, 200.0f, 12.0f, 0.0f, 100.0f, 0.0f, 100.0f);
        for (int i = 0; i < 12000; ++i) {
            g.process(0.5f * std::sin(kTwoPi * 250.0f * (float(i) / kFs)), false);
        }
        float prev = 0.0f;
        int crossings = 0;
        for (int i = 0; i < 24000; ++i) {
            const float y = g.process(0.0f, true);
            if (i >= 1000 && prev < 0.0f && y >= 0.0f) ++crossings;
            prev = y;
        }
        // ~23000 samples = 0.479s at 500 Hz => ~240 crossings.
        check(crossings > 200 && crossings < 280, "speed +12st doubles frequency");
    }

    // 4. Mode 1 (Reverse): plays a rising ramp backwards (falling slope).
    {
        GlitchRepeater g;
        g.reset(kFs);
        g.configure(GlitchRepeater::kModeReverse, true, 120.0f, 2, 100.0f, 0.0f, 0.0f, 100.0f, 0.0f, 100.0f);
        // Feed a 4800-sample rising ramp from -0.8 to +0.8.
        for (int i = 0; i < 4800; ++i) {
            const float ramp = -0.8f + 1.6f * (float(i) / 4799.0f);
            g.process(ramp, false);
        }
        // Let 5ms crossfade settle (240 samples), then check middle portion is descending.
        float prev = 0.0f;
        int descending = 0;
        for (int i = 0; i < 2000; ++i) {
            const float y = g.process(0.0f, true);
            check(std::isfinite(y), "reverse finite");
            if (i > 400 && i < 1800 && y < prev) ++descending;
            prev = y;
        }
        check(descending > 1000, "reverse mode plays backwards");
    }

    // 5. Mode 2 (Freeze): smooth infinite sustain with bounded sample-to-sample steps.
    {
        GlitchRepeater g;
        g.reset(kFs);
        g.configure(GlitchRepeater::kModeFreeze, true, 120.0f, 2, 80.0f, 0.0f, 0.0f, 100.0f, 0.0f, 100.0f);
        for (int i = 0; i < 9600; ++i) {
            g.process(0.5f * std::sin(kTwoPi * 220.0f * (float(i) / kFs)), false);
        }
        float prev = 0.0f;
        float max_delta = 0.0f;
        float late_buf[2400]{};
        for (int i = 0; i < 72000; ++i) {
            const float y = g.process(0.0f, true);
            check(std::isfinite(y) && std::fabs(y) <= 8.0f, "freeze finite");
            if (i > 500) {
                const float d = std::fabs(y - prev);
                if (d > max_delta) max_delta = d;
            }
            if (i >= 72000 - 2400) late_buf[i - (72000 - 2400)] = y;
            prev = y;
        }
        check(rms_sine(late_buf, 2400) > 0.15f, "freeze sustains chord/tone");
        check(max_delta < 0.25f, "freeze has no harsh clicks");
    }

    // 6. Mode 3 (Scatter): distinct from plain Repeat, deterministic, non-silent, bounded.
    {
        GlitchRepeater g_rep, g_scat;
        g_rep.reset(kFs);
        g_scat.reset(kFs);
        g_rep.configure(GlitchRepeater::kModeRepeat, true, 120.0f, 2, 60.0f, 0.0f, 0.0f, 100.0f, 0.0f, 100.0f);
        g_scat.configure(GlitchRepeater::kModeScatter, true, 120.0f, 2, 60.0f, 0.0f, 80.0f, 100.0f, 0.0f, 100.0f);

        for (int i = 0; i < 16000; ++i) {
            const float x = 0.4f * std::sin(kTwoPi * (180.0f + 0.02f * i) * (float(i) / kFs));
            g_rep.process(x, false);
            g_scat.process(x, false);
        }
        double diff_acc = 0.0;
        double energy_acc = 0.0;
        for (int i = 0; i < 24000; ++i) {
            const float yr = g_rep.process(0.0f, true);
            const float ys = g_scat.process(0.0f, true);
            check(std::isfinite(ys) && std::fabs(ys) <= 8.0f, "scatter finite");
            diff_acc += std::fabs(double(ys - yr));
            energy_acc += double(ys) * double(ys);
        }
        check(energy_acc > 10.0, "scatter produces audio");
        check(diff_acc > 50.0, "scatter differs from plain repeat");
    }

    // 7. NaN / Inf / extreme amplitude resilience across all modes.
    {
        const float nan_v = std::numeric_limits<float>::quiet_NaN();
        const float inf_v = std::numeric_limits<float>::infinity();
        for (int mode = 0; mode < 4; ++mode) {
            GlitchRepeater g;
            g.reset(kFs);
            g.configure(mode, false, 40.0f, 0, 500.0f, -12.0f, 100.0f, 50.0f, 100.0f, 100.0f);
            for (int i = 0; i < 6000; ++i) {
                float x = 0.5f * std::sin(float(i) * 0.05f);
                if (i % 997 == 0) x = nan_v;
                else if (i % 997 == 1) x = inf_v;
                else if (i % 997 == 2) x = -inf_v;
                else if (i % 997 == 3) x = 100.0f;
                const bool active = (i % 2000) >= 1000;
                const float y = g.process(x, active);
                check(std::isfinite(y) && y >= -8.0f && y <= 8.0f, "glitch NaN/Inf safe");
            }
        }
    }

    std::puts("glitch tests passed");
    return 0;
}
