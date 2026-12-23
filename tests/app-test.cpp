#include <cassert>
#include <cstdarg>
#include <cstring>
#include <cmath>
#include <cstdio>
#include <resona/platform.h>
#include "../algorithms/unusual-fxs-dsp/src/parameters.h"
#include "../algorithms/unusual-fxs-dsp/src/telemetry.h"
#include "../src/view.h"

namespace {
using namespace momentary_fx;
constexpr uint32_t kEntry = RESONA_ENTRY(RESONA_ENTRY_PACK, 7);

float wire_values[kWireParamCount]{};
int logical_values[kParamCount]{};
int performance_value = 0;

resona_rgb_config led{};
uint32_t enc1_flags{}, enc2_flags{};
bool loaded{}, submitted{}, fail_set{}, missing{};
bool meter_fixture{};
bool input_peak_fixture{};
uint16_t display[320 * 172]{};
resona_ui ui{};

int entries() { return missing ? 0 : 1; }
int entry_info(uint32_t position, resona_entry_info *out)
{
    assert(position == 0);
    *out = {};
    out->id = kEntry;
    out->kind = RESONA_ENTRY_PACK;
    std::strcpy(out->name, kPackName);
    return RESONA_OK;
}
int edit_chain(const resona_chain_edit *edit)
{
    assert(edit->op == RESONA_CHAIN_SET && edit->source == RESONA_CHAIN_RPK);
    assert(edit->entry == kEntry);
    submitted = true;
    return 1;
}
int job(resona_program_job *out)
{
    *out = {};
    out->id = 1;
    out->state = submitted ? RESONA_PROGRAM_COMPLETE : RESONA_PROGRAM_IDLE;
    if (submitted) loaded = true;
    return RESONA_OK;
}
int chain(resona_chain_view *out)
{
    *out = {};
    if (loaded) {
        out->count = 1;
        out->effects[0].source = RESONA_CHAIN_RPK;
        out->effects[0].enabled = 1;
        out->effects[0].parameter_count = kWireParamCount;
        std::strcpy(out->effects[0].name, kPackName);
    }
    return RESONA_OK;
}
int set_param(uint32_t effect, uint32_t index, float value)
{
    assert(effect == 0 && index < kWireParamCount);
    if (fail_set) return RESONA_ERR_STATE;
    wire_values[index] = value;
    if (index == kWirePerformance) {
        performance_value = int(std::lround(value));
    } else if (index == kWireParamCommit) {
        const uint32_t bits = static_cast<uint32_t>(std::lround(value));
        if (bits >= kParamPacketBase) {
            const uint32_t slot = (bits >> 14) & 0x3Fu;
            const int decoded = static_cast<int>(bits & 0x3FFFu) - kParamPacketValueOffset;
            assert(slot < kParamCount);
            logical_values[slot] = decoded;
        } else {
            const uint32_t slot = static_cast<uint32_t>(std::lround(wire_values[kWireParamSlot]));
            const int decoded = static_cast<int>(std::lround(wire_values[kWireParamValue]));
            assert(slot < kParamCount);
            logical_values[slot] = decoded;
        }
    }
    return RESONA_OK;
}
int enable(uint32_t enabled) { (void)enabled; return RESONA_OK; }
int draw_effect_seq{};
int draw_seq{};
int tuner_ref_seq{};
uint32_t tuner_ref_scale{};
int32_t tuner_ref_x{};
int32_t tuner_ref_y{};
uint16_t tuner_ref_color{};
int draw_effect(uint32_t, uint32_t)
{
    draw_effect_seq = ++draw_seq;
    if (meter_fixture) {
        auto *words = display + 320 * kTelemetryY;
        words[0] = kTelemetryMagic;
        words[1] = 500;
        words[2] = 180; // -6.0 semitones
        words[3] = 3;
        words[4] = 500u | (input_peak_fixture ? kTelemetryFlagInputPeak : 0u); // Retrorizer 50% fill + peak flag
        words[5] = 500u; // Tape Stop 50% fill
        words[6] = words[0] ^ words[1] ^ words[2] ^ words[3] ^ words[4] ^ words[5] ^ kTelemetryCheck;
    }
    return RESONA_OK;
}
int enable_effect(uint32_t effect, uint32_t enabled)
{
    assert(effect == 0);
    (void)enabled;
    return RESONA_OK;
}
void config(uint32_t input, uint32_t flags)
{
    if (input == RESONA_INPUT_SELECTOR) enc1_flags = flags;
    if (input == RESONA_INPUT_CUSTOMIZE) enc2_flags = flags;
}
int rgb(const resona_rgb_config *c) { led = *c; return RESONA_OK; }
resona_ui *no_screen(uint16_t **, uint32_t *) { return nullptr; }
bool shows_bend{};
bool shows_chain{};
bool saw_fb_rise_30s{};
bool saw_level_zero{};
bool saw_level_pos{};
bool saw_level_neg{};
bool saw_defaults_restored{};
bool saw_retro_off_off{};
bool saw_retro_off_ms{};
bool saw_input_peak_text{};
bool saw_scroll_up{};
bool saw_scroll_down{};
void fill(void *, int32_t x, int32_t y, int32_t width, int32_t height, uint16_t color)
{
    assert(x >= 0 && y >= 0 && x + width <= 320 && y + height <= 172);
    if (x == 310 && y == 41 && width == 7 && height == 1) saw_scroll_up = true;
    if (x == 310 && y == 124 && width == 7 && height == 1) saw_scroll_down = true;
    for (int row = y; row < y + height; ++row) {
        for (int column = x; column < x + width; ++column) display[row * 320 + column] = color;
    }
}

char header_text[64]{};
char title_text[64]{};
char last_row_text[64]{};
uint16_t last_row_color{};
uint16_t last_locked_color{};
bool saw_locked_badge{};
unsigned char storage[4096]{};
uint32_t stored_bytes{}, store_writes{};

int read_store(uint32_t offset, void *dst, uint32_t size)
{
    if (offset > stored_bytes || size > stored_bytes - offset) return RESONA_ERR_STORAGE;
    std::memcpy(dst, storage + offset, size);
    return RESONA_OK;
}
int write_store(uint32_t offset, const void *src, uint32_t size)
{
    assert(offset + size <= sizeof(storage));
    std::memcpy(storage + offset, src, size);
    if (stored_bytes < offset + size) stored_bytes = offset + size;
    ++store_writes;
    return RESONA_OK;
}
void draw_text(void *, int32_t x, int32_t y, uint32_t scale, uint16_t color, const char *value)
{
    if (std::strcmp(value, "NOW -6.0 st") == 0) shows_bend = true;
    if (std::strcmp(value, "3.0 s") == 0) saw_fb_rise_30s = true;
    if (std::strcmp(value, "0.0 dB") == 0) saw_level_zero = true;
    if (std::strcmp(value, "+1.5 dB") == 0) saw_level_pos = true;
    if (std::strcmp(value, "-3.2 dB") == 0) saw_level_neg = true;
    if (std::strcmp(value, "Defaults restored") == 0) saw_defaults_restored = true;
    if (std::strcmp(value, "OFF") == 0 && y >= 37) saw_retro_off_off = true;
    if (std::strcmp(value, "2.5 s") == 0 && y >= 37) saw_retro_off_ms = true;
    if (std::strcmp(value, "! INPUT PEAK !  LOWER INPUT LEVEL") == 0) saw_input_peak_text = true;
    if (x == 8 && y == 7 && std::strcmp(value, "CHAIN") == 0) shows_chain = true;
    if (std::strcmp(value, "LOCKED") == 0) {
        saw_locked_badge = true;
        last_locked_color = color;
    }
    if (x == 8 && y == 9) std::snprintf(title_text, sizeof(title_text), "%s", value);
    if ((x == 234 && y == 13) || (x >= 160 && y == 9)) {
        std::snprintf(header_text, sizeof(header_text), "%s", value);
        if (x >= 160 && y == 9) {
            tuner_ref_seq = ++draw_seq;
            tuner_ref_scale = scale;
            tuner_ref_x = x;
            tuner_ref_y = y;
            tuner_ref_color = color;
        }
    }
    if (x == 17) {
        std::snprintf(last_row_text, sizeof(last_row_text), "%s", value);
        last_row_color = color;
    }
}
resona_ui *screen(uint16_t **pixels, uint32_t *stride)
{
    *pixels = display;
    *stride = 320;
    return &ui;
}
void present(int32_t, int32_t, int32_t, int32_t) {}
int format(char *out, uint32_t cap, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    const int result = std::vsnprintf(out, cap, fmt, args);
    va_end(args);
    return result;
}
void gesture(const resona_app *app, void *state, uint32_t encoder, uint32_t kind, int delta = 0,
             uint32_t time = 0)
{
    resona_app_event ev{};
    ev.kind = RESONA_APP_EV_INPUT;
    ev.time_ms = time;
    ev.u.input.input = encoder;
    ev.u.input.kind = kind;
    ev.u.input.value = delta;
    app->event(state, &ev);
}
void midi(const resona_app *app, void *state, const uint8_t *data, uint32_t size, uint32_t time = 0)
{
    resona_app_event ev{};
    ev.kind = RESONA_APP_EV_MIDI;
    ev.time_ms = time;
    ev.u.midi.port = RESONA_MIDI_USB;
    ev.u.midi.data = data;
    ev.u.midi.len = size;
    app->event(state, &ev);
}
void cc(const resona_app *app, void *state, uint8_t number, uint8_t value)
{
    const uint8_t data[] = {0xb0, number, value};
    midi(app, state, data, sizeof(data));
}
void select_menu(const resona_app *app, void *state, int index)
{
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_DOUBLE);
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_TURN, -30);
    if (index > 0) gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_TURN, index);
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_CLICK);
}
void select_midi(const resona_app *app, void *state, int effect_index)
{
    // Open Global Menu -> MIDI Settings (index 9) -> MidiMenu -> effect_index
    select_menu(app, state, kEffectCount + 2);
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_TURN, -10);
    if (effect_index > 0) gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_TURN, effect_index);
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_CLICK);
}

