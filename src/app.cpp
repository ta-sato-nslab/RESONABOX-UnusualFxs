#include <resona/platform.h>
#include <stddef.h>
#include <stdint.h>
#include "../algorithms/unusual-fxs-dsp/src/parameters.h"
#include "../algorithms/unusual-fxs-dsp/src/telemetry.h"
#include "midi_clock.h"
#include "view.h"

namespace {
using namespace momentary_fx;

constexpr int kMenuTuner = kEffectCount;           // 7
constexpr int kMenuMultiFx = kEffectCount + 1;     // 8
constexpr int kMenuMidi = kEffectCount + 2;        // 9
constexpr int kMenuReset = kEffectCount + 3;       // 10
constexpr int kMenuCount = kEffectCount + 4;       // 11
constexpr int kFootswitch = 2;
constexpr int kMidiMenuTuner = kEffectCount;       // 7
constexpr int kMidiMenuCount = kEffectCount + 1;   // 8
constexpr uint32_t kStoreVersionV1 = 0x4d465801u;
constexpr uint32_t kStoreVersionV2 = 0x4d465802u;
constexpr uint32_t kStoreVersionV3 = 0x4d465803u;
constexpr uint32_t kStoreVersionV4 = 0x4d465804u;
constexpr uint32_t kStoreVersionV5 = 0x4d465805u;
constexpr uint32_t kStoreVersion = 0x4d465806u;
constexpr uint32_t kSaveDelayMs = 650;
constexpr int kDisplayRows = 6;
constexpr int kMaxEffectParams = 11;
constexpr int kMidiEncoderBase = kParamCount;
constexpr int kTunerEncoderTarget = kMidiEncoderBase + kMidiMenuCount * (kMaxEffectParams + 2);
constexpr char kAppVersion[] = "0.5.6";

// Default MIDI switch CCs in exact chain/menu order (0..6 -> 80..86, Tuner -> 87).
constexpr int8_t kDefaultSwitchCc[kEffectCount] = {80, 81, 82, 83, 84, 85, 86};
constexpr int8_t kDefaultTunerCc = 87;

struct MidiSettings {
    int8_t switch_cc;
    uint8_t sync;
    int8_t cc[kMaxEffectParams];
};

struct Settings {
    uint32_t version;
    int32_t a4_tenths;
    MidiSettings midi[kEffectCount];
    uint8_t multi_fx_mode;
    uint8_t last_mode;
    int16_t params[kParamCount];
    int8_t tuner_cc;
};

// v0.5.3 storage layout for migration (before parameter & last_mode persistence).
struct LegacySettingsV3 {
    uint32_t version;
    int32_t a4_tenths;
    MidiSettings midi[kEffectCount];
    uint8_t multi_fx_mode;
};

// v0.5.0-v0.5.2 storage layout for migration (10 params max per effect).
struct LegacyMidiV2 {
    int8_t switch_cc;
    uint8_t sync;
    int8_t cc[10];
};

struct LegacySettingsV2 {
    uint32_t version;
    int32_t a4_tenths;
    LegacyMidiV2 midi[kEffectCount];
    uint8_t multi_fx_mode;
};

// v0.4.0 storage layout for migration.
struct LegacyMidiV1 {
    int switch_cc;
    int sync;
    int cc[12];
};

struct LegacySettingsV1 {
    uint32_t version;
    LegacyMidiV1 midi[2];
    int a4_tenths;
};

struct State {
    const resona_platform *p;
    int values[kParamCount];
    Settings settings;
    MidiClock clock;
    uint32_t now_ms;
    uint32_t save_at;
    uint32_t packet_parity;
    int job;
    int mode;
    int menu_row;
    int row;
    int midi_mode;
    int midi_row;
    int confirm_row;
    int clock_bpm[kEffectCount];
    int bend_progress;
    int bend_tenths;
    int slice_step;
    int retro_progress;
    int tape_progress;
    uint32_t input_peak_until;
    uint32_t peak_poll_at;
    uint32_t notice_until;
    const char *notice_text;
    uint32_t enc2_last_ms;
    int enc2_target = -1;
    int enc2_direction;
    int setup_error;
    int control_error;
    Page page;
    bool ready;
    bool active[kEffectCount];
    bool locked;
    bool foot_down;
    bool dirty;
    bool save_pending;
    bool input_peak_shown;
};

int bound(int value, int low, int high)
{
    return value < low ? low : (value > high ? high : value);
}

int scroll_first(int selected, int total, int visible)
{
    if (total <= visible) return 0;
    return bound(selected - visible + 1, 0, total - visible);
}

int enc2_delta(State &s, int target, int detents)
{
    const int direction = detents > 0 ? 1 : -1;
    const auto count = uint32_t(detents * direction);
    const uint32_t now = !s.now_ms && s.p->millis ? s.p->millis() : s.now_ms;
    const uint32_t interval = now - s.enc2_last_ms;
    int multiplier = 1;
    if (target == s.enc2_target && direction == s.enc2_direction && interval != 0) {
        if (interval <= 40u * count) multiplier = 8;
        else if (interval <= 85u * count) multiplier = 3;
    }
    s.enc2_target = target;
    s.enc2_direction = direction;
    s.enc2_last_ms = now;
    return detents * multiplier;
}

bool equal_name(const char *name, const char *expected, unsigned size)
{
    for (unsigned i = 0; i < size; ++i) {
        if (name[i] != expected[i]) return false;
        if (!expected[i]) return true;
    }
    return false;
}

int parameter_count(int mode)
{
    return kEffects[mode].param_count;
}

Parameter mode_parameter(int mode, int local_index)
{
    return static_cast<Parameter>(kEffects[mode].first_param + local_index);
}

bool has_tempo_sync(int mode)
{
    return mode != kEffectRetrorizer;
}

bool is_discrete_param(Parameter id)
{
    return id == kGlitchMode || id == kGlitchClock || id == kGlitchDiv ||
           id == kSlicerPattern || id == kSlicerClock ||
           id == kRetroBand || id == kTapeMode;
}

bool is_level_param(Parameter id)
{
    return id == kFbLevel || id == kPitchLevel || id == kFreqLevel ||
           id == kGlitchLevel || id == kSlicerLevel || id == kRetroLevel ||
           id == kTapeLevel;
}

// Build visible parameter list for the current effect screen.
int visible_effect_params(const State &s, int mode, Parameter *out)
{
    if (mode == kEffectSlicer) {
        out[0] = kSlicerPattern;
        out[1] = kSlicerClock;
        out[2] = s.values[kSlicerClock] ? kSlicerStepMs : kSlicerBpm;
        out[3] = kSlicerLevel;
        return 4;
    }
    if (mode == kEffectGlitch) {
        int n = 0;
        out[n++] = kGlitchMode;
        out[n++] = kGlitchClock;
        if (s.values[kGlitchClock]) {
            out[n++] = kGlitchLengthMs;
        } else {
            out[n++] = kGlitchBpm;
            out[n++] = kGlitchDiv;
        }
        out[n++] = kGlitchSpeed;
        out[n++] = kGlitchJitter;
        out[n++] = kGlitchDecay;
        out[n++] = kGlitchDry;
        out[n++] = kGlitchWet;
        out[n++] = kGlitchLevel;
        return n;
    }
    const int count = parameter_count(mode);
    for (int i = 0; i < count; ++i) out[i] = mode_parameter(mode, i);
    return count;
}

void init_default_settings(Settings &settings)
{
    settings = {};
    settings.version = kStoreVersion;
    settings.a4_tenths = kA4DefaultTenths;
    settings.last_mode = kEffectFeedbacker;
    settings.tuner_cc = kDefaultTunerCc;
    for (int mode = 0; mode < kEffectCount; ++mode) {
        auto &midi = settings.midi[mode];
        midi.switch_cc = kDefaultSwitchCc[mode];
        midi.sync = 0;
        for (int i = 0; i < kMaxEffectParams; ++i) midi.cc[i] = -1;
    }
    for (uint32_t i = 0; i < kParamCount; ++i) {
        settings.params[i] = static_cast<int16_t>(kParameters[i].initial);
    }
}

void schedule_save(State &s)
{
    s.save_pending = true;
    s.save_at = s.now_ms + kSaveDelayMs;
}

void assign_unique_cc(MidiSettings &dest, int local_index, int raw_cc)
{
    const int cc = bound(raw_cc, -1, 127);
    if (cc < 0 || cc == dest.switch_cc) return;
    for (int j = 0; j < local_index; ++j) {
        if (dest.cc[j] == cc) return;
    }
    dest.cc[local_index] = static_cast<int8_t>(cc);
}

void load_settings(State &s)
{
    init_default_settings(s.settings);
    if (!s.p->app_store_read) return;

    uint32_t version = 0;
    if (s.p->app_store_read(0, &version, sizeof(version)) != RESONA_OK) return;

    if (version == kStoreVersion || version == kStoreVersionV5 || version == kStoreVersionV4) {
        Settings stored{};
        if (s.p->app_store_read(0, &stored, offsetof(Settings, tuner_cc)) != RESONA_OK) return;
        if (stored.a4_tenths >= kA4MinTenths && stored.a4_tenths <= kA4MaxTenths) {
            s.settings.a4_tenths = stored.a4_tenths;
        }
        for (int mode = 0; mode < kEffectCount; ++mode) {
            auto &dest = s.settings.midi[mode];
            const auto &src = stored.midi[mode];
            dest.switch_cc = static_cast<int8_t>(bound(src.switch_cc, -1, 127));
            dest.sync = has_tempo_sync(mode) && src.sync == 1 ? 1u : 0u;
            for (int i = 0; i < kMaxEffectParams; ++i) dest.cc[i] = -1;
            const int count = parameter_count(mode);
            for (int i = 0; i < count; ++i) assign_unique_cc(dest, i, src.cc[i]);
        }
        s.settings.multi_fx_mode = stored.multi_fx_mode == 1 ? 1u : 0u;
        s.settings.last_mode = static_cast<uint8_t>(bound(stored.last_mode, 0, kEffectCount - 1));
        for (uint32_t i = 0; i < kParamCount; ++i) {
            const auto id = static_cast<Parameter>(i);
            int val = stored.params[i];
            if (version == kStoreVersionV4 && is_level_param(id)) val *= 10;
            s.settings.params[i] = static_cast<int16_t>(
                bound(val, kParameters[i].min, kParameters[i].max));
        }
        if (version == kStoreVersion) {
            int8_t tcc = kDefaultTunerCc;
            if (s.p->app_store_read(offsetof(Settings, tuner_cc), &tcc, sizeof(tcc)) == RESONA_OK) {
                s.settings.tuner_cc = static_cast<int8_t>(bound(tcc, -1, 127));
            }
        }
        return;
    }

    if (version == kStoreVersionV3) {
        LegacySettingsV3 stored{};
        if (s.p->app_store_read(0, &stored, offsetof(LegacySettingsV3, multi_fx_mode)) != RESONA_OK) {
            return;
        }
        if (stored.a4_tenths >= kA4MinTenths && stored.a4_tenths <= kA4MaxTenths) {
            s.settings.a4_tenths = stored.a4_tenths;
        }
        for (int mode = 0; mode < kEffectCount; ++mode) {
            auto &dest = s.settings.midi[mode];
            const auto &src = stored.midi[mode];
            dest.switch_cc = static_cast<int8_t>(bound(src.switch_cc, -1, 127));
            dest.sync = has_tempo_sync(mode) && src.sync == 1 ? 1u : 0u;
            for (int i = 0; i < kMaxEffectParams; ++i) dest.cc[i] = -1;
            const int count = parameter_count(mode);
            for (int i = 0; i < count; ++i) assign_unique_cc(dest, i, src.cc[i]);
        }
        uint8_t multi = 0;
        if (s.p->app_store_read(offsetof(LegacySettingsV3, multi_fx_mode), &multi, sizeof(multi)) == RESONA_OK) {
            s.settings.multi_fx_mode = multi == 1 ? 1u : 0u;
        }
        return;
    }

    if (version == kStoreVersionV2) {
        LegacySettingsV2 stored{};
        if (s.p->app_store_read(0, &stored, offsetof(LegacySettingsV2, multi_fx_mode)) != RESONA_OK) {
            return;
        }
        if (stored.a4_tenths >= kA4MinTenths && stored.a4_tenths <= kA4MaxTenths) {
            s.settings.a4_tenths = stored.a4_tenths;
        }
        for (int mode = 0; mode < kEffectCount; ++mode) {
            auto &dest = s.settings.midi[mode];
            const auto &src = stored.midi[mode];
            dest.switch_cc = static_cast<int8_t>(bound(src.switch_cc, -1, 127));
            dest.sync = has_tempo_sync(mode) && src.sync == 1 ? 1u : 0u;
            for (int i = 0; i < kMaxEffectParams; ++i) dest.cc[i] = -1;
            if (mode == kEffectGlitch) {
                // v2 Glitch had 10 params (0..7 = Mode..Decay, 8 = Mix, 9 = Level).
                // v3 replaces Mix with Dry(8)/Wet(9) and shifts Level to 10.
                for (int i = 0; i < 8; ++i) assign_unique_cc(dest, i, src.cc[i]);
                assign_unique_cc(dest, 10, src.cc[9]);
            } else if (mode == kEffectRetrorizer) {
                // v2 Retrorizer had 10 params (0..8 = Band..Mix, 9 = Level).
                // v3 inserts kRetroOffTime at 9 and shifts kRetroLevel to 10.
                for (int i = 0; i < 9; ++i) assign_unique_cc(dest, i, src.cc[i]);
                assign_unique_cc(dest, 10, src.cc[9]);
            } else {
                const int count = parameter_count(mode);
                for (int i = 0; i < count && i < 10; ++i) assign_unique_cc(dest, i, src.cc[i]);
            }
        }
        uint8_t multi = 0;
        if (s.p->app_store_read(offsetof(LegacySettingsV2, multi_fx_mode), &multi, sizeof(multi)) == RESONA_OK) {
            s.settings.multi_fx_mode = multi == 1 ? 1u : 0u;
        }
        return;
    }

    if (version == kStoreVersionV1) {
        LegacySettingsV1 legacy{};
        if (s.p->app_store_read(0, &legacy, offsetof(LegacySettingsV1, a4_tenths)) != RESONA_OK) {
            return;
        }
        int reference = 0;
        if (s.p->app_store_read(offsetof(LegacySettingsV1, a4_tenths), &reference,
                                sizeof(reference)) == RESONA_OK &&
            reference >= kA4MinTenths && reference <= kA4MaxTenths) {
            s.settings.a4_tenths = reference;
        }

        // Migrate v1 Pitch (legacy index 0) -> kEffectPitch (v2 index 1).
        constexpr int kV1PitchSlots[6] = {1, 2, 3, 4, 5, 10};
        {
            auto &dest = s.settings.midi[kEffectPitch];
            const auto &src = legacy.midi[0];
            dest.switch_cc = static_cast<int8_t>(bound(src.switch_cc, -1, 127));
            dest.sync = src.sync == 1 ? 1u : 0u;
            for (int i = 0; i < 6; ++i) assign_unique_cc(dest, i, src.cc[kV1PitchSlots[i]]);
        }

        // Migrate v1 Slicer (legacy index 1) -> kEffectSlicer (v2 index 4).
        constexpr int kV1SlicerSlots[5] = {6, 7, 8, 9, 11};
        {
            auto &dest = s.settings.midi[kEffectSlicer];
            const auto &src = legacy.midi[1];
            dest.switch_cc = static_cast<int8_t>(bound(src.switch_cc, -1, 127));
            dest.sync = src.sync == 1 ? 1u : 0u;
            for (int i = 0; i < 5; ++i) assign_unique_cc(dest, i, src.cc[kV1SlicerSlots[i]]);
        }
    }
}

void update_led(const State &s)
{
    int color_mode = -1;
    if (s.ready && s.page != Page::Tuner) {
        if (s.active[s.mode]) {
            color_mode = s.mode;
        } else {
            for (int i = 0; i < kEffectCount; ++i) {
                if (s.active[i]) {
                    color_mode = i;
                    break;
                }
            }
        }
    }
    const bool lit = color_mode >= 0;
    if (s.p->rgb_set) {
        const auto c = lit ? kEffects[color_mode].color : RgbColor{0, 0, 0};
        const auto config = lit ? resona_rgb_solid(c.r, c.g, c.b, 255)
                                : resona_rgb_solid(0, 0, 0, 0);
        if (s.p->rgb_set(&config) == RESONA_OK) return;
    }
    if (s.p->led_set) s.p->led_set(lit ? RESONA_LED_EDIT : RESONA_LED_OFF);
}

bool send_wire(State &s, WireParam wire, float value)
{
    if (!s.ready) return false;
    const int rc = s.p->program_effect_param_set(0, wire, value);
    if (rc != RESONA_OK) {
        s.control_error = rc;
        s.dirty = true;
    }
    return rc == RESONA_OK;
}

bool send_performance(State &s, int value)
{
    return send_wire(s, kWirePerformance, float(value));
}

bool send_param(State &s, Parameter id, int value)
{
    const float packet = encode_param_packet(id, value, s.packet_parity++);
    return send_wire(s, kWireParamCommit, packet);
}

int active_mask(const State &s)
{
    int mask = 0;
    for (int i = 0; i < kEffectCount; ++i) {
        if (s.active[i]) mask |= (1 << i);
    }
    return mask;
}

void load_pack(State &s)
{
    s.ready = false;
    s.job = 0;
    s.dirty = true;
    update_led(s);
    if (!s.p->entry_count || !s.p->entry_info || !s.p->program_edit || !s.p->program_job ||
        !s.p->program_chain || !s.p->program_effect_param_set || !s.p->program_effect_screen_draw) {
        s.setup_error = RESONA_ERR_UNSUPPORTED;
        return;
    }
    const int entries = s.p->entry_count();
    if (entries < 0) {
        s.setup_error = entries;
        return;
    }
    uint32_t match = 0;
    for (int i = 0; i < entries; ++i) {
        resona_entry_info entry{};
        if (s.p->entry_info(i, &entry) != RESONA_OK || entry.kind != RESONA_ENTRY_PACK ||
            !equal_name(entry.name, kPackName, sizeof(entry.name))) continue;
        if (match) {
            s.setup_error = RESONA_ERR_PACK_AMBIGUOUS;
            return;
        }
        match = entry.id;
    }
    if (!match) {
        s.setup_error = RESONA_ERR_PACK_ID;
        return;
    }
    const resona_chain_edit edit = {1, sizeof(resona_chain_edit), RESONA_CHAIN_SET,
                                    0, 0, RESONA_CHAIN_RPK, 0, match};
    const int job = s.p->program_edit(&edit);
    s.setup_error = job > 0 ? RESONA_OK : job;
    s.job = job > 0 ? job : 0;
}

bool matches_program(const State &s)
{
    resona_chain_view chain{};
    return s.p->program_chain(&chain) == RESONA_OK && chain.count == 1 &&
        chain.effects[0].source == RESONA_CHAIN_RPK &&
        chain.effects[0].parameter_count == kWireParamCount &&
        equal_name(chain.effects[0].name, kPackName, sizeof(chain.effects[0].name));
}

void finish_job(State &s)
{
    resona_program_job job{};
    if (!s.job || s.p->program_job(&job) != RESONA_OK) return;
    if (job.state != RESONA_PROGRAM_COMPLETE && job.state != RESONA_PROGRAM_FAILED &&
        job.state != RESONA_PROGRAM_CANCELLED) return;
    if (job.id != uint32_t(s.job)) {
        if (job.id && !job.queued_id) load_pack(s);
        return;
    }
    s.job = 0;
    s.dirty = true;
    if (job.state != RESONA_PROGRAM_COMPLETE || !matches_program(s)) {
        s.setup_error = job.result ? job.result : RESONA_ERR_STATE;
        return;
    }
    s.ready = true;
    for (int i = 0; i < kEffectCount; ++i) s.clock_bpm[i] = -1;
    s.control_error = RESONA_OK;
    if (s.p->program_enable) s.p->program_enable(1);
    if (s.p->program_effect_enable) s.p->program_effect_enable(0, 1);
    if (s.p->program_map_encoder) {
        s.p->program_map_encoder(RESONA_PROGRAM_NO_PARAMETER, RESONA_PROGRAM_NO_PARAMETER);
    }
    for (uint32_t i = 0; i < kParamCount; ++i) {
        send_param(s, static_cast<Parameter>(i), s.values[i]);
    }
    send_performance(s, s.page == Page::Tuner ? tuner_code(s.settings.a4_tenths) : active_mask(s));
    update_led(s);
}

int init(void *memory, const resona_platform *platform)
{
    auto &s = *static_cast<State *>(memory);
    s = {};
    s.p = platform;
    if (platform->input_config) platform->input_config(RESONA_INPUT_SELECTOR, RESONA_INPUT_DOUBLE);
    load_settings(s);
    s.mode = s.settings.last_mode;
    for (uint32_t i = 0; i < kParamCount; ++i) s.values[i] = s.settings.params[i];
    s.page = s.settings.multi_fx_mode ? Page::Chain : Page::Effect;
    load_pack(s);
    return RESONA_OK;
}

int received_bpm(const State &s, int mode)
{
    return has_tempo_sync(mode) && s.settings.midi[mode].sync ? s.clock.bpm(s.now_ms) : 0;
}

int effective_value(Parameter id, int stored, int bpm)
{
    if (!bpm) return stored;
    if (id == kSlicerClock || id == kGlitchClock) return 0;
    if (id == kSlicerBpm || id == kGlitchBpm) return bpm;
    if (id == kFbRiseMs || id == kFbReturnMs ||
        id == kPitchRiseMs || id == kPitchReturnMs ||
        id == kFreqRiseMs || id == kFreqReturnMs ||
        id == kTapeStopMs || id == kTapeStartMs) {
        if (stored == 0) return 0;
        return bound((stored * 120 + bpm / 2) / bpm, kParameters[id].min, kParameters[id].max);
    }
    return stored;
}

void update_tempo(State &s, int mode)
{
    if (!has_tempo_sync(mode)) return;
    const int bpm = received_bpm(s, mode);
    if (bpm == s.clock_bpm[mode] || !s.ready) return;
    bool ok = true;
    switch (mode) {
    case kEffectFeedbacker:
        ok = send_param(s, kFbRiseMs, effective_value(kFbRiseMs, s.values[kFbRiseMs], bpm));
        ok = send_param(s, kFbReturnMs, effective_value(kFbReturnMs, s.values[kFbReturnMs], bpm)) && ok;
        break;
    case kEffectPitch:
        ok = send_param(s, kPitchRiseMs, effective_value(kPitchRiseMs, s.values[kPitchRiseMs], bpm));
        ok = send_param(s, kPitchReturnMs, effective_value(kPitchReturnMs, s.values[kPitchReturnMs], bpm)) && ok;
        break;
    case kEffectFreqShifter:
        ok = send_param(s, kFreqRiseMs, effective_value(kFreqRiseMs, s.values[kFreqRiseMs], bpm));
        ok = send_param(s, kFreqReturnMs, effective_value(kFreqReturnMs, s.values[kFreqReturnMs], bpm)) && ok;
        break;
    case kEffectGlitch:
        ok = send_param(s, kGlitchBpm, bpm ? bpm : s.values[kGlitchBpm]);
        ok = send_param(s, kGlitchClock, bpm ? 0 : s.values[kGlitchClock]) && ok;
        break;
    case kEffectSlicer:
        ok = send_param(s, kSlicerBpm, bpm ? bpm : s.values[kSlicerBpm]);
        ok = send_param(s, kSlicerClock, bpm ? 0 : s.values[kSlicerClock]) && ok;
        break;
    case kEffectTapeStop:
        ok = send_param(s, kTapeStopMs, effective_value(kTapeStopMs, s.values[kTapeStopMs], bpm));
        ok = send_param(s, kTapeStartMs, effective_value(kTapeStartMs, s.values[kTapeStartMs], bpm)) && ok;
        break;
    default:
        break;
    }
    if (ok) {
        s.clock_bpm[mode] = bpm;
        s.dirty = true;
    }
}

bool perform(State &s, int mode, bool active)
{
    const int bit = 1 << mode;
    const int next = (active_mask(s) & ~bit) | (active ? bit : 0);
    if (!send_performance(s, next)) return false;
    s.control_error = RESONA_OK;
    s.active[mode] = active;
    s.dirty = true;
    update_led(s);
    return true;
}

void set_value(State &s, int mode, Parameter id, int value)
{
    if (s.values[id] == value) return;
    const auto actual = effective_value(id, value, received_bpm(s, mode));
    if (send_param(s, id, actual)) {
        s.control_error = RESONA_OK;
        s.values[id] = value;
        s.settings.params[id] = static_cast<int16_t>(value);
        schedule_save(s);
        s.dirty = true;
    }
}

void receive_midi(State &s, const resona_app_event &ev)
{
    const auto &midi = ev.u.midi;
    if (!midi.len || !midi.data) return;
    if (midi.len == 1 && midi.data[0] == 0xf8u) {
        s.clock.tick(midi.port, ev.time_ms);
        return;
    }
    if (midi.len != 3 || (midi.data[0] & 0xf0u) != 0xb0u ||
        midi.data[1] > 127 || midi.data[2] > 127) return;
    const int cc = midi.data[1];
    const int value = midi.data[2];
    if (s.settings.tuner_cc >= 0 && cc == s.settings.tuner_cc) {
        const bool on = value >= 64;
        if (on && s.page != Page::Tuner) {
            if (send_performance(s, tuner_code(s.settings.a4_tenths))) {
                s.page = Page::Tuner;
                s.dirty = true;
                update_led(s);
            }
        } else if (!on && s.page == Page::Tuner) {
            if (send_performance(s, active_mask(s))) {
                s.page = s.settings.multi_fx_mode ? Page::Chain : Page::Effect;
                s.dirty = true;
                update_led(s);
            }
        }
        return;
    }
    if (s.page == Page::Tuner) return;
    for (int mode = 0; mode < kEffectCount; ++mode) {
        const auto &m = s.settings.midi[mode];
        if (cc == m.switch_cc) {
            const bool on = value >= 64;
            if (s.active[mode] != on) perform(s, mode, on);
            continue;
        }
        const int count = parameter_count(mode);
        for (int i = 0; i < count; ++i) {
            if (m.cc[i] != cc) continue;
            const auto id = mode_parameter(mode, i);
            const auto &spec = kParameters[id];
            set_value(s, mode, id, spec.min + ((spec.max - spec.min) * value + 63) / 127);
            break;
        }
    }
}

int midi_row_count(int mode)
{
    if (mode == kMidiMenuTuner) return 1;
    return parameter_count(mode) + (has_tempo_sync(mode) ? 2 : 1);
}

void edit_midi(State &s, int delta)
{
    if (s.midi_mode == kMidiMenuTuner) {
        const int next = bound(int(s.settings.tuner_cc) + delta, -1, 127);
        if (int(s.settings.tuner_cc) == next) return;
        s.settings.tuner_cc = static_cast<int8_t>(next);
        schedule_save(s);
        return;
    }
    auto &m = s.settings.midi[s.midi_mode];
    const bool sync_row = has_tempo_sync(s.midi_mode) && s.midi_row == 1;
    if (sync_row) {
        m.sync = delta > 0 ? 1u : 0u;
    } else {
        const int param_offset = has_tempo_sync(s.midi_mode) ? 2 : 1;
        const bool is_switch = s.midi_row == 0;
        const int local_idx = is_switch ? -1 : s.midi_row - param_offset;
        int8_t &target = is_switch ? m.switch_cc : m.cc[local_idx];
        const int next = bound(int(target) + delta, -1, 127);
        if (int(target) == next) return;
        if (next >= 0) {
            if (!is_switch && m.switch_cc == next) m.switch_cc = -1;
            const int count = parameter_count(s.midi_mode);
            for (int i = 0; i < count; ++i) {
                if (m.cc[i] == next) m.cc[i] = -1;
            }
        }
        target = static_cast<int8_t>(next);
    }
    s.save_pending = true;
    s.save_at = s.now_ms + kSaveDelayMs;
}

void set_multi_fx_mode(State &s, bool enabled)
{
    const uint8_t next = enabled ? 1u : 0u;
    if (s.settings.multi_fx_mode == next) return;
    s.settings.multi_fx_mode = next;
    s.save_pending = true;
    s.save_at = s.now_ms + kSaveDelayMs;
}

void reset_all_defaults(State &s)
{
    init_default_settings(s.settings);
    s.mode = kEffectFeedbacker;
    s.row = 0;
    s.midi_mode = 0;
    s.midi_row = 0;
    for (int i = 0; i < kEffectCount; ++i) {
        s.active[i] = false;
        s.clock_bpm[i] = -1;
    }
    for (uint32_t i = 0; i < kParamCount; ++i) {
        s.values[i] = kParameters[i].initial;
        if (s.ready) send_param(s, static_cast<Parameter>(i), s.values[i]);
    }
    if (s.ready) send_performance(s, 0);
    s.save_pending = false;
    if (s.p->app_store_write) {
        s.control_error = s.p->app_store_write(0, &s.settings, sizeof(s.settings));
    }
    s.notice_text = "Defaults restored";
    s.notice_until = s.now_ms + 2500u;
    if (!s.notice_until) s.notice_until = 1u;
    s.page = Page::Menu;
    s.menu_row = kMenuReset;
    update_led(s);
}

void select_menu(State &s)
{
    if (s.menu_row >= 0 && s.menu_row < kEffectCount) {
        if (s.mode != s.menu_row) {
            s.mode = s.menu_row;
            s.settings.last_mode = static_cast<uint8_t>(s.mode);
            schedule_save(s);
        }
        s.page = Page::Effect;
        s.row = 0;
    } else if (s.menu_row == kMenuTuner) {
        if (send_performance(s, tuner_code(s.settings.a4_tenths))) s.page = Page::Tuner;
    } else if (s.menu_row == kMenuMultiFx) {
        set_multi_fx_mode(s, !s.settings.multi_fx_mode);
    } else if (s.menu_row == kMenuMidi) {
        s.page = Page::MidiMenu;
    } else if (s.menu_row == kMenuReset) {
        s.confirm_row = 0; // Default to Cancel for safety.
        s.page = Page::ConfirmReset;
    }
    update_led(s);
}

void back(State &s)
{
    switch (s.page) {
    case Page::Effect:
    case Page::Chain:
        s.page = Page::Menu;
        s.menu_row = s.mode;
        break;
    case Page::Menu:
        s.page = s.settings.multi_fx_mode ? Page::Chain : Page::Effect;
        update_led(s);
        break;
    case Page::MidiMenu:
    case Page::ConfirmReset:
        s.page = Page::Menu;
        break;
    case Page::Midi:
        s.page = Page::MidiMenu;
        break;
    case Page::Tuner:
        if (send_performance(s, active_mask(s))) {
            s.page = s.settings.multi_fx_mode ? Page::Chain : Page::Effect;
            update_led(s);
        }
        break;
    }
}

void turn(State &s, uint32_t encoder, int delta)
{
    const bool selector = encoder == RESONA_INPUT_SELECTOR;
    switch (s.page) {
    case Page::Chain:
        if (selector) {
            const int col = (kEffectCount - 1) - s.mode;
            const int next_col = bound(col + delta, 0, kEffectCount - 1);
            const int next_mode = (kEffectCount - 1) - next_col;
            if (next_mode != s.mode) {
                s.mode = next_mode;
                s.settings.last_mode = static_cast<uint8_t>(s.mode);
                schedule_save(s);
                update_led(s);
            }
        }
        break;
    case Page::Effect: {
        Parameter visible[kMaxEffectParams]{};
        const int count = visible_effect_params(s, s.mode, visible);
        s.row = bound(s.row, 0, count - 1);
        if (selector) {
            s.row = bound(s.row + delta, 0, count - 1);
        } else {
            const auto id = visible[s.row];
            const auto &spec = kParameters[id];
            if (!is_discrete_param(id)) delta = enc2_delta(s, id, delta);
            set_value(s, s.mode, id, bound(s.values[id] + delta, spec.min, spec.max));
            // Keep cursor in bounds if Clock toggled row count (e.g. Glitch).
            Parameter next_visible[kMaxEffectParams]{};
            const int next_count = visible_effect_params(s, s.mode, next_visible);
            s.row = bound(s.row, 0, next_count - 1);
        }
        break;
    }
    case Page::Menu:
        if (selector) {
            s.menu_row = bound(s.menu_row + delta, 0, kMenuCount - 1);
        } else if (s.menu_row == kMenuMultiFx) {
            set_multi_fx_mode(s, delta > 0);
        }
        break;
    case Page::MidiMenu:
        if (selector) s.midi_mode = bound(s.midi_mode + delta, 0, kMidiMenuCount - 1);
        break;
    case Page::ConfirmReset:
        if (selector) s.confirm_row = bound(s.confirm_row + delta, 0, 1);
        break;
    case Page::Midi: {
        const int rows = midi_row_count(s.midi_mode);
        if (selector) {
            s.midi_row = bound(s.midi_row + delta, 0, rows - 1);
        } else {
            const bool is_sync = s.midi_mode != kMidiMenuTuner &&
                                 has_tempo_sync(s.midi_mode) && s.midi_row == 1;
            if (!is_sync) {
                const int target = kMidiEncoderBase + s.midi_mode * (kMaxEffectParams + 2) + s.midi_row;
                delta = enc2_delta(s, target, delta);
            }
            edit_midi(s, delta);
        }
        break;
    }
    case Page::Tuner:
        if (!selector) {
            const int next = bound(s.settings.a4_tenths + enc2_delta(s, kTunerEncoderTarget, delta),
                                   kA4MinTenths, kA4MaxTenths);
            if (next != s.settings.a4_tenths && send_performance(s, tuner_code(next))) {
                s.settings.a4_tenths = next;
                s.control_error = RESONA_OK;
                s.save_pending = true;
                s.save_at = s.now_ms + kSaveDelayMs;
            }
        }
        break;
    }
}

void event(void *memory, const resona_app_event *ev)
{
    auto &s = *static_cast<State *>(memory);
    s.now_ms = ev->time_ms;
    if (ev->kind == RESONA_APP_EV_MIDI) {
        receive_midi(s, *ev);
        return;
    }
    if (ev->kind == RESONA_APP_EV_CHANGED) {
        const auto reason = ev->u.changed.what;
        if (!s.ready && !s.job && reason == RESONA_CHANGED_MODELS) load_pack(s);
        if (s.ready && (reason == RESONA_CHANGED_PRESET || reason == RESONA_CHANGED_CHAIN) &&
            !matches_program(s)) {
            load_pack(s);
        }
        return;
    }
    if (ev->kind == RESONA_APP_EV_KEY && ev->u.key.key == kFootswitch) {
        const bool down = ev->u.key.down != 0;
        if (down && !s.foot_down && (s.page == Page::Effect || s.page == Page::Chain)) {
            perform(s, s.mode, !s.active[s.mode]);
        }
        s.foot_down = down;
        return;
    }
    if (ev->kind != RESONA_APP_EV_INPUT) return;
    const auto &in = ev->u.input;
    const bool selector = in.input == RESONA_INPUT_SELECTOR;
    if (in.input != RESONA_INPUT_CUSTOMIZE && !selector) return;
    if (selector || in.kind != RESONA_EVENT_TURN) s.enc2_target = -1;
    if (selector && in.kind == RESONA_EVENT_LONG) s.locked = !s.locked;
    else if (!selector && in.kind == RESONA_EVENT_CLICK &&
             (s.page == Page::Effect || s.page == Page::Chain)) {
        perform(s, s.mode, !s.active[s.mode]);
    } else if (!s.locked) {
        if (selector && in.kind == RESONA_EVENT_DOUBLE) back(s);
        else if (in.kind == RESONA_EVENT_CLICK && !selector) back(s);
        else if (in.kind == RESONA_EVENT_CLICK && selector && s.page == Page::Menu) select_menu(s);
        else if (in.kind == RESONA_EVENT_CLICK && selector && s.page == Page::ConfirmReset) {
            if (s.confirm_row == 1) reset_all_defaults(s);
            else s.page = Page::Menu;
        } else if (in.kind == RESONA_EVENT_CLICK && selector && s.page == Page::MidiMenu) {
            s.midi_row = 0;
            s.page = Page::Midi;
        } else if (in.kind == RESONA_EVENT_CLICK && selector && s.page == Page::Chain) {
            s.row = 0;
            s.page = Page::Effect;
            update_led(s);
        } else if (in.kind == RESONA_EVENT_CLICK && selector && s.page == Page::Effect &&
                   s.settings.multi_fx_mode) {
            s.page = Page::Chain;
            update_led(s);
        } else if (in.kind == RESONA_EVENT_TURN && in.value) turn(s, in.input, bound(in.value, -2000, 2000));
        else return;
    } else return;
    s.dirty = true;
}

void format_value(State &s, Parameter id, char *out, unsigned size)
{
    const int value = s.values[id];
    if (is_level_param(id)) {
        const int mag = value < 0 ? -value : value;
        const char *sign = value < 0 ? "-" : (value > 0 ? "+" : "");
        s.p->format(out, size, "%s%d.%d dB", sign, mag / 10, mag % 10);
        return;
    }
    switch (id) {
    case kGlitchMode:
        s.p->format(out, size, "%s", kGlitchModeNames[bound(value, 0, 3)]);
        break;
    case kGlitchClock:
    case kSlicerClock:
        s.p->format(out, size, "%s", kClockNames[bound(value, 0, 1)]);
        break;
    case kGlitchDiv:
        s.p->format(out, size, "%s", kGlitchDivNames[bound(value, 0, 4)]);
        break;
    case kSlicerPattern:
        s.p->format(out, size, "%s", kPatternNames[bound(value, 0, 5)]);
        break;
    case kRetroBand:
        s.p->format(out, size, "%s", kRetroBandNames[bound(value, 0, 3)]);
        break;
    case kTapeMode:
        s.p->format(out, size, "%s", kTapeModeNames[bound(value, 0, 3)]);
        break;
    case kGlitchBpm:
    case kSlicerBpm:
        s.p->format(out, size, "%d", value);
        break;
    case kFbRiseMs:
        s.p->format(out, size, "%d.%d s", value / 10, value % 10);
        break;
    case kRetroOffTime:
        if (value == 0) s.p->format(out, size, "OFF");
        else s.p->format(out, size, "%d.%d s", value / 10, value % 10);
        break;
    case kRetroWarbleRate:
        s.p->format(out, size, "%d.%d Hz", value / 10, value % 10);
        break;
    default:
        s.p->format(out, size, "%d %s", value, kParameters[id].unit);
        break;
    }
}

void read_display(State &s, const uint16_t *pixels, uint32_t stride, uint32_t height)
{
    s.bend_progress = 0;
    s.bend_tenths = 0;
    s.slice_step = -1;
    s.retro_progress = 0;
    s.tape_progress = 0;
    if (!pixels || stride < kTelemetryWords || height <= kTelemetryY) return;
    const auto *words = pixels + stride * kTelemetryY;
    if (words[0] != kTelemetryMagic ||
        words[6] != (words[0] ^ words[1] ^ words[2] ^ words[3] ^ words[4] ^ words[5] ^ kTelemetryCheck) ||
        words[1] > 1000 || words[2] > 480 ||
        (words[3] > 15 && words[3] != kTelemetryStepOff) || words[5] > 1000) return;
    const uint16_t retro = words[4] & 0x03ffu;
    if (retro > 1000) return;
    s.bend_progress = words[1];
    s.bend_tenths = int(words[2]) - 240;
    s.slice_step = words[3] == kTelemetryStepOff ? -1 : int(words[3]);
    s.retro_progress = retro;
    s.tape_progress = words[5];
    if (words[4] & kTelemetryFlagInputPeak) {
        s.input_peak_until = s.now_ms + 900u;
        if (!s.input_peak_until) s.input_peak_until = 1u;
    }
}

bool peak_active(const State &s)
{
    return s.input_peak_until != 0 && int32_t(s.input_peak_until - s.now_ms) > 0;
}

void frame(void *memory, uint32_t elapsed_ms)
{
    auto &s = *static_cast<State *>(memory);
    s.now_ms = s.p->millis ? s.p->millis() : s.now_ms + elapsed_ms;
    finish_job(s);
    for (int mode = 0; mode < kEffectCount; ++mode) update_tempo(s, mode);
    if (s.save_pending && int32_t(s.now_ms - s.save_at) >= 0) {
        s.save_pending = false;
        if (s.p->app_store_write) {
            s.control_error = s.p->app_store_write(0, &s.settings, sizeof(s.settings));
            s.dirty = true;
        }
    }
    const bool tuning = s.page == Page::Tuner;
    if (s.input_peak_shown && !peak_active(s)) s.dirty = true;
    const bool pitch_anim = s.active[kEffectPitch] || s.bend_progress > 0;
    const bool retro_anim = s.active[kEffectRetrorizer] || s.retro_progress > 0;
    const bool tape_anim = s.active[kEffectTapeStop] || s.tape_progress > 0;
    const bool animate = s.ready && (
        (s.page == Page::Effect &&
         ((s.mode == kEffectPitch && pitch_anim) ||
          (s.mode == kEffectRetrorizer && retro_anim) ||
          (s.mode == kEffectTapeStop && tape_anim) ||
          (s.mode == kEffectSlicer && s.active[kEffectSlicer]))) ||
        (s.page == Page::Chain && (pitch_anim || retro_anim || tape_anim)));
    if (!s.p->screen_begin || !s.p->screen_present) return;
    const bool poll_only = !s.dirty && !tuning && !animate;
    if (poll_only) {
        if (!s.ready || int32_t(s.now_ms - s.peak_poll_at) < 0) return;
    }
    const bool telemetry = s.ready && !tuning && s.p->program_effect_screen_draw(0, 1) >= 0;
    uint16_t *pixels = nullptr;
    uint32_t stride = 0;
    resona_ui *ui = s.p->screen_begin(&pixels, &stride);
    if (!ui) return;
    if (telemetry) {
        s.peak_poll_at = s.now_ms + 50u;
        read_display(s, pixels, stride, ui->height);
    } else {
        read_display(s, nullptr, stride, ui->height);
    }
    const bool show_peak = !tuning && peak_active(s);
    if (poll_only && show_peak == s.input_peak_shown) return;
    s.dirty = false;
    s.input_peak_shown = show_peak;

    View v{};
    v.page = s.page;
    v.mode = (s.page == Page::Midi || s.page == Page::MidiMenu)
                 ? (s.midi_mode < kEffectCount ? s.midi_mode : -1)
                 : s.mode;
    v.menu_accent_mode = s.menu_row < kEffectCount ? s.menu_row : -1;
    v.locked = s.locked;
    v.active = s.active[s.mode];
    v.active_mask = static_cast<uint8_t>(active_mask(s));
    v.other_active_mask = static_cast<uint8_t>(v.active_mask & ~(1u << s.mode));
    v.ready = s.ready;
    v.multi_fx_mode = s.settings.multi_fx_mode != 0;
    v.input_peak = show_peak;

    char text[kDisplayRows][24]{};
    char message[42]{};
    char bend[16]{};
    char reference[16]{};
    if (tuning) {
        const int freq = s.settings.a4_tenths;
        s.p->format(reference, sizeof(reference), "A4 %d.%dHZ", freq / 10, freq % 10);
        v.tuner_reference = reference;
    }
    if (s.page == Page::Effect || s.page == Page::Chain) {
        v.bend_progress = s.bend_progress;
        v.retro_progress = s.retro_progress;
        v.tape_progress = s.tape_progress;
    }
    if (s.page == Page::Effect) {
        const int magnitude = s.bend_tenths < 0 ? -s.bend_tenths : s.bend_tenths;
        s.p->format(bend, sizeof(bend), "NOW %s%d.%d st", s.bend_tenths < 0 ? "-" :
                    (s.bend_tenths ? "+" : ""), magnitude / 10, magnitude % 10);
        v.bend_value = bend;
        v.slice_pattern = s.values[kSlicerPattern];
        v.slice_step = s.slice_step;
    }
    if (s.setup_error || s.control_error) {
        s.p->format(message, sizeof(message), "%s (%d)", s.setup_error ? "DSP setup" : "Control",
                    s.setup_error ? s.setup_error : s.control_error);
        v.message = message;
    } else if (s.job) {
        v.message = "Loading DSP";
    } else if (s.page == Page::Menu && s.notice_text && s.notice_until != 0 &&
               int32_t(s.notice_until - s.now_ms) > 0) {
        v.message = s.notice_text;
    } else if (s.page == Page::Effect && has_tempo_sync(s.mode) && s.settings.midi[s.mode].sync) {
        if (s.clock_bpm[s.mode] > 0) {
            s.p->format(message, sizeof(message), "MIDI CLOCK %d BPM", s.clock_bpm[s.mode]);
        } else {
            s.p->format(message, sizeof(message), "MIDI CLOCK WAITING");
        }
        v.message = message;
    }

    if (s.page == Page::Effect) {
        Parameter visible[kMaxEffectParams]{};
        const int total = visible_effect_params(s, s.mode, visible);
        s.row = bound(s.row, 0, total - 1);
        const int max_rows = s.mode == kEffectSlicer ? 4 : kDisplayRows;
        v.total = total;
        v.selected = s.row;
        v.first = scroll_first(s.row, total, max_rows);
        v.count = total - v.first;
        if (v.count > max_rows) v.count = max_rows;
        for (int i = 0; i < v.count; ++i) {
            const auto id = visible[v.first + i];
            format_value(s, id, text[i], sizeof(text[i]));
            v.rows[i] = {kParameters[id].name, text[i]};
        }
    } else if (s.page == Page::Menu) {
        v.total = kMenuCount;
        v.selected = s.menu_row;
        v.first = scroll_first(s.menu_row, kMenuCount, kDisplayRows);
        v.count = kMenuCount - v.first;
        if (v.count > kDisplayRows) v.count = kDisplayRows;
        for (int i = 0; i < v.count; ++i) {
            const int logical = v.first + i;
            if (logical < kEffectCount) {
                v.rows[i] = {kEffects[logical].name, s.active[logical] ? "ON" : nullptr};
            } else if (logical == kMenuTuner) {
                v.rows[i] = {"Tuner", nullptr};
            } else if (logical == kMenuMultiFx) {
                v.rows[i] = {"MultiFxMode", s.settings.multi_fx_mode ? "ON" : "OFF"};
            } else if (logical == kMenuMidi) {
                v.rows[i] = {"MIDI Settings", ">"};
            } else {
                v.rows[i] = {"Reset Defaults", ">"};
            }
        }
    } else if (s.page == Page::ConfirmReset) {
        v.selected = s.confirm_row;
    } else if (s.page == Page::MidiMenu) {
        v.total = kMidiMenuCount;
        v.selected = s.midi_mode;
        v.first = scroll_first(s.midi_mode, kMidiMenuCount, kDisplayRows);
        v.count = kMidiMenuCount - v.first;
        if (v.count > kDisplayRows) v.count = kDisplayRows;
        for (int i = 0; i < v.count; ++i) {
            const int m = v.first + i;
            if (m == kMidiMenuTuner) {
                const int cc = s.settings.tuner_cc;
                if (cc < 0) s.p->format(text[i], sizeof(text[i]), "--");
                else s.p->format(text[i], sizeof(text[i]), "CC %d", cc);
                v.rows[i] = {"Tuner", text[i]};
            } else {
                const int cc = s.settings.midi[m].switch_cc;
                if (cc < 0) s.p->format(text[i], sizeof(text[i]), "--");
                else s.p->format(text[i], sizeof(text[i]), "CC %d", cc);
                v.rows[i] = {kEffects[m].name, text[i]};
            }
        }
    } else if (s.page == Page::Midi) {
        if (s.midi_mode == kMidiMenuTuner) {
            v.total = 1;
            v.selected = 0;
            v.first = 0;
            v.count = 1;
            const int cc = s.settings.tuner_cc;
            if (cc < 0) s.p->format(text[0], sizeof(text[0]), "--");
            else s.p->format(text[0], sizeof(text[0]), "CC %d", cc);
            v.rows[0] = {"ON/OFF", text[0]};
        } else {
            const auto &midi = s.settings.midi[s.midi_mode];
            const bool syncable = has_tempo_sync(s.midi_mode);
            const int total = midi_row_count(s.midi_mode);
            s.midi_row = bound(s.midi_row, 0, total - 1);
            v.total = total;
            v.selected = s.midi_row;
            v.first = scroll_first(s.midi_row, total, kDisplayRows);
            v.count = total - v.first;
            if (v.count > kDisplayRows) v.count = kDisplayRows;
            for (int i = 0; i < v.count; ++i) {
                const int logical = v.first + i;
                if (logical == 0) {
                    if (midi.switch_cc < 0) s.p->format(text[i], sizeof(text[i]), "--");
                    else s.p->format(text[i], sizeof(text[i]), "CC %d", midi.switch_cc);
                    v.rows[i] = {"ON/OFF", text[i]};
                    continue;
                }
                if (syncable && logical == 1) {
                    v.rows[i] = {"Tempo Sync", midi.sync ? "ON" : "OFF"};
                    continue;
                }
                const int local_idx = logical - (syncable ? 2 : 1);
                const auto id = mode_parameter(s.midi_mode, local_idx);
                const int cc = midi.cc[local_idx];
                if (cc < 0) s.p->format(text[i], sizeof(text[i]), "--");
                else s.p->format(text[i], sizeof(text[i]), "CC %d", cc);
                v.rows[i] = {kParameters[id].name, text[i]};
            }
        }
    }

    if (tuning && s.ready) {
        view_rect(ui, 0, 0, 320, 172, RESONA_RGB(16, 22, 30));
        s.p->program_effect_screen_draw(0, 1);
        draw_tuner_chrome(ui, v);
    } else {
        draw_view(ui, v);
    }
    s.p->screen_present(0, 0, 320, 172);
}

constexpr resona_app kApp = {
    RESONA_PLATFORM_VERSION, sizeof(resona_app),
    "org.nslab.unusual-fxs", "UnusualFxs", kAppVersion, sizeof(State), 0,
    init, event, frame,
};
} // namespace

extern "C" RESONA_EXPORT const resona_app *resona_app_get()
{
    return &kApp;
}
