#include <resona/module.h>
#include <resona/parameters.h>
#include <resona/math.h>
#include "parameters.h"
#include "feedbacker.h"
#include "pitch.h"
#include "freq_shifter.h"
#include "glitch_repeater.h"
#include "slicer.h"
#include "retrorizer.h"
#include "tape_stop.h"
#include "strobe.h"
#include "strobe_view.h"
#include "tuner.h"
#include "telemetry.h"

namespace {
using namespace momentary_fx;

constexpr resona_param kWireParams[kWireParamCount] = {
    {"Performance",  0.0f, float(tuner_code(kA4MaxTenths)), 0.0f, ""},
    {"Param Slot",   0.0f, float(kParamCount - 1),          0.0f, ""},
    {"Param Value", -1000.0f, 12000.0f,                     0.0f, ""},
    {"Param Commit", 0.0f, 16777215.0f,                     0.0f, ""},
};

static_assert(kWireParamCount <= RESONA_PARAMETER_INBOX_CAPACITY);

struct ParamEvent {
    uint16_t slot;
    float value;
};

constexpr uint32_t kParamQueueCapacity = 256u;
constexpr uint32_t kParamQueueMask = kParamQueueCapacity - 1u;

int effect_for_param(uint32_t slot) {
    for (int e = 0; e < kEffectCount; ++e) {
        const uint32_t start = kEffects[e].first_param;
        if (slot >= start && slot < start + kEffects[e].param_count) {
            return e;
        }
    }
    return -1;
}

struct State {
    resona_parameter_inbox inbox;

    // Control-thread staging for 3-write (Slot, Value, Commit) protocol.
    uint32_t pending_slot;
    float pending_value;

    // Lock-free SPSC ring queue: set_param() -> process().
    uint32_t queue_head;
    uint32_t queue_tail;
    ParamEvent queue[kParamQueueCapacity];

    float sample_rate;
    float blend_step;
    float performance;
    float values[kParamCount];
    float gains[kEffectCount];
    float level[kEffectCount];
    float slicer_blend;
    float mute;
    uint32_t dirty_effects;

    // 7 DSP processors in signal chain order.
    Feedbacker feedbacker;
    Pitch pitch;
    FreqShifter freq_shifter;
    GlitchRepeater glitch;
    Slicer slicer;
    Retrorizer retrorizer;
    TapeStop tape_stop;

