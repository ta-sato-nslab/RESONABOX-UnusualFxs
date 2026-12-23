#include "../algorithms/unusual-fxs-dsp/src/slicer.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

static void check(bool condition, const char* message) {
    if (!condition) { std::fprintf(stderr, "FAIL: %s\n", message); std::exit(1); }
}

static int measure_step_samples(int pattern, float quarter_ms) {
    momentary_fx::Slicer slicer;
    slicer.reset(48000.0f);
    slicer.configure(pattern, 120.0f, quarter_ms, true);
    int samples = 0;
    while (slicer.step() == 0 && samples < 100000) {
        slicer.process(1.0f, true);
        ++samples;
    }
    return samples;
}

int main() {
    momentary_fx::Slicer slicer;
    slicer.reset(48000.0f);
    slicer.configure(0, 120.0f, 500.0f, false);
    check(slicer.process(0.7f, false) == 0.7f, "idle dry");
    // At 120 BPM a 32nd lasts 3000 samples, with 1500 samples on.
    for (int i = 0; i < 6000; ++i) {
        float y = slicer.process(1.0f, true);
        check(std::isfinite(y) && y >= 0 && y <= 1, "bounded gate");
        if (i % 3000 == 500) check(y > 0.99f, "note on");
        if (i % 3000 == 2000) check(y < 0.01f, "note off");
    }
    for (int i = 0; i < 300; ++i) slicer.process(1.0f, false);
    check(slicer.process(0.7f, false) == 0.7f, "release dry");
    for (int i = 0; i < 500; ++i) slicer.process(1.0f, true);
    check(slicer.process(1.0f, true) > 0.99f, "retrigger starts on");

    // In direct_ms mode, Time is the quarter-note duration:
    // 1/32 (pattern 0) must be 2x faster than 1/16 (pattern 1) and 4x faster than 1/8 (pattern 2).
    const int s32 = measure_step_samples(0, 400.0f); // 400ms / 8 = 50ms = 2400 samples
    const int s16 = measure_step_samples(1, 400.0f); // 400ms / 4 = 100ms = 4800 samples
    const int s8  = measure_step_samples(2, 400.0f); // 400ms / 2 = 200ms = 9600 samples
    check(std::abs(s32 - 2400) <= 1, "direct_ms 1/32 step length");
    check(std::abs(s16 - 4800) <= 1, "direct_ms 1/16 step length");
    check(std::abs(s8  - 9600) <= 1, "direct_ms 1/8 step length");
    check(std::abs(s16 - s32 * 2) <= 2 && std::abs(s8 - s32 * 4) <= 4, "direct_ms division ratios 1/32 : 1/16 : 1/8");

    // Most significant bit is the first step in each 16-step rhythm.
    const unsigned masks[] = {0xffff, 0xffff, 0xffff, 0x9249, 0xc8c8, 0x82d2};
    const float quarter_for_20ms_step[] = {160.0f, 80.0f, 40.0f, 80.0f, 80.0f, 80.0f};
    for (int pattern = 0; pattern < 6; ++pattern) {
        slicer.reset(48000.0f);
        slicer.configure(pattern, 40.0f, quarter_for_20ms_step[pattern], true);
        for (int step = 0; step < 16; ++step) {
            float middle = 0, late = 0;
            for (int i = 0; i < 960; ++i) {
                float y = slicer.process(1.0f, true);
                if (i == 250) middle = y;
                if (i == 700) late = y;
            }
            check(late < 0.01f, "direct length off half");
            bool on = (masks[pattern] & (1u << (15 - step))) != 0;
            check(on ? middle > 0.99f : middle < 0.01f, "rhythm step");
        }
    }
    std::puts("slicer tests passed");
}
