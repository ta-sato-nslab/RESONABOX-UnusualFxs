#pragma once
#include <stdint.h>

namespace momentary_fx {
constexpr uint16_t kTelemetryY = 171;
constexpr uint16_t kTelemetryMagic = 0x4d58;
constexpr uint16_t kTelemetryCheck = 0xa55a;
constexpr uint16_t kTelemetryStepOff = 0xffff;
constexpr unsigned kTelemetryWords = 6u; // [0]=magic, [1]=bend_progress, [2]=shift_code, [3]=slice_step, [4]=retro_progress, [5]=checksum
}
