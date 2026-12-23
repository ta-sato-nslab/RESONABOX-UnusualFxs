#include <cassert>
#include <cmath>
#include <cstring>
#include <vector>
#include <resona/module.h>
#include "../algorithms/unusual-fxs-dsp/src/parameters.h"
#include "../algorithms/unusual-fxs-dsp/src/telemetry.h"
#include "../algorithms/unusual-fxs-dsp/src/rhythm.h"

namespace {
bool saw_a = false;
bool saw_octave = false;
bool saw_flat = false;
bool saw_center = false;
uint16_t telemetry[momentary_fx::kTelemetryWords]{};

void text(void *, int32_t, int32_t y, uint32_t, uint16_t, const char *label)
{
    assert(y >= 37 && y <= 134);
    if (std::strcmp(label, "A") == 0) saw_a = true;
    if (std::strcmp(label, "4") == 0) saw_octave = true;
    if (std::strcmp(label, "FLAT") == 0) saw_flat = true;
    if (std::strcmp(label, "CENTER") == 0) saw_center = true;
}

void rect(void *, int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color)
{
    if (y == momentary_fx::kTelemetryY) {
        assert(x >= 0 && x < int32_t(momentary_fx::kTelemetryWords) && w == 1 && h == 1);
        telemetry[x] = color;
        return;
    }
    assert(y >= 37 && y + h <= 134);
}

void send_param(const resona_module *module, void *state, momentary_fx::Parameter slot, float val, uint32_t &commit)
{
    using namespace momentary_fx;
    module->set_param(state, kWireParamSlot, float(slot));
    module->set_param(state, kWireParamValue, val);
    module->set_param(state, kWireParamCommit, float(++commit));
}
}

