#include "../src/tuner.h"
#include <cmath>
#include <cstdio>

int main()
{
    constexpr double tones[] = {41.2034, 55, 82.4069, 110, 146.832, 195.998,
                               246.942, 329.628, 659.255, 1318.51, 82.4069 * 1.005};
    Tuner tuner;
    int failures = 0;
    for (double hz : tones) {
        tuner.reset();
        for (int i = 0; i < 48000; ++i)
            tuner.sample(float(0.3 * std::sin(6.283185307179586 * hz * i / 48000)));
        const uint32_t word = tuner.pitch();
        const double cents = word ? 1200 * std::log2((word / 32.0) / hz) : 10000;
        if (!word || std::abs(cents) > 1.0) {
            std::printf("Tuner %.3f Hz: %.2f cents error\n", hz, cents);
            ++failures;
        }
        for (int i = 0; i < 24000; ++i) tuner.sample(0.f);
        if (tuner.pitch()) {
            std::puts("Tuner failed to clear on silence");
            ++failures;
        }
    }
    return failures ? 1 : 0;
}