void test_encoder_acceleration(const resona_app *app, void *state, const resona_platform *platform)
{
    assert(app->init(state, platform) == RESONA_OK);
    app->frame(state, 1);
    select_menu(app, state, kEffectPitch);
    const auto turn = [&](int delta, uint32_t time) {
        gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_TURN, delta, time);
    };
    const auto row = [&](int delta) {
        gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_TURN, delta);
    };
    turn(1, 100); assert(logical_values[kPitchShift] == 13);
    turn(1, 185); assert(logical_values[kPitchShift] == 16);
    turn(1, 225); assert(logical_values[kPitchShift] == 24);
    turn(-1, 226); assert(logical_values[kPitchShift] == 23);
    turn(-1, 266); assert(logical_values[kPitchShift] == 15);
    turn(-1, 351); assert(logical_values[kPitchShift] == 12);
    turn(-1, 437); assert(logical_values[kPitchShift] == 11);
    turn(-1, 437); assert(logical_values[kPitchShift] == 10);
    row(1);
    turn(1, 438); assert(logical_values[kPitchRiseMs] == 201);
    turn(1, 478); assert(logical_values[kPitchRiseMs] == 209);
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_CLICK);
    turn(1, 479); assert(logical_values[kPitchRiseMs] == 210);

    // Slicer discrete vs numeric params
    select_menu(app, state, kEffectSlicer);
    turn(1, 500); assert(logical_values[kSlicerPattern] == 2);
    turn(1, 510); assert(logical_values[kSlicerPattern] == 3);
    turn(2, 520); assert(logical_values[kSlicerPattern] == 5);
    row(1);
    turn(1, 530); assert(logical_values[kSlicerClock] == 1);
    turn(-1, 540); assert(logical_values[kSlicerClock] == 0);
    row(1);
    turn(1, 550); assert(logical_values[kSlicerBpm] == 121);
    turn(1, 590); assert(logical_values[kSlicerBpm] == 129);
    row(1);
    turn(1, 600); assert(logical_values[kSlicerLevel] == 1);
    turn(1, 640); assert(logical_values[kSlicerLevel] == 9);
    turn(20, 650); assert(logical_values[kSlicerLevel] == 120);

    // Pitch MIDI via MIDI Settings submenu (default Pitch switch CC = 81)
    select_midi(app, state, kEffectPitch);
    turn(1, 700);
    turn(1, 740); // 81 + 1 + 8 = 90
    cc(app, state, 90, 127); assert(performance_value & (1 << kEffectPitch));
    cc(app, state, 90, 0); assert(!(performance_value & (1 << kEffectPitch)));
    row(1);
    turn(1, 750); // Tempo Sync stays boolean.
    turn(-1, 760);
    row(1);
    turn(1, 770);
    turn(1, 810); // Shift CC starts at -1, then 0, then 8.
    cc(app, state, 8, 127); assert(logical_values[kPitchShift] == 24);
}