int main()
{
    using namespace momentary_fx;
    const auto *module = resona_module_get();
    assert(module->param_count == kWireParamCount);
    assert(module->state_size <= 256u * 1024u);

    std::vector<uint64_t> state((module->state_size + 7) / 8);
    resona_host host{};
    host.sample_rate = 48000;
    module->init(state.data(), &host);
    float input[64], output[64];
    const float *inputs[] = {input};
    float *outputs[] = {output};
    uint32_t commit = 0;

    // Test 3-write Slot/Value/Commit protocol + Pitch Level in 0.1 dB tenths (+6.5 dB = 65) with Mix=0.
    send_param(module, state.data(), kPitchLevel, 65, commit);
    send_param(module, state.data(), kPitchMix, 0, commit);
    for (auto &sample : input) sample = 0.25f;
    module->set_param(state.data(), kWirePerformance, float(1 << kEffectPitch));
    for (int block = 0; block < 200; ++block) module->process(state.data(), inputs, outputs, 64);
    assert(std::abs(output[63] - 0.25f * std::pow(10.0f, 6.5f / 20.0f)) < 0.01f);
    module->set_param(state.data(), kWirePerformance, 0);
    for (int block = 0; block < 200; ++block) module->process(state.data(), inputs, outputs, 64);
    assert(output[63] == input[63]);

    // Test atomic single-write packet protocol for Pitch + Slicer simultaneously.
    assert(slice_step_on(3, 0) && !slice_step_on(3, 1));
    uint32_t parity = 0;
    auto send_atomic = [&](Parameter slot, int val) {
        module->set_param(state.data(), kWireParamCommit, encode_param_packet(slot, val, ++parity));
    };
    send_atomic(kPitchMix, 100);
    send_atomic(kPitchShift, -12);
    send_atomic(kPitchCurve, -100);
    send_atomic(kPitchRiseMs, 200);
    send_atomic(kSlicerPattern, 3);
    send_atomic(kSlicerClock, 1);
    send_atomic(kSlicerStepMs, 40);
    send_atomic(kSlicerLevel, -60);
    module->set_param(state.data(), kWirePerformance, float((1 << kEffectPitch) | (1 << kEffectSlicer)));
    for (int block = 0; block < 75; ++block) module->process(state.data(), inputs, outputs, 64);
    resona_ui telemetry_ui{};
    telemetry_ui.rect = rect;
    module->ui_draw(state.data(), &telemetry_ui);
    assert(telemetry[0] == kTelemetryMagic);
    assert(std::abs(int(telemetry[1]) - 250) <= 2);
    assert(std::abs(int(telemetry[2]) - 210) <= 1);
    assert(telemetry[3] < 16);
    assert(telemetry[4] == 0);
    assert(telemetry[5] == 0);
    assert(telemetry[6] == uint16_t(telemetry[0] ^ telemetry[1] ^ telemetry[2] ^ telemetry[3] ^ telemetry[4] ^ telemetry[5] ^ kTelemetryCheck));
    bool on = false, off = false, advanced = false;
    const auto first_step = telemetry[3];
    for (int block = 0; block < 150; ++block) {
        module->process(state.data(), inputs, outputs, 64);
        module->ui_draw(state.data(), &telemetry_ui);
        on |= output[63] > .15f;
        off |= output[63] == 0.f;
        advanced |= telemetry[3] != first_step;
    }
    assert(on && off && advanced);

    // Test Retrorizer Off Time telemetry (words[4] = retro_progress 0..1000).
    send_atomic(kRetroOffTime, 2); // 2 tenths = 0.2 s = 200 ms
    module->set_param(state.data(), kWirePerformance, float(1 << kEffectRetrorizer));
    for (int block = 0; block < 20; ++block) module->process(state.data(), inputs, outputs, 64);
    module->ui_draw(state.data(), &telemetry_ui);
    assert(telemetry[4] >= 990);
    assert(telemetry[5] == 0);
    assert(telemetry[6] == uint16_t(telemetry[0] ^ telemetry[1] ^ telemetry[2] ^ telemetry[3] ^ telemetry[4] ^ telemetry[5] ^ kTelemetryCheck));
    module->set_param(state.data(), kWirePerformance, 0);
    for (int block = 0; block < 75; ++block) module->process(state.data(), inputs, outputs, 64); // ~100 ms -> ~500
    module->ui_draw(state.data(), &telemetry_ui);
    assert(telemetry[4] > 350 && telemetry[4] < 650);
    for (int block = 0; block < 100; ++block) module->process(state.data(), inputs, outputs, 64);
    module->ui_draw(state.data(), &telemetry_ui);
    assert(telemetry[4] == 0);

    // Test Input Peak Monitor flag in telemetry[4] (kTelemetryFlagInputPeak).
    module->set_param(state.data(), kWirePerformance, 0);
    for (auto &sample : input) sample = 0.25f;
    module->process(state.data(), inputs, outputs, 64);
    module->ui_draw(state.data(), &telemetry_ui);
    assert((telemetry[4] & kTelemetryFlagInputPeak) == 0);
    input[10] = 0.96f;
    module->process(state.data(), inputs, outputs, 64);
    module->ui_draw(state.data(), &telemetry_ui);
    assert((telemetry[4] & kTelemetryFlagInputPeak) != 0);
    assert(telemetry[6] == uint16_t(telemetry[0] ^ telemetry[1] ^ telemetry[2] ^ telemetry[3] ^ telemetry[4] ^ telemetry[5] ^ kTelemetryCheck));
    // Stays held during 0.6s hold window on quiet input, then clears.
    for (auto &sample : input) sample = 0.25f;
    for (int block = 0; block < 200; ++block) module->process(state.data(), inputs, outputs, 64); // ~0.27s
    module->ui_draw(state.data(), &telemetry_ui);
    assert((telemetry[4] & kTelemetryFlagInputPeak) != 0);
    for (int block = 0; block < 300; ++block) module->process(state.data(), inputs, outputs, 64); // +0.40s > 0.6s
    module->ui_draw(state.data(), &telemetry_ui);
    assert((telemetry[4] & kTelemetryFlagInputPeak) == 0);

    // Test Tape Stop telemetry (words[5] = tape_progress 0..1000) in Stop/Start mode (1).
    send_atomic(kTapeMode, 1);
    send_atomic(kTapeStopMs, 200);
    send_atomic(kTapeStartMs, 200);
    module->set_param(state.data(), kWirePerformance, float(1 << kEffectTapeStop));
    for (int block = 0; block < 75; ++block) module->process(state.data(), inputs, outputs, 64); // ~100 ms -> ~500
    module->ui_draw(state.data(), &telemetry_ui);
    assert(telemetry[5] > 400 && telemetry[5] < 600);
    assert(telemetry[6] == uint16_t(telemetry[0] ^ telemetry[1] ^ telemetry[2] ^ telemetry[3] ^ telemetry[4] ^ telemetry[5] ^ kTelemetryCheck));
    for (int block = 0; block < 100; ++block) module->process(state.data(), inputs, outputs, 64);
    module->ui_draw(state.data(), &telemetry_ui);
    assert(telemetry[5] == 1000);
    module->set_param(state.data(), kWirePerformance, 0);
    for (int block = 0; block < 75; ++block) module->process(state.data(), inputs, outputs, 64);
    module->ui_draw(state.data(), &telemetry_ui);
    assert(telemetry[5] > 400 && telemetry[5] < 600);
    for (int block = 0; block < 100; ++block) module->process(state.data(), inputs, outputs, 64);
    module->ui_draw(state.data(), &telemetry_ui);
    assert(telemetry[5] == 0);

    // Test all 7 effects engaged simultaneously: finite & bounded [-8, 8].
    module->set_param(state.data(), kWirePerformance, float((1 << kEffectCount) - 1));
    for (int block = 0; block < 64; ++block) {
        for (int i = 0; i < 64; ++i) {
            input[i] = 0.4f * std::sin(6.2831853f * 330.0f * float(block * 64 + i) / 48000.0f);
        }
        module->process(state.data(), inputs, outputs, 64);
        for (float sample : output) {
            assert(std::isfinite(sample) && sample >= -8.0f && sample <= 8.0f);
        }
    }

    // Test Tuner mode (performance >= 128).
    module->set_param(state.data(), kWirePerformance, float(tuner_code(kA4DefaultTenths)));
    for (int block = 0; block < 220; ++block) {
        for (int i = 0; i < 64; ++i) {
            input[i] = 0.5f * std::sin(6.2831853f * 440.0f * float(block * 64 + i) / 48000.0f);
        }
        module->process(state.data(), inputs, outputs, 64);
        if (block > 8) for (float sample : output) assert(sample == 0.0f);
    }
    resona_ui ui{};
    ui.text = text;
    ui.rect = rect;
    module->ui_draw(state.data(), &ui);
    assert(saw_a && saw_octave && saw_center);
    module->set_param(state.data(), kWirePerformance, float(tuner_code(4450)));
    module->process(state.data(), inputs, outputs, 64);
    module->ui_draw(state.data(), &ui);
    assert(saw_flat);
    module->set_param(state.data(), kWirePerformance, float(tuner_code(4400)));
    saw_center = false;
    module->process(state.data(), inputs, outputs, 64);
    module->ui_draw(state.data(), &ui);
    assert(saw_center);
    module->set_param(state.data(), kWirePerformance, 0);
    for (int block = 0; block < 200; ++block) module->process(state.data(), inputs, outputs, 64);
    assert(std::abs(output[63] - input[63]) < 1e-4f);
}