    // Tuner & telemetry.
    Tuner tuner;
    Strobe strobe;
    uint32_t tuner_mode;
    uint32_t telemetry;
    uint32_t retro_telemetry;
    uint32_t input_peak_hold;
    bool was_tuning;
};

static_assert(sizeof(State) <= 256u * 1024u, "State size sanity bound");

void apply_effect_config(State &s, int eff) {
    const float *v = s.values;
    switch (eff) {
        case kEffectFeedbacker:
            s.feedbacker.configure(v[kFbFeedback], v[kFbTone], v[kFbLowCut],
                                   v[kFbDrive], v[kFbRiseMs] * 100.0f, v[kFbReturnMs], v[kFbMix]);
            s.gains[kEffectFeedbacker] = resona_db_to_lin(v[kFbLevel] * 0.1f);
            break;
        case kEffectPitch:
            s.gains[kEffectPitch] = resona_db_to_lin(v[kPitchLevel] * 0.1f);
            break;
        case kEffectFreqShifter:
            s.freq_shifter.configure(v[kFreqShiftHz], v[kFreqRiseMs], v[kFreqReturnMs],
                                     v[kFreqFeedback], v[kFreqMix]);
            s.gains[kEffectFreqShifter] = resona_db_to_lin(v[kFreqLevel] * 0.1f);
            break;
        case kEffectGlitch:
            s.glitch.configure(static_cast<int>(v[kGlitchMode] + 0.5f),
                               v[kGlitchClock] >= 0.5f,
                               v[kGlitchBpm],
                               static_cast<int>(v[kGlitchDiv] + 0.5f),
                               v[kGlitchLengthMs],
                               v[kGlitchSpeed],
                               v[kGlitchJitter],
                               v[kGlitchDecay],
                               v[kGlitchDry],
                               v[kGlitchWet]);
            s.gains[kEffectGlitch] = resona_db_to_lin(v[kGlitchLevel] * 0.1f);
            break;
        case kEffectSlicer:
            s.slicer.configure(static_cast<int>(v[kSlicerPattern] + 0.5f),
                               v[kSlicerBpm], v[kSlicerStepMs],
                               v[kSlicerClock] >= 0.5f);
            s.gains[kEffectSlicer] = resona_db_to_lin(v[kSlicerLevel] * 0.1f);
            break;
        case kEffectRetrorizer:
            s.retrorizer.configure(static_cast<int>(v[kRetroBand] + 0.5f),
                                   v[kRetroLowCut], v[kRetroHighCut],
                                   v[kRetroDrive], v[kRetroCrush],
                                   v[kRetroWarbleDepth],
                                   v[kRetroWarbleRate] * 0.1f,
                                   v[kRetroDropout], v[kRetroMix],
                                   v[kRetroOffTime] * 100.0f);
            s.gains[kEffectRetrorizer] = resona_db_to_lin(v[kRetroLevel] * 0.1f);
            break;
        case kEffectTapeStop:
            s.tape_stop.configure(static_cast<int>(v[kTapeMode] + 0.5f),
                                  v[kTapeStopMs], v[kTapeStartMs],
                                  v[kTapeCurve], v[kTapeMix]);
            s.gains[kEffectTapeStop] = resona_db_to_lin(v[kTapeLevel] * 0.1f);
            break;
        default:
            break;
    }
}

void reset(void *memory) {
    auto &s = *static_cast<State *>(memory);
    s.feedbacker.reset(s.sample_rate);
    s.pitch.reset(s.sample_rate);
    s.freq_shifter.reset(s.sample_rate);
    s.glitch.reset(s.sample_rate);
    s.slicer.reset(s.sample_rate);
    s.retrorizer.reset(s.sample_rate);
    s.tape_stop.reset(s.sample_rate);
    s.tuner.reset();
    s.strobe.reset();

    for (int e = 0; e < kEffectCount; ++e) {
        s.level[e] = 1.0f;
        apply_effect_config(s, e);
    }
    s.dirty_effects = 0u;

    const int perf = static_cast<int>(s.performance + 0.5f);
    const bool tuning = is_tuner_code(perf);
    s.mute = tuning ? 1.0f : 0.0f;
    s.slicer_blend = (!tuning && (perf & (1 << kEffectSlicer))) ? 1.0f : 0.0f;
    s.was_tuning = false;
    s.input_peak_hold = 0u;
    __atomic_store_n(&s.tuner_mode, tuning ? 1u : 0u, __ATOMIC_RELAXED);
    __atomic_store_n(&s.telemetry, 16u << 19, __ATOMIC_RELAXED);
    __atomic_store_n(&s.retro_telemetry, 0u, __ATOMIC_RELAXED);
}

void init(void *memory, const resona_host *host) {
    auto &s = *static_cast<State *>(memory);
    s.inbox = {};
    s.pending_slot = 0u;
    s.pending_value = 0.0f;
    s.queue_head = 0u;
    s.queue_tail = 0u;
    s.sample_rate = host && host->sample_rate ? float(host->sample_rate) : 48000.0f;
    s.blend_step = 1.0f / (0.005f * s.sample_rate);
    s.performance = 0.0f;
    for (uint32_t i = 0; i < kParamCount; ++i) {
        s.values[i] = float(kParameters[i].initial);
    }
    reset(memory);
}

void set_param(void *memory, uint32_t index, float value) {
    if (index >= kWireParamCount) return;
    const auto &spec = kWireParams[index];
    if (!(value >= spec.min)) value = spec.min;
    if (value > spec.max) value = spec.max;
    auto &s = *static_cast<State *>(memory);

    if (index == kWirePerformance) {
        resona_parameter_publish(&s.inbox, kWirePerformance, value);
        return;
    }
    if (index == kWireParamSlot) {
        s.pending_slot = static_cast<uint32_t>(value + 0.5f);
        return;
    }
    if (index == kWireParamValue) {
        s.pending_value = value;
        return;
    }
    if (index == kWireParamCommit) {
        uint32_t slot = s.pending_slot;
        float val = s.pending_value;
        if (value >= float(kParamPacketBase)) {
            const uint32_t bits = static_cast<uint32_t>(value + 0.5f);
            slot = (bits >> 14) & 0x3Fu;
            val = float(static_cast<int>(bits & 0x3FFFu) - kParamPacketValueOffset);
        }
        if (slot >= kParamCount) return;
        const auto &ps = kParameters[slot];
        if (val < float(ps.min)) val = float(ps.min);
        if (val > float(ps.max)) val = float(ps.max);

        const uint32_t head = __atomic_load_n(&s.queue_head, __ATOMIC_RELAXED);
        const uint32_t tail = __atomic_load_n(&s.queue_tail, __ATOMIC_ACQUIRE);
        if ((head - tail) < kParamQueueCapacity) {
            s.queue[head & kParamQueueMask] = {static_cast<uint16_t>(slot), val};
            __atomic_store_n(&s.queue_head, head + 1u, __ATOMIC_RELEASE);
        }
    }
}

void process(void *memory, const float *const *inputs, float *const *outputs, uint32_t frames) {
    auto &s = *static_cast<State *>(memory);

    // 1. Consume fast real-time Performance wire param.
    float updates[RESONA_PARAMETER_INBOX_CAPACITY];
    const uint32_t pending = resona_parameter_consume(&s.inbox, updates);
    if (pending & (1u << kWirePerformance)) {
        s.performance = updates[kWirePerformance];
    }

    // 2. Drain lock-free SPSC logical parameter queue.
    const uint32_t head = __atomic_load_n(&s.queue_head, __ATOMIC_ACQUIRE);
    uint32_t tail = __atomic_load_n(&s.queue_tail, __ATOMIC_RELAXED);
    while (tail != head) {
        const ParamEvent ev = s.queue[tail & kParamQueueMask];
        if (ev.slot < kParamCount) {
            s.values[ev.slot] = ev.value;
            const int eff = effect_for_param(ev.slot);
            if (eff >= 0) {
                s.dirty_effects |= (1u << eff);
            }
        }
        ++tail;
    }
    __atomic_store_n(&s.queue_tail, tail, __ATOMIC_RELEASE);

    // 3. Reconfigure only effects whose parameters changed.
    if (s.dirty_effects) {
        for (int e = 0; e < kEffectCount; ++e) {
            if (s.dirty_effects & (1u << e)) {
                apply_effect_config(s, e);
            }
        }
        s.dirty_effects = 0u;
    }

    const float *v = s.values;
    const int performance = static_cast<int>(s.performance + 0.5f);
    const bool tuning = is_tuner_code(performance);
    if (tuning && !s.was_tuning) {
        s.tuner.reset();
        s.strobe.reset();
    }
    s.was_tuning = tuning;
    __atomic_store_n(&s.tuner_mode, tuning ? 1u : 0u, __ATOMIC_RELAXED);

    const bool fb_on     = !tuning && ((performance & (1 << kEffectFeedbacker)) != 0);
    const bool pitch_on  = !tuning && ((performance & (1 << kEffectPitch)) != 0);
    const bool freq_on   = !tuning && ((performance & (1 << kEffectFreqShifter)) != 0);
    const bool glitch_on = !tuning && ((performance & (1 << kEffectGlitch)) != 0);
    const bool slicer_on = !tuning && ((performance & (1 << kEffectSlicer)) != 0);
    const bool retro_on  = !tuning && ((performance & (1 << kEffectRetrorizer)) != 0);
    const bool tape_on   = !tuning && ((performance & (1 << kEffectTapeStop)) != 0);

    const float pitch_time = v[pitch_on ? kPitchRiseMs : kPitchReturnMs];
    const float pitch_shift = v[kPitchShift];
    const float pitch_mix = v[kPitchMix];
    const float pitch_curve = v[kPitchCurve];

    const float level_step = s.blend_step * 4.0f;
    auto approach = [&](float current, float target, float step) {
        if (current < target) {
            current += step;
            return current > target ? target : current;
        }
        current -= step;
        return current < target ? target : current;
    };

    const float *input = inputs[0];
    float *output = outputs[0];
    bool peak_hit = false;

    for (uint32_t i = 0; i < frames; ++i) {
        float x = input[i];
        if (!(x > -0.95f && x < 0.95f)) peak_hit = true;
        if (x != x) x = 0.0f;
        if (x < -8.0f) x = -8.0f;
        if (x > 8.0f) x = 8.0f;

        if (tuning) s.tuner.sample(x);

        // 1) Feedbacker
        float sig = s.feedbacker.process(x, fb_on);
        const float fb_g = (fb_on || s.feedbacker.envelope() > 0.0f) ? s.gains[kEffectFeedbacker] : 1.0f;
        s.level[kEffectFeedbacker] = approach(s.level[kEffectFeedbacker], fb_g, level_step);
        sig *= s.level[kEffectFeedbacker];

        // 2) Pitch Bend
        sig = s.pitch.process(sig, pitch_on, pitch_shift, pitch_time, pitch_mix, pitch_curve);
        const float pt_g = (pitch_on || s.pitch.position() > 0.0f) ? s.gains[kEffectPitch] : 1.0f;
        s.level[kEffectPitch] = approach(s.level[kEffectPitch], pt_g, level_step);
        sig *= s.level[kEffectPitch];

        // 3) Frequency Shifter
        sig = s.freq_shifter.process(sig, freq_on);
        const float fr_g = (freq_on || s.freq_shifter.position() > 0.0f) ? s.gains[kEffectFreqShifter] : 1.0f;
        s.level[kEffectFreqShifter] = approach(s.level[kEffectFreqShifter], fr_g, level_step);
        sig *= s.level[kEffectFreqShifter];

        // 4) Glitch Repeater
        sig = s.glitch.process(sig, glitch_on);
        const float gl_g = glitch_on ? s.gains[kEffectGlitch] : 1.0f;
        s.level[kEffectGlitch] = approach(s.level[kEffectGlitch], gl_g, level_step);
        sig *= s.level[kEffectGlitch];

        // 5) Slicer
        const float sliced = s.slicer.process(sig, slicer_on);
        const float sl_g = slicer_on ? s.gains[kEffectSlicer] : 1.0f;
        s.level[kEffectSlicer] = approach(s.level[kEffectSlicer], sl_g, level_step);
        sig = sig * (1.0f - s.slicer_blend) + sliced * s.level[kEffectSlicer] * s.slicer_blend;
        s.slicer_blend = approach(s.slicer_blend, slicer_on ? 1.0f : 0.0f, s.blend_step);

        // 6) Retrorizer
        sig = s.retrorizer.process(sig, retro_on);
        const float rt_g = (retro_on || s.retrorizer.progress() > 0.0f) ? s.gains[kEffectRetrorizer] : 1.0f;
        s.level[kEffectRetrorizer] = approach(s.level[kEffectRetrorizer], rt_g, level_step);
        sig *= s.level[kEffectRetrorizer];

        // 7) Tape Stop
        sig = s.tape_stop.process(sig, tape_on);
        const float tp_g = (tape_on || s.tape_stop.progress() > 0.0f) ? s.gains[kEffectTapeStop] : 1.0f;
        s.level[kEffectTapeStop] = approach(s.level[kEffectTapeStop], tp_g, level_step);
        sig *= s.level[kEffectTapeStop];

        // Tuner mute crossfade
        s.mute = approach(s.mute, tuning ? 1.0f : 0.0f, level_step);
        float y = sig * (1.0f - s.mute);
        if (!(y >= -8.0f && y <= 8.0f)) {
            y = (y != y) ? 0.0f : (y < 0.0f ? -8.0f : 8.0f);
        }
        output[i] = y;
    }

    if (tuning) {
        s.strobe.advance(s.tuner.pitch(), frames, s.sample_rate, tuner_reference(performance));
    }
    const float curved = Pitch::curve(s.pitch.position(), pitch_curve);
    const float shift = curved * pitch_shift;
    const unsigned progress = pitch_shift == 0.0f ? 0u : unsigned(curved * 1000.0f + 0.5f);
    const unsigned shift_code = unsigned(shift * 10.0f + 240.0f + 0.5f);
    const unsigned step = slicer_on ? s.slicer.step() : 16u;
    __atomic_store_n(&s.telemetry, progress | (shift_code << 10) | (step << 19), __ATOMIC_RELAXED);
    if (peak_hit) {
        s.input_peak_hold = static_cast<uint32_t>(s.sample_rate * 0.6f);
    } else if (s.input_peak_hold > frames) {
        s.input_peak_hold -= frames;
    } else {
        s.input_peak_hold = 0u;
    }
    float rp = s.retrorizer.progress();
    if (rp < 0.0f) rp = 0.0f;
    if (rp > 1.0f) rp = 1.0f;
    float tp = s.tape_stop.progress();
    if (tp < 0.0f) tp = 0.0f;
    if (tp > 1.0f) tp = 1.0f;
    const uint32_t retro_tape_word = unsigned(rp * 1000.0f + 0.5f)
        | (s.input_peak_hold > 0u ? uint32_t(kTelemetryFlagInputPeak) : 0u)
        | (unsigned(tp * 1000.0f + 0.5f) << 16);
    __atomic_store_n(&s.retro_telemetry, retro_tape_word, __ATOMIC_RELAXED);
}

void draw(void *memory, const resona_ui *ui) {
    const auto &s = *static_cast<State *>(memory);
    if (!ui) return;
    if (!__atomic_load_n(&s.tuner_mode, __ATOMIC_RELAXED)) {
        if (!ui->rect) return;
        const uint32_t state = __atomic_load_n(&s.telemetry, __ATOMIC_RELAXED);
        const uint16_t progress = state & 1023u;
        const uint16_t shift = (state >> 10) & 511u;
        const uint16_t step = ((state >> 19) & 31u) == 16u
            ? kTelemetryStepOff
            : uint16_t((state >> 19) & 31u);
        const uint32_t retro_raw = __atomic_load_n(&s.retro_telemetry, __ATOMIC_RELAXED);
        const uint16_t retro_word = uint16_t((retro_raw & 1023u) | (retro_raw & kTelemetryFlagInputPeak));
        const uint16_t tape_word = uint16_t((retro_raw >> 16) & 1023u);
        const uint16_t words[kTelemetryWords - 1] = {
            kTelemetryMagic, progress, shift, step, retro_word, tape_word
        };
        uint16_t check = kTelemetryCheck;
        for (unsigned i = 0; i < kTelemetryWords - 1; ++i) {
            ui->rect(ui->ctx, i, kTelemetryY, 1, 1, words[i]);
            check ^= words[i];
        }
        ui->rect(ui->ctx, kTelemetryWords - 1, kTelemetryY, 1, 1, check);
        return;
    }
    draw_strobe(ui, s.strobe.snapshot());
}

constexpr resona_module kModule = {
    RESONA_MODULE_ABI, sizeof(resona_module),
    kPackId, kPackName, kVersion,
    RESONA_LAYOUT_MONO, RESONA_RATE_48000, sizeof(State), kWireParamCount,
    kWireParams, nullptr, init, reset, set_param, process,
    draw, nullptr, nullptr, nullptr, nullptr, RESONA_MEMORY_PSRAM, nullptr,
};
} // namespace

extern "C" RESONA_EXPORT const resona_module *resona_module_get() {
    return &kModule;
}
