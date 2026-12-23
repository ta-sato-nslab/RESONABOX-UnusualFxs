#pragma once

namespace momentary_fx {
constexpr bool slice_step_on(int pattern, unsigned step) {
    constexpr unsigned rhythms[] = {0xffffu, 0xffffu, 0xffffu,
                                     0x9249u, 0xc8c8u, 0x82d2u};
    return pattern >= 0 && pattern < 6 && step < 16 &&
           (rhythms[pattern] & (1u << (15u - step))) != 0;
}
}
