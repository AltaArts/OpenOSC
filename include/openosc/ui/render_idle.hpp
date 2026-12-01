#pragma once
#include <cstdint>

namespace openosc {
// Service I/O while LVGL waits on an asynchronous transfer and between long draw tasks.
// The callback must not touch LVGL or anything a draw task reads.
// It runs at most once per millisecond and never reenters itself.
class RenderIdle {
public:
    using Callback = void (*)(void *context, uint32_t now);
    static void install(Callback callback, void *context);
    static void remove(void *context);
    static void run(uint32_t now);
};
} // namespace openosc
