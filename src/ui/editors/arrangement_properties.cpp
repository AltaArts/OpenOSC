#include "openosc/ui/editors/arrangement_properties.hpp"
#include "openosc/i18n/text.hpp"
#include <cstdio>

namespace openosc::ui {
void ArrangementRows::name(unsigned slot, char *output, size_t capacity) {
    i18n::format<TextId::LayoutPosition>(output, capacity, i18n::Integer(long(slot + 1)));
}
void ArrangementRows::blockName(TextId name, char *output, size_t capacity) {
    i18n::copy(output, capacity, name);
}
} // namespace openosc::ui
