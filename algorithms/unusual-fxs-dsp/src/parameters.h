#pragma once

#include <stdint.h>

namespace momentary_fx {

constexpr char kPackId[] = "org.nslab.unusual-fxs.fx.dsp";
constexpr char kPackName[] = "UnusualFxs DSP";
constexpr char kVersion[] = "0.5.3";

constexpr int kA4MinTenths = 4250;
constexpr int kA4MaxTenths = 4550;
constexpr int kA4DefaultTenths = 4400;

// 7 effects in fixed signal-chain order.
enum EffectId : int {
    kEffectFeedbacker = 0,
    kEffectPitch = 1,
    kEffectFreqShifter = 2,
    kEffectGlitch = 3,
    kEffectSlicer = 4,
    kEffectRetrorizer = 5,
    kEffectTapeStop = 6,
    kEffectCount = 7
};

constexpr int kFirstTunerCode = 1 << kEffectCount; // 128

// Wire 0 (kWirePerformance):
//   0..127  : 7-bit ON/OFF bitmask (bit i = EffectId i)
//   128..428: Tuner mode with A4 reference in tenths (4250..4550)
constexpr int tuner_code(int reference_tenths) {
    return kFirstTunerCode + reference_tenths - kA4MinTenths;
}
constexpr int tuner_reference(int performance) {
    return kA4MinTenths + performance - kFirstTunerCode;
}
constexpr bool is_tuner_code(int performance) {
    return performance >= kFirstTunerCode;
}

// Wire parameters exposed to resona_module (<= RESONA_PARAMETER_INBOX_CAPACITY = 12).
enum WireParam : uint32_t {
    kWirePerformance = 0,
    kWireParamSlot = 1,
    kWireParamValue = 2,
    kWireParamCommit = 3,
    kWireParamCount = 4
};

// Optional single-write atomic packet encoding for kWireParamCommit.
// Fits exact 24-bit float mantissa:
//   bit 20..21: parity tag (1 or 2, so value >= kParamPacketBase = 1048576)
//   bit 14..19: slot (0..63)
//   bit  0..13: value + kParamPacketValueOffset (-2048..14335)
constexpr uint32_t kParamPacketBase = 1u << 20;
constexpr int kParamPacketValueOffset = 2048;

constexpr float encode_param_packet(uint32_t slot, int value, uint32_t parity) {
    const uint32_t tag = (parity & 1u) ? (2u << 20) : (1u << 20);
    const uint32_t s = (slot & 0x3Fu) << 14;
    const uint32_t v = static_cast<uint32_t>(value + kParamPacketValueOffset) & 0x3FFFu;
    return static_cast<float>(tag | s | v);
}

// Logical parameter IDs (51 parameters across 7 effects).
enum Parameter : uint32_t {
    // 1) Feedbacker (8)
    kFbFeedback = 0,
    kFbTone,
    kFbLowCut,
    kFbDrive,
    kFbRiseMs,
    kFbReturnMs,
    kFbMix,
    kFbLevel,

    // 2) Pitch Bend (6)
    kPitchShift,
    kPitchRiseMs,
    kPitchReturnMs,
    kPitchMix,
    kPitchCurve,
    kPitchLevel,

    // 3) Frequency Shifter (6)
    kFreqShiftHz,
    kFreqRiseMs,
    kFreqReturnMs,
    kFreqFeedback,
    kFreqMix,
    kFreqLevel,

    // 4) Glitch Repeater (11)
    kGlitchMode,
    kGlitchClock,
    kGlitchBpm,
    kGlitchDiv,
    kGlitchLengthMs,
    kGlitchSpeed,
    kGlitchJitter,
    kGlitchDecay,
    kGlitchDry,
    kGlitchWet,
    kGlitchLevel,

    // 5) Slicer (5)
    kSlicerPattern,
    kSlicerClock,
    kSlicerBpm,
    kSlicerStepMs,
    kSlicerLevel,

    // 6) Retrorizer (11)
    kRetroBand,
    kRetroLowCut,
    kRetroHighCut,
    kRetroDrive,
    kRetroCrush,
    kRetroWarbleDepth,
    kRetroWarbleRate,
    kRetroDropout,
    kRetroMix,
    kRetroOffTime,
    kRetroLevel,

    // 7) Tape Stop (6)
    kTapeMode,
    kTapeStopMs,
    kTapeStartMs,
    kTapeCurve,
    kTapeMix,
    kTapeLevel,