void test_v1_migration_and_tuner(const resona_app *app, void *state, resona_platform *platform)
{
    platform->app_store_read = read_store;
    platform->app_store_write = write_store;

    // Legacy v0.4.0 storage record (without a4_tenths, testing partial read + migration).
    struct LegacyMidi { int switch_cc, sync, cc[12]; };
    struct LegacySettings { uint32_t version; LegacyMidi midi[2]; } legacy{};
    legacy.version = 0x4d465801u;
    for (auto &m : legacy.midi) for (auto &n : m.cc) n = -1;
    // v1 Pitch (0): switch=90, kSemitones(1)=23
    legacy.midi[0].switch_cc = 90;
    legacy.midi[0].cc[1] = 23;
    // v1 Slicer (1): switch=91, kBpm(8)=24
    legacy.midi[1].switch_cc = 91;
    legacy.midi[1].cc[8] = 24;
    std::memcpy(storage, &legacy, sizeof(legacy));
    stored_bytes = sizeof(legacy);
    store_writes = 0;

    assert(app->init(state, platform) == RESONA_OK);
    app->frame(state, 1);
    app->frame(state, 1);

    // Migrated Pitch & Slicer CCs work; new effects retain v2 defaults (82..86).
    cc(app, state, 23, 127);
    assert(logical_values[kPitchShift] == 24);
    cc(app, state, 90, 127);
    cc(app, state, 91, 127);
    assert(performance_value == ((1 << kEffectPitch) | (1 << kEffectSlicer)));
    cc(app, state, 80, 127); // Feedbacker default CC 80
    assert(performance_value == ((1 << kEffectFeedbacker) | (1 << kEffectPitch) | (1 << kEffectSlicer)));
    cc(app, state, 80, 0);

    // Tuner A4 reference adjust & v2 save/reload
    select_menu(app, state, kEffectCount); // Tuner
    assert(performance_value == tuner_code(4400));
    draw_effect_seq = tuner_ref_seq = 0;
    app->frame(state, 1);
    assert(std::strcmp(header_text, "A4 440.0HZ") == 0);
    assert(draw_effect_seq > 0 && tuner_ref_seq > draw_effect_seq); // Chrome drawn AFTER DSP draw!
    assert(tuner_ref_scale == 2 && tuner_ref_x >= 180 && tuner_ref_y == 9);
    assert(tuner_ref_color == RESONA_RGB(244, 246, 240));
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_TURN, 1, 1000);
    assert(performance_value == tuner_code(4401));
    app->frame(state, 1);
    assert(std::strcmp(header_text, "A4 440.1HZ") == 0);
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_TURN, -1, 1200);
    assert(performance_value == tuner_code(4400));
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_TURN, 1000, 1400);
    assert(performance_value == tuner_code(4550));
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_TURN, -1000, 1600);
    assert(performance_value == tuner_code(4250));
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_TURN, 151, 1800);
    assert(performance_value == tuner_code(4401));
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_CLICK, 0, 1800);
    assert(performance_value == ((1 << kEffectPitch) | (1 << kEffectSlicer)));
    app->frame(state, 700);
    assert(store_writes > 0);

    // Reload v2 storage and verify all migrated + saved settings persist.
    assert(app->init(state, platform) == RESONA_OK);
    app->frame(state, 1);
    app->frame(state, 1);
    select_menu(app, state, kEffectCount);
    assert(performance_value == tuner_code(4401));
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_CLICK);
    cc(app, state, 23, 127);
    assert(logical_values[kPitchShift] == 24);
    cc(app, state, 90, 127);
    cc(app, state, 91, 127);
    assert(performance_value == ((1 << kEffectPitch) | (1 << kEffectSlicer)));
    cc(app, state, 24, 127);
    assert(logical_values[kSlicerBpm] == 300);

    // Key-lock dims normal parameter text while keeping the LOCKED badge crisp.
    assert(app->init(state, platform) == RESONA_OK);
    app->frame(state, 1);
    app->frame(state, 1);
    const uint16_t unlocked_row_color = last_row_color;
    assert(unlocked_row_color == RESONA_RGB(244, 246, 240));
    saw_locked_badge = false;
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_LONG); // Lock ON
    app->frame(state, 16);
    assert(saw_locked_badge && last_locked_color == RESONA_RGB(16, 22, 30));
    assert(display[12 * 320 + 203] == RESONA_RGB(244, 246, 240)); // Bright white LOCKED pill
    assert(last_row_color != unlocked_row_color);
    assert(((last_row_color >> 11) & 0x1F) < ((unlocked_row_color >> 11) & 0x1F));
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_LONG); // Lock OFF
    app->frame(state, 16);
    assert(last_row_color == unlocked_row_color);

    platform->app_store_read = nullptr;
    platform->app_store_write = nullptr;
}

