#include "../src/midi_clock.h"
#include <cassert>
#include <cstdint>

using momentary_fx::MidiClock;

int main() {
    MidiClock clock;
    assert(clock.bpm(0) == 0);
    // 120 BPM, with integer-millisecond quantization.
    for (uint32_t i = 0; i <= 48; ++i)
        clock.tick(1, i * 60000 / (120 * 24));
    assert(clock.bpm(1000) == 120);
    assert(clock.bpm(1751) == 0);

    MidiClock jitter;
    for (uint32_t i = 0; i <= 48; ++i) {
        uint32_t t = i * 60000 / (100 * 24);
        if (i % 2) ++t;
        jitter.tick(2, t);
    }
    assert(jitter.bpm(1200) == 100);

    MidiClock sources;
    for (uint32_t i = 0; i <= 48; ++i) {
        uint32_t t = i * 60000 / (120 * 24);
        sources.tick(11, t);
        sources.tick(11, t); // duplicate timestamp
        sources.tick(22, t + 1); // another live stream
    }
    assert(sources.bpm(1001) == 120);
    assert(sources.bpm(1750) == 0);
    for (uint32_t i = 0; i <= 24; ++i)
        sources.tick(22, 1800 + i * 60000 / (90 * 24));
    assert(sources.bpm(2500) == 90);

    MidiClock rollover;
    const uint32_t start = UINT32_MAX - 400;
    for (uint32_t i = 0; i <= 48; ++i)
        rollover.tick(0, start + i * 60000 / (120 * 24));
    assert(rollover.bpm(start + 1000) == 120);
    assert(rollover.bpm(start + 1751) == 0);
}
