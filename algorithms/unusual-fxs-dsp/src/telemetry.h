#pragma once
#include <stdint.h>

namespace momentary_fx {
constexpr uint16_t kTelemetryY = 171;
constexpr uint16_t kTelemetryMagic = 0x4d58;
constexpr uint16_t kTelemetryCheck = 0xa55a;
constexpr uint16_t kTelemetryStepOff = 0xffff;
constexpr uint16_t kTelemetryFlagInputPeak = 0x8000u;
constexpr unsigned kTelemetryWords = 7u; // [0]=magic, [1]=bend_progress, [2]=shift_code, [3]=slice_step, [4]=retro_progress|flags, [5]=tape_progress, [6]=checksum
}
