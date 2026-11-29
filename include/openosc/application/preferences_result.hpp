#pragma once
#include "openosc/i18n/text.hpp"
#include <cstdio>

namespace openosc {
struct PreferencesResult {
    bool mode = true, scope = true, generator = true, meter = true;
    bool meterRequested = false;
    bool ok() const { return mode && scope && generator && meter; }
    void text(char *output, size_t capacity) const {
        const auto state = [](bool ok) { return tr(ok ? TextId::ResultOk : TextId::ResultFail); };
        i18n::format<TextId::PreferencesApplied>(output, capacity, state(mode), state(scope), state(generator),
            meterRequested ? meter ? tr(TextId::ResultPending) : state(false) : tr(TextId::ResultNotApplicable));
    }
};
}