void test_scrolling_and_new_effects(const resona_app *app, void *state, resona_platform *platform)
{
    // Feedbacker (8 params -> scrolls vertically, Rise formatted as "3.0 s")
    saw_scroll_up = saw_scroll_down = false;
    saw_fb_rise_30s = false;
    assert(app->init(state, platform) == RESONA_OK);
    app->frame(state, 1);
    app->frame(state, 1);
    assert(!saw_scroll_up && saw_scroll_down);
    assert(saw_fb_rise_30s);
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_TURN, 7); // Last row: Level
    saw_scroll_up = saw_scroll_down = false;
    saw_level_zero = saw_level_pos = saw_level_neg = false;
    app->frame(state, 16);
    assert(saw_scroll_up && !saw_scroll_down);
    assert(std::strcmp(last_row_text, "Level") == 0);
    assert(saw_level_zero);
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_TURN, 15, 100);
    assert(logical_values[kFbLevel] == 15);
    app->frame(state, 16);
    assert(saw_level_pos); // "+1.5 dB"
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_TURN, -47, 250);
    assert(logical_values[kFbLevel] == -32);
    app->frame(state, 16);
    assert(saw_level_neg); // "-3.2 dB"

    // Retrorizer (11 params -> scrolls vertically, yellow fill animation, Off Time OFF / ms)
    select_menu(app, state, kEffectRetrorizer);
    saw_scroll_up = saw_scroll_down = false;
    app->frame(state, 16);
    assert(!saw_scroll_up && saw_scroll_down);
    // Verify left-to-right yellow fill at 500/1000 = 160px on Page::Effect!
    assert(display[167 * 320 + 159] == RESONA_RGB(234, 179, 8));
    assert(display[167 * 320 + 160] == RESONA_RGB(16, 22, 30));
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_TURN, 6); // Rate
    app->frame(state, 16);
    assert(saw_scroll_up && saw_scroll_down);
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_TURN, 2, 200);
    assert(logical_values[kRetroWarbleRate] == 17);
    // Scroll to Off Time (row 9): default 0 renders as "OFF", 25 renders as "2.5 s".
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_TURN, 3); // Off Time (row 9)
    saw_retro_off_off = saw_retro_off_ms = false;
    app->frame(state, 16);
    assert(saw_retro_off_off);
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_TURN, 25, 250);
    assert(logical_values[kRetroOffTime] == 25);
    app->frame(state, 16);
    assert(saw_retro_off_ms);

    // Glitch Repeater: Clock=BPM has 9 visible rows, Clock=ms has 8 visible rows
    select_menu(app, state, kEffectGlitch);
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_TURN, 1); // Clock
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_TURN, 1, 300); // ms
    assert(logical_values[kGlitchClock] == 1);
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_TURN, 1); // Length
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_TURN, 5, 400);
    assert(logical_values[kGlitchLengthMs] == 130);

    // Tape Stop: left-to-right purple fill on Page::Effect at 500/1000 = 160px, plus Tempo Sync
    select_menu(app, state, kEffectTapeStop);
    app->frame(state, 16);
    assert(display[167 * 320 + 159] == RESONA_RGB(168, 85, 247));
    assert(display[167 * 320 + 160] == RESONA_RGB(16, 22, 30));

    select_midi(app, state, kEffectTapeStop);
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_TURN, 1); // Tempo Sync
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_TURN, 1); // ON
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_CLICK); // Back to MidiMenu
    app->frame(state, 16);
    assert(std::strcmp(title_text, "MIDI SETTINGS") == 0);
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_CLICK); // Back to Menu
    app->frame(state, 16);
    assert(std::strcmp(title_text, "GLOBAL MENU") == 0);
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_CLICK); // Close Menu
    const uint8_t tick[] = {0xf8};
    for (uint32_t i = 0; i <= 24; ++i) midi(app, state, tick, 1, i * 25); // 100 BPM
    app->frame(state, 1);
    assert(logical_values[kTapeStopMs] == 540);  // 450 * 120 / 100
    assert(logical_values[kTapeStartMs] == 240); // 200 * 120 / 100
    app->frame(state, 750);
    assert(logical_values[kTapeStopMs] == 450);
    assert(logical_values[kTapeStartMs] == 200);
}

