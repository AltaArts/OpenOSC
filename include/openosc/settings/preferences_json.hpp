#pragma once
#include "openosc/settings/preferences.hpp"
#include <cstddef>

namespace openosc {
class PreferencesJson {
public:
    // Compact formatting fits the file with all custom appearances, decoders and Scope
    // shortcuts. Use it when pretty formatting exceeds this limit. Storage uses the shared JSON text lease
    // (JsonWorkspace::TextCapacity, 10241 bytes; preferences_file.cpp asserts it fits).
    static constexpr size_t MaxBytes = 4480;
    // Budget the shared ArduinoJson pool with a fifth of its slots and StringReserve bytes
    // left for strings in the longest valid file (settings_layout). The two parts share the
    // pool, so moving space from strings to slots keeps the STM32 workspace size fixed.
    static constexpr size_t DocumentSlots = 334, StringBytes = 3504, StringReserve = 384;
    static bool parse(const char* input, size_t bytes, Preferences& output);
    static size_t encode(const Preferences& values, char* output, size_t capacity,bool pretty=true);
};
}
