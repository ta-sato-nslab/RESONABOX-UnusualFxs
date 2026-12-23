#include <cassert>
#include <cmath>
#include <cstring>
#include "../algorithms/unusual-fxs-dsp/src/strobe.h"
#include "../algorithms/unusual-fxs-dsp/src/strobe_view.h"

static uint32_t word(float cents) {
    return static_cast<uint32_t>(440.f * std::pow(2.f, cents / 1200.f) * 32.f + .5f);
}

namespace {
struct DrawCapture {
    const char *expected;
    bool found;
    int calls;
    int rails;
    int bars;
    int needle_x;
};

void capture_text(void *data, int32_t x, int32_t y, uint32_t scale, uint16_t, const char *label)
{
    auto &capture = *static_cast<DrawCapture *>(data);
    assert(x >= 0 && x + int(std::strlen(label) * 6u * scale) <= 320);
    assert(y >= 37 && y + int(8u * scale) <= 134);
    capture.found |= std::strcmp(capture.expected, label) == 0;
    ++capture.calls;
}

void capture_rect(void *data, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t)
{
    auto &capture = *static_cast<DrawCapture *>(data);
    assert(x >= 24 && x + w <= 296 && y >= 37 && y + h <= 134);
    assert(w > 0 && h > 0);
    if (y == 80 && w == 9 && h == 3) capture.needle_x = x + 4;
    if (y == 114 && h == 20) {
        if (x == 24 && w == 272) ++capture.rails;
        else {
            assert(w <= 12);
            ++capture.bars;
        }
    }
    ++capture.calls;
}

void verify_view(momentary_fx::StrobeFrame frame, const char *expected)
{
    DrawCapture capture{expected, false, 0, 0, 0, -1};
    resona_ui ui{};
    ui.ctx = &capture;
    ui.text = capture_text;
    ui.rect = capture_rect;
    momentary_fx::draw_strobe(&ui, frame);
    assert(capture.found && capture.rails == 1 && capture.calls < RESONA_UI_MAX_COMMANDS);
    assert(capture.bars > 1);
    if (frame.note < 0) assert(capture.needle_x == -1);
    else if (frame.needle_centered) assert(capture.needle_x == 160);
    else if (frame.cents_tenths < 0) assert(capture.needle_x < 160);
    else assert(capture.needle_x > 160);
}
}

int main() {
    momentary_fx::Strobe s;
    s.reset();
    assert(s.snapshot().note == -1 && !s.snapshot().needle_centered);
    s.advance(word(0), 48000, 48000.f);
    assert(s.snapshot().note == 69 && s.snapshot().phase == 0 && s.snapshot().needle_centered);
    s.advance(word(0), 48000, 48000.f);
    assert(s.snapshot().phase == 0);
    s.advance(word(20), 4800, 48000.f);
    auto sharp = s.snapshot();
    assert(sharp.note == 69 && sharp.cents_tenths > 180 && sharp.cents_tenths < 220);
    // Reversed direction: sharp (+20 cents) moves phase backward (wraps > 512).
    assert(!sharp.needle_centered && sharp.phase > 512);
    s.advance(word(20), 4800, 48000.f);
    assert(s.snapshot().phase < sharp.phase);
    auto phase = s.snapshot().phase;
    s.advance(word(0.7f), 48000, 48000.f);
    assert(s.snapshot().needle_centered && s.snapshot().phase != phase);
    // High sensitivity near ±1 cent: ±0.7 cents moves ~0.425 periods/s (> 300/1024 phase units in 1s).
    s.reset();
    s.advance(word(-0.7f), 48000, 48000.f);
    assert(s.snapshot().needle_centered && s.snapshot().phase > 300 && s.snapshot().phase < 512);
    s.reset();
    s.advance(word(-20), 4800, 48000.f);
    assert(s.snapshot().phase > 0 && s.snapshot().phase < 512);
    s.reset();
    // One pitch-word step near A5 is about 0.06 cents.
    s.advance(440 * 64 + 1, 480000, 48000.f);
    assert(s.snapshot().needle_centered && s.snapshot().phase != 0);
    s.reset();
    s.advance(word(0), 48000, 48000.f, 4400);
    assert(s.snapshot().phase == 0);
    s.advance(word(0), 48000, 48000.f, 4450);
    assert(s.snapshot().note == 69 && s.snapshot().cents_tenths < 0 && s.snapshot().phase != 0);
    s.advance(0, 4800, 48000.f);
    assert(s.snapshot().note == -1 && s.snapshot().phase == 0 && !s.snapshot().needle_centered);
    s.advance(440 * 64, 0, 48000.f);
    assert(s.snapshot().note == 81 && s.snapshot().phase == 0);
    s.advance(word(20), 4800, 48000.f);
    assert(s.snapshot().note == 69 && s.snapshot().phase == sharp.phase);
    verify_view({-1, 0, 0, false}, "WAITING");
    verify_view({70, -8, 127, true}, "CENTER");
    verify_view({69, 27, 462, false}, "SHARP");
    verify_view({69, -27, 891, false}, "FLAT");
}