void test_multi_fx_mode(const resona_app *app, void *state, resona_platform *platform)
{
    platform->app_store_read = read_store;
    platform->app_store_write = write_store;
    stored_bytes = 0;
    store_writes = 0;

    // Default: MultiFxMode OFF -> starts on Effect screen; E1 click on Effect is a no-op.
    shows_chain = false;
    assert(app->init(state, platform) == RESONA_OK);
    app->frame(state, 1);
    app->frame(state, 1);
    assert(!shows_chain);
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_CLICK);
    app->frame(state, 16);
    assert(!shows_chain);

    // Enable MultiFxMode in Global Menu (row = kEffectCount + 1 = 8) via E1 click.
    select_menu(app, state, kEffectCount + 1);
    // Back out of menu -> enters Page::Chain.
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_CLICK);
    shows_chain = false;
    app->frame(state, 16);
    assert(shows_chain);

    // Chain starts focused on Effect 0 (Feedbacker = rightmost col 6).
    // Turning E1 left (-1) moves to col 5 = Effect 1 (Pitch Bend).
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_TURN, -1);
    // E2 click toggles Pitch Bend ON directly from Chain screen.
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_CLICK);
    assert(performance_value == (1 << kEffectPitch));
    assert(led.brightness > 0 && led.red == 235 && led.green == 65 && led.blue == 64);

    // Verify Tape Stop vertical label is "TSTOP" (no hyphen).
    assert(std::strcmp(kChainVerticalLabels[kEffectTapeStop], "TSTOP") == 0);

    // Verify right-to-left Pitch Bend, Retrorizer & Tape Stop columns bottom-to-top fill (500 -> ~half height):
    // col 5 (Pitch Bend, x = 228), col 1 (Retrorizer, x = 48), col 0 (Tape Stop, x = 3), fill_y = 82.
    app->frame(state, 16);
    assert(display[28 * 320 + 235] == RESONA_RGB(26, 35, 47));
    assert(display[130 * 320 + 235] == RESONA_RGB(235, 65, 64));
    assert(display[28 * 320 + 55] == RESONA_RGB(26, 35, 47));
    assert(display[130 * 320 + 55] == RESONA_RGB(234, 179, 8));
    assert(display[28 * 320 + 10] == RESONA_RGB(26, 35, 47));
    assert(display[130 * 320 + 10] == RESONA_RGB(168, 85, 247));

    // Move all the way left (-10 -> clamped to col 0 = Tape Stop) and toggle ON via footswitch.
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_TURN, -10);
    resona_app_event fs{};
    fs.kind = RESONA_APP_EV_KEY;
    fs.u.key.key = 2;
    fs.u.key.down = 1;
    app->event(state, &fs);
    fs.u.key.down = 0;
    app->event(state, &fs);
    assert(performance_value == ((1 << kEffectPitch) | (1 << kEffectTapeStop)));
    assert(led.red == 168 && led.green == 85 && led.blue == 247); // Tape Stop Purple

    // E1 click on Chain enters Tape Stop Effect screen; E1 click on Effect returns to Chain.
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_CLICK);
    shows_chain = false;
    app->frame(state, 16);
    assert(!shows_chain);
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_CLICK);
    shows_chain = false;
    app->frame(state, 16);
    assert(shows_chain);

    // Wait for debounced save and verify MultiFxMode persists across restart (starts on Chain).
    app->frame(state, 700);
    assert(store_writes > 0);
    shows_chain = false;
    assert(app->init(state, platform) == RESONA_OK);
    app->frame(state, 1);
    app->frame(state, 1);
    assert(shows_chain);

    // Also verify v0.5.0-v0.5.2 (v2) store migrates cleanly with multi_fx_mode = 0 when truncated.
    struct LegacyMidiV2 { int8_t switch_cc; uint8_t sync; int8_t cc[10]; };
    struct LegacySettingsV2 { uint32_t version; int32_t a4_tenths; LegacyMidiV2 midi[kEffectCount]; } v2{};
    v2.version = 0x4d465802u;
    v2.a4_tenths = 4400;
    for (int i = 0; i < kEffectCount; ++i) {
        v2.midi[i].switch_cc = int8_t(80 + i);
        for (auto &c : v2.midi[i].cc) c = -1;
    }
    v2.midi[kEffectRetrorizer].cc[9] = 55; // v2 Retrorizer Level -> v3 slot 10
    std::memcpy(storage, &v2, sizeof(v2));
    stored_bytes = sizeof(v2);
    shows_chain = false;
    assert(app->init(state, platform) == RESONA_OK);
    app->frame(state, 1);
    app->frame(state, 1);
    assert(!shows_chain);
    cc(app, state, 55, 127);
    assert(logical_values[kRetroLevel] == 120);

    // Key-lock dims normal parameter text while keeping the LOCKED badge crisp.
    assert(app->init(state, platform) == RESONA_OK);
    app->frame(state, 1);
    app->frame(state, 1);
    const uint16_t unlocked_row_color = last_row_color;
    assert(unlocked_row_color == RESONA_RGB(244, 246, 240));
    saw_locked_badge = false;
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_LONG); // Lock ON
    app->frame(state, 16);
    assert(saw_locked_badge && last_locked_color == RESONA_RGB(16, 22, 30));
    assert(display[12 * 320 + 203] == RESONA_RGB(244, 246, 240)); // Bright white LOCKED pill
    assert(last_row_color != unlocked_row_color);
    assert(((last_row_color >> 11) & 0x1F) < ((unlocked_row_color >> 11) & 0x1F));
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_LONG); // Lock OFF
    app->frame(state, 16);
    assert(last_row_color == unlocked_row_color);

    // Input peak warning banner works even when all effects are OFF (bypassed) via periodic poll.
    saw_input_peak_text = false;
    input_peak_fixture = true;
    app->frame(state, 60); // Triggers 50ms poll -> detects peak -> draws red banner
    assert(saw_input_peak_text);
    assert(display[156 * 320 + 4] == RESONA_RGB(220, 48, 48));
    // Once peak clears and 900ms hold expires, normal footer returns.
    input_peak_fixture = false;
    saw_input_peak_text = false;
    app->frame(state, 950);
    assert(!saw_input_peak_text);
    assert(display[156 * 320 + 4] == RESONA_RGB(16, 22, 30));

    // Parameter & last_mode auto-save (650ms debounce) + restore on reboot with all effects OFF.
    stored_bytes = 0;
    store_writes = 0;
    assert(app->init(state, platform) == RESONA_OK);
    app->frame(state, 1);
    app->frame(state, 1);
    select_menu(app, state, kEffectPitch);
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_TURN, -5, 100); // Shift 12 -> 7
    assert(logical_values[kPitchShift] == 7);
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_CLICK, 0, 100); // Turn Pitch ON before reboot
    assert(performance_value == (1 << kEffectPitch));
    app->frame(state, 700); // Debounce fires -> writes v4 store
    assert(store_writes > 0);

    // Reboot: restored last_mode (Pitch) & edited Shift (7) sent to DSP, but all effects boot OFF!
    std::memset(logical_values, 0, sizeof(logical_values));
    assert(app->init(state, platform) == RESONA_OK);
    app->frame(state, 1);
    app->frame(state, 1);
    assert(performance_value == 0);
    assert(logical_values[kPitchShift] == 7);
    // Turning E2 on first row edits kPitchShift (confirming last_mode == kEffectPitch).
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_TURN, 1, 200);
    assert(logical_values[kPitchShift] == 8);

    // Verify v3 (0x4d465803u) -> v4 migration preserves MIDI, A4, and MultiFxMode.
    struct LegacyMidiV3 { int8_t switch_cc; uint8_t sync; int8_t cc[11]; };
    struct LegacySettingsV3 { uint32_t version; int32_t a4_tenths; LegacyMidiV3 midi[kEffectCount]; uint8_t multi_fx_mode; } v3{};
    v3.version = 0x4d465803u;
    v3.a4_tenths = 4420;
    for (int i = 0; i < kEffectCount; ++i) {
        v3.midi[i].switch_cc = int8_t(90 + i);
        for (auto &c : v3.midi[i].cc) c = -1;
    }
    v3.midi[kEffectGlitch].cc[10] = 66; // Glitch Level CC
    v3.multi_fx_mode = 1;
    std::memcpy(storage, &v3, sizeof(v3));
    stored_bytes = sizeof(v3);
    shows_chain = false;
    assert(app->init(state, platform) == RESONA_OK);
    app->frame(state, 1);
    app->frame(state, 1);
    assert(shows_chain); // MultiFxMode preserved!
    assert(logical_values[kPitchShift] == 12); // Defaults restored for params
    cc(app, state, 66, 127);
    assert(logical_values[kGlitchLevel] == 120); // MIDI CC preserved!
    select_menu(app, state, kEffectCount); // Tuner
    assert(performance_value == tuner_code(4420)); // A4 preserved!

    // Verify v4 (0x4d465804u) -> v5 migration multiplies all 7 Level params by 10.
    struct LegacySettingsV4 {
        uint32_t version;
        int32_t a4_tenths;
        LegacyMidiV3 midi[kEffectCount];
        uint8_t multi_fx_mode;
        uint8_t last_mode;
        int16_t params[kParamCount];
    } v4{};
    v4.version = 0x4d465804u;
    v4.a4_tenths = 4400;
    for (int i = 0; i < kEffectCount; ++i) {
        v4.midi[i].switch_cc = int8_t(80 + i);
        for (auto &c : v4.midi[i].cc) c = -1;
    }
    for (uint32_t i = 0; i < kParamCount; ++i) v4.params[i] = int16_t(kParameters[i].initial);
    v4.params[kPitchLevel] = -3; // v4 -3 dB -> v5 -30 (-3.0 dB)
    v4.params[kFbLevel] = 6;     // v4 +6 dB -> v5 +60 (+6.0 dB)
    v4.last_mode = kEffectPitch;
    std::memcpy(storage, &v4, sizeof(v4));
    stored_bytes = sizeof(v4);
    assert(app->init(state, platform) == RESONA_OK);
    app->frame(state, 1);
    app->frame(state, 1);
    assert(logical_values[kPitchLevel] == -30);
    assert(logical_values[kFbLevel] == 60);

    // Verify Global Menu -> Reset Defaults (row 10): Cancel keeps settings, Reset restores & saves.
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_CLICK); // Turn Pitch ON
    assert(performance_value == (1 << kEffectPitch));
    select_menu(app, state, kEffectCount + 3); // Opens Page::ConfirmReset (cursor = 0 Cancel)
    app->frame(state, 16);
    assert(std::strcmp(title_text, "RESET DEFAULTS") == 0);
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_CLICK); // Click Cancel
    assert(logical_values[kPitchLevel] == -30); // Still unchanged!
    // Open ConfirmReset again, select Reset (row 1), click to confirm.
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_CLICK); // Still on Reset Defaults in Menu
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_TURN, 1); // Select Reset
    store_writes = 0;
    saw_defaults_restored = false;
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_CLICK, 0, 500);
    app->frame(state, 16);
    assert(store_writes > 0);
    assert(saw_defaults_restored);
    assert(performance_value == 0);
    assert(logical_values[kPitchLevel] == 0);
    assert(logical_values[kFbLevel] == 0);

    // Verify CC 87 toggles Tuner ON (>= 64) and OFF (< 64) restoring active effects & LED.
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_CLICK); // Close menu
    cc(app, state, 81, 127); // Pitch ON (default CC 81)
    assert(performance_value == (1 << kEffectPitch) && led.red == 235);
    cc(app, state, 87, 127); // Tuner ON via MIDI CC 87
    assert(performance_value == tuner_code(kA4DefaultTenths) && led.brightness == 0);
    cc(app, state, 87, 0); // Tuner OFF via MIDI CC 87 -> restores Pitch & LED
    assert(performance_value == (1 << kEffectPitch) && led.red == 235);
    cc(app, state, 81, 0);

    // Edit Tuner CC via MIDI Settings submenu (row 7), save, and reload.
    select_midi(app, state, kEffectCount); // Row 7 = Tuner
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_TURN, 3, 600); // 87 -> 90
    app->frame(state, 700); // Save debounced
    assert(app->init(state, platform) == RESONA_OK);
    app->frame(state, 1);
    app->frame(state, 1);
    cc(app, state, 87, 127); // Old CC 87 ignored
    assert(performance_value == 0);
    cc(app, state, 90, 127); // New CC 90 enters Tuner
    assert(performance_value == tuner_code(kA4DefaultTenths));
    cc(app, state, 90, 0);
    assert(performance_value == 0);

    // Verify v5 (0x4d465805u) -> v6 migration preserves settings and defaults tuner_cc = 87.
    v4.version = 0x4d465805u;
    v4.params[kPitchLevel] = -25; // Already tenths in v5 (-2.5 dB)
    std::memcpy(storage, &v4, sizeof(v4));
    stored_bytes = sizeof(v4);
    assert(app->init(state, platform) == RESONA_OK);
    app->frame(state, 1);
    app->frame(state, 1);
    assert(logical_values[kPitchLevel] == -25);
    cc(app, state, 87, 127); // Default tuner_cc = 87 works after v5->v6 migration
    assert(performance_value == tuner_code(4400));
    cc(app, state, 87, 0);
    assert(performance_value == 0);

    platform->app_store_read = nullptr;
    platform->app_store_write = nullptr;
}
} // namespace