    kParamCount
};

// Backwards-friendly alias
constexpr uint32_t kParameterCount = kParamCount;

struct ParameterSpec {
    const char *name;
    int min;
    int max;
    int initial;
    const char *unit;
};

constexpr ParameterSpec kParameters[] = {
    // Feedbacker
    {"Feedback",    0,   100,   80, "%"},
    {"Tone",        0,   100,   55, "%"},
    {"Low Cut",    80,   600,  160, "Hz"},
    {"Drive",       0,   100,   50, "%"},
    {"Rise",        1,   100,   30, "s"},
    {"Return",     50,  2000,   50, "ms"},
    {"Mix",         0,   100,  100, "%"},
    {"Level",     -24,    12,    0, "dB"},

    // Pitch Bend
    {"Shift",     -24,    24,   12, "st"},
    {"Rise",       10,  2000,  200, "ms"},
    {"Return",     10,  2000,  200, "ms"},
    {"Mix",         0,   100,  100, "%"},
    {"Curve",    -100,   100,    0, "%"},
    {"Level",     -24,    12,    0, "dB"},

    // Frequency Shifter
    {"Shift",   -1000,  1000,  120, "Hz"},
    {"Rise",       10,  2000,  150, "ms"},
    {"Return",     10,  2000,  150, "ms"},
    {"Feedback",    0,    95,   20, "%"},
    {"Mix",         0,   100,  100, "%"},
    {"Level",     -24,    12,    0, "dB"},

    // Glitch Repeater
    {"Mode",        0,     3,    0, ""},
    {"Clock",       0,     1,    0, ""},
    {"BPM",        40,   300,  120, "BPM"},
    {"Div",         0,     4,    2, ""},
    {"Length",     10,   500,  125, "ms"},
    {"Speed",     -12,    12,    0, "st"},
    {"Jitter",      0,   100,    0, "%"},
    {"Decay",       0,   100,  100, "%"},
    {"Dry",         0,   100,    0, "%"},
    {"Wet",         0,   100,  100, "%"},
    {"Level",     -24,    12,    0, "dB"},

    // Slicer
    {"Pattern",     0,     5,    1, ""},
    {"Clock",       0,     1,    0, ""},
    {"BPM",        40,   300,  120, "BPM"},
    {"Time",       10,  2000,  500, "ms"},
    {"Level",     -24,    12,    0, "dB"},

    // Retrorizer
    {"Band",        0,     3,    1, ""},
    {"Low Cut",    60,  1200,  300, "Hz"},
    {"High Cut",  800, 12000, 3200, "Hz"},
    {"Drive",       0,   100,   25, "%"},
    {"Crush",       0,   100,    0, "%"},
    {"Warble",      0,   100,    0, "%"},
    {"Rate",        2,    80,   15, "Hz"},
    {"Dropout",     0,   100,    0, "%"},
    {"Mix",         0,   100,  100, "%"},
    {"Off Time",    0,   200,    0, "s"},
    {"Level",     -24,    12,    0, "dB"},

    // Tape Stop
    {"Mode",        0,     3,    0, ""},
    {"Stop Time",  50,  2000,  450, "ms"},
    {"Start Time",  0,  2000,  200, "ms"},
    {"Curve",    -100,   100,    0, "%"},
    {"Mix",         0,   100,  100, "%"},
    {"Level",     -24,    12,    0, "dB"},
};

static_assert(sizeof(kParameters) / sizeof(kParameters[0]) == kParamCount);

// Accent colors (RGB888 + RGB565 helper) shared by app/view.
struct RgbColor {
    uint8_t r;
    uint8_t g;
    uint8_t b;
};

constexpr uint16_t rgb565(RgbColor c) {
    return static_cast<uint16_t>(
        ((static_cast<uint16_t>(c.r) & 0xF8u) << 8) |
        ((static_cast<uint16_t>(c.g) & 0xFCu) << 3) |
        ((static_cast<uint16_t>(c.b) & 0xF8u) >> 3));
}

constexpr RgbColor kTunerColor = {244, 246, 240};

struct EffectMeta {
    EffectId id;
    const char *name;
    const char *short_name;
    RgbColor color;
    uint16_t first_param;
    uint16_t param_count;
};

constexpr EffectMeta kEffects[kEffectCount] = {
    {kEffectFeedbacker,  "Feedbacker",      "FDBK", {255, 146,  43}, kFbFeedback,    8},
    {kEffectPitch,       "Pitch Bend",      "PTCH", {235,  65,  64}, kPitchShift,    6},
    {kEffectFreqShifter, "Freq Shifter",    "FREQ", { 34, 211, 238}, kFreqShiftHz,   6},
    {kEffectGlitch,      "Glitch Repeater", "GLCH", { 46, 204, 113}, kGlitchMode,   11},
    {kEffectSlicer,      "Slicer",          "SLIC", { 55, 145, 242}, kSlicerPattern, 5},
    {kEffectRetrorizer,  "Retrorizer",      "RTRO", {234, 179,   8}, kRetroBand,    11},
    {kEffectTapeStop,    "Tape Stop",       "TAPE", {168,  85, 247}, kTapeMode,      6},
};

// Enum label tables for discrete parameters.
constexpr const char *kClockNames[] = {"BPM", "ms"};
constexpr const char *kGlitchModeNames[] = {"Repeat", "Reverse", "Freeze", "Scatter"};
constexpr const char *kGlitchDivNames[] = {"1/4", "1/8", "1/16", "1/32", "1/64"};
constexpr const char *kPatternNames[] = {
    "1/32", "1/16", "1/8", "Syncopation", "Gallop", "Break"
};
constexpr const char *kRetroBandNames[] = {"Wide", "Radio", "Phone", "Lo-Fi"};
constexpr const char *kTapeModeNames[] = {"Stop", "Stop/Start", "Bounce", "Half"};

} // namespace momentary_fx
