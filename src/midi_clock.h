#pragma once

#include <stdint.h>

namespace momentary_fx {

// MIDI timing clock sends 24 ticks per quarter note. Keep one complete
// quarter-note window to reduce millisecond timestamp quantization error.
class MidiClock {
public:
    void tick(uint32_t port, uint32_t now_ms) {
        if (!count_ || elapsed(now_ms, last_) >= timeout_ms) {
            count_ = 0;
            next_ = 0;
            port_ = port;
        } else {
            if (port != port_ || now_ms == last_) return;
            // A missing stretch of clock invalidates the previous window.
            if (elapsed(now_ms, last_) > 200) {
                count_ = 0;
                next_ = 0;
            }
        }
        times_[next_] = now_ms;
        next_ = (next_ + 1) % capacity;
        if (count_ < capacity) ++count_;
        last_ = now_ms;
    }

    int bpm(uint32_t now_ms) const {
        if (count_ < capacity || elapsed(now_ms, last_) >= timeout_ms) return 0;
        const uint32_t duration = elapsed(last_, times_[next_]);
        if (!duration) return 0;
        // One window is exactly one quarter note.
        const uint32_t rounded = (60000u + duration / 2) / duration;
        return rounded < 40 ? 40 : rounded > 300 ? 300 : static_cast<int>(rounded);
    }

private:
    static constexpr unsigned capacity = 25;
    static constexpr uint32_t timeout_ms = 750;
    static uint32_t elapsed(uint32_t newer, uint32_t older) {
        return newer - older;
    }
    uint32_t times_[capacity]{};
    uint32_t port_ = 0;
    uint32_t last_ = 0;
    unsigned count_ = 0;
    unsigned next_ = 0;
};

} // namespace momentary_fx
