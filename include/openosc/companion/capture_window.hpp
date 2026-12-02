#pragma once
#include <cstdint>

namespace openosc::companion {
// Reserve time between captures. Even a stuck transfer must give the ADC its next turn.
class CaptureWindow {
public:
    bool defer(uint32_t now, bool work, bool streaming) {
        if (open_) {
            if (!released_ && work && uint32_t(now - availableAt_) < WindowMs) return true;
            open_ = false;
            return false; // The first call after the window always gives the ADC a turn.
        }
        if (!work || (granted_ && uint32_t(now - started_) < (streaming ? StreamIntervalMs : IdleIntervalMs))) return false;
        started_ = availableAt_ = now;
        granted_ = open_ = true;
        released_ = serviced_ = false;
        return true;
    }
    // USB and other main-loop work can precede the first wire poll. Give that poll its own budget
    // once per reservation. Subsequent transactions share it.
    void service(uint32_t now) {
        if (open_ && !released_ && !serviced_) { availableAt_ = now; serviced_ = true; }
    }
    void release() { released_ = true; }
private:
    // Several short exchanges can share a window before the next capture.
    static constexpr uint32_t WindowMs = 12, StreamIntervalMs = 24, IdleIntervalMs = 120;
    uint32_t started_ = 0, availableAt_ = 0;
    bool open_ = false, granted_ = false, serviced_ = false, released_ = false;
};
}