int main()
{
    resona_platform p{};
    p.version = RESONA_PLATFORM_VERSION;
    p.size = sizeof(p);
    p.entry_count = entries;
    p.entry_info = entry_info;
    p.program_edit = edit_chain;
    p.program_job = job;
    p.program_chain = chain;
    p.program_effect_param_set = set_param;
    p.program_effect_screen_draw = draw_effect;
    p.program_enable = enable;
    p.program_effect_enable = enable_effect;
    p.input_config = config;
    p.rgb_set = rgb;
    p.screen_begin = no_screen;

    const auto *app = resona_app_get();
    alignas(16) unsigned char state[8192]{};
    assert(app->state_size <= sizeof(state));
    assert(app->init(state, &p) == RESONA_OK);
    app->frame(state, 1);
    app->frame(state, 1);
    assert(submitted && loaded && performance_value == 0);
    assert(enc1_flags & RESONA_INPUT_DOUBLE);

    // Verify all 51 logical parameters initialized via Slot/Value atomic packets.
    for (uint32_t i = 0; i < kParamCount; ++i) {
        assert(logical_values[i] == kParameters[i].initial);
    }

    // Default switch CCs for all 7 effects in sequential order 80..86 work independently.
    const uint8_t switch_ccs[kEffectCount] = {80, 81, 82, 83, 84, 85, 86};
    int expected_mask = 0;
    for (int i = 0; i < kEffectCount; ++i) {
        cc(app, state, switch_ccs[i], 64);
        expected_mask |= (1 << i);
        assert(performance_value == expected_mask);
    }
    // Current screen is Feedbacker (0, Amber) and it is active -> Amber LED.
    assert(led.brightness > 0 && led.red == 255 && led.green == 146 && led.blue == 43);
    // Turn off Feedbacker -> LED falls back to first active effect: Pitch Bend (Red).
    cc(app, state, 80, 0);
    expected_mask &= ~(1 << kEffectFeedbacker);
    assert(performance_value == expected_mask);
    assert(led.brightness > 0 && led.red == 235 && led.green == 65 && led.blue == 64);
    for (int i = 0; i < kEffectCount; ++i) cc(app, state, switch_ccs[i], 0);
    assert(performance_value == 0 && led.brightness == 0);

    // Pitch Bend screen & key lock behavior
    select_menu(app, state, kEffectPitch);
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_TURN, 1);
    assert(logical_values[kPitchShift] == 13);
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_LONG);
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_TURN, 5);
    assert(logical_values[kPitchShift] == 13);
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_DOUBLE);
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_CLICK);
    assert(performance_value == (1 << kEffectPitch)); // Key lock leaves performance switching available.
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_CLICK);
    assert(performance_value == 0);
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_LONG);

    // Switch screens while retaining active state + Tuner mute/restore
    cc(app, state, 81, 127);
    select_menu(app, state, kEffectSlicer);
    assert(performance_value == (1 << kEffectPitch));
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_CLICK);
    assert(performance_value == ((1 << kEffectPitch) | (1 << kEffectSlicer)) && led.blue == 242);
    select_menu(app, state, kEffectCount); // Tuner
    assert(performance_value == tuner_code(kA4DefaultTenths) && led.brightness == 0);
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_CLICK);
    assert(performance_value == ((1 << kEffectPitch) | (1 << kEffectSlicer)) && led.blue == 242);
    cc(app, state, 81, 0);
    cc(app, state, 84, 0);
    assert(performance_value == 0);

    // Pitch MIDI settings + Tempo Sync while viewing Slicer
    select_midi(app, state, kEffectPitch);
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_TURN, 11); // Pitch switch CC 81 -> 92
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_TURN, 1);
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_TURN, 1); // Sync on
    gesture(app, state, RESONA_INPUT_SELECTOR, RESONA_EVENT_TURN, 1);
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_TURN, 24); // Shift CC 23
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_CLICK); // Back to MidiMenu
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_CLICK); // Back to Menu
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_CLICK); // Close menu (back to Slicer)
    cc(app, state, 81, 127);
    assert(performance_value == 0);
    cc(app, state, 92, 64);
    assert(performance_value == (1 << kEffectPitch));
    cc(app, state, 92, 63);
    assert(performance_value == 0);
    cc(app, state, 23, 0);
    assert(logical_values[kPitchShift] == -24);
    cc(app, state, 23, 127);
    assert(logical_values[kPitchShift] == 24);

    const uint8_t tick[] = {0xf8};
    for (uint32_t i = 0; i <= 24; ++i) midi(app, state, tick, 1, i * 25); // 100 BPM
    app->frame(state, 1);
    assert(logical_values[kPitchRiseMs] == 240 && logical_values[kPitchReturnMs] == 240);
    app->frame(state, 750);
    assert(logical_values[kPitchRiseMs] == 200 && logical_values[kPitchReturnMs] == 200);

    // Sharing a switch CC across effects controls both simultaneously.
    select_midi(app, state, kEffectPitch);
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_TURN, -8); // 92 -> 84 (same as Slicer)
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_CLICK); // Back to MidiMenu
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_CLICK); // Back to Menu
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_CLICK); // Close Menu
    cc(app, state, 84, 127);
    assert(performance_value == ((1 << kEffectPitch) | (1 << kEffectSlicer)));
    cc(app, state, 84, 63);
    assert(performance_value == 0);

    // Exercise telemetry handoff, Pitch/Slicer displays, scrolling, and v1->v2 migration.
    p.screen_begin = screen;
    p.screen_present = present;
    p.format = format;
    ui.width = 320;
    ui.height = 172;
    ui.rect = fill;
    ui.text = draw_text;
    meter_fixture = true;

    select_menu(app, state, kEffectPitch);
    app->frame(state, 16);
    assert(shows_bend);
    assert(display[167 * 320 + 159] == RESONA_RGB(235, 65, 64));
    assert(display[167 * 320 + 160] == RESONA_RGB(16, 22, 30));

    select_menu(app, state, kEffectSlicer);
    app->frame(state, 16);
    assert(display[115 * 320 + 9] == RESONA_RGB(55, 145, 242));
    assert(display[135 * 320 + 9 + 3 * 19] == RESONA_RGB(244, 246, 240));

    test_scrolling_and_new_effects(app, state, &p);
    test_multi_fx_mode(app, state, &p);
    test_v1_migration_and_tuner(app, state, &p);
    p.screen_begin = no_screen;

    test_encoder_acceleration(app, state, &p);

    // Missing pack error path
    missing = true;
    loaded = submitted = false;
    assert(app->init(state, &p) == RESONA_OK);
    app->frame(state, 1);
    assert(!submitted);
    gesture(app, state, RESONA_INPUT_CUSTOMIZE, RESONA_EVENT_CLICK);
    missing = false;

    std::printf("app-test passed (state_size=%zu bytes)\n", size_t(app->state_size));
    return 0;
}
