#include "../algorithms/unusual-fxs-dsp/src/pitch.h"
#include <cassert>
#include <cmath>

namespace {
void check_octave(float semitones, int expected_hz)
{
    momentary_fx::Pitch pitch;
    pitch.reset(48000.0f);
    float previous = 0.0f;
    int crossings = 0;
    for (int i = 0; i < 52800; ++i) {
        const float input = 0.5f * std::sin(6.2831853f * 250.0f * (float(i) / 48000.0f));
        const float output = pitch.process(input, true, semitones, 10.0f, 100.0f, 0.0f);
        if (i >= 4800 && previous < 0.0f && output >= 0.0f) ++crossings;
        previous = output;
    }
    assert(std::abs(crossings - expected_hz) <= 2);
}
}

int main() {
    using namespace momentary_fx;
    assert(Pitch::curve(0.f, 100.f) == 0.f);
    assert(Pitch::curve(1.f, -100.f) == 1.f);
    assert(std::fabs(Pitch::curve(.5f, 100.f) - .75f) < 1e-6f);
    assert(std::fabs(Pitch::curve(.5f, -100.f) - .25f) < 1e-6f);
    Pitch p;
    p.reset(48000.f);
    for (int i=0; i<2400; ++i) p.process(0.f, true, 12.f, 100.f, 100.f, 0.f);
    assert(std::fabs(p.position() - .5f) < .002f);
    float before = p.position();
    p.process(0.f, false, 12.f, 100.f, 100.f, 0.f);
    assert(p.position() < before && before - p.position() < .001f);
    for (int i=0; i<5000; ++i) p.process(0.f, false, 12.f, 100.f, 100.f, 0.f);
    assert(p.position() == 0.f);
    p.reset(44100.f);
    for (int i=0; i<10000; ++i) {
        float x = std::sin(i * .03f);
        float y = p.process(x, true, 24.f, 10.f, 0.f, 100.f);
        assert(std::fabs(x-y) < 1e-6f);
    }
    for (int i=0; i<100000; ++i)
        assert(std::isfinite(p.process(8.f * std::sin(i*.13f), (i%8000)<4000, -24.f, 10.f, 100.f, -100.f)));
    check_octave(12.0f, 500);
    check_octave(-12.0f, 125);
}
