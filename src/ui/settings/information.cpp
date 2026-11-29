#include "openosc/ui/settings/view.hpp"
#include "openosc/i18n/text.hpp"
#include "openosc/board/current.hpp"
#include <cstdio>

#ifndef OPENOSC_VERSION
#define OPENOSC_VERSION "development"
#endif
namespace openosc::ui {
void SettingsView::information(const SettingsMenu &menu, const DeviceInfo &info) {
    breadcrumb(menu);
    if (menu.page() == SettingsPage::About) {
        text("OpenOSC " OPENOSC_VERSION, 12, 54, 280, 14);
        text(board::Current::AboutText, 12, 82, 280, 14);
        text("LVGL 9.6.0", 12, 110);
        return;
    }
    char value[96];
    i18n::format<TextId::StorageNor>(value, sizeof value, i18n::Integer(long(info.capacity / 1048576)));
    text(value, 12, 54, 280, 14);
    std::snprintf(value, sizeof value, "JEDEC: %06lX", static_cast<unsigned long>(info.jedec));
    text(value, 12, 80);
    text(tr(info.storageReady ? TextId::StorageFatMounted : TextId::StorageFatUnavailable), 12, 104);
    if (info.storageReady) {
        i18n::format<TextId::StorageFree>(value, sizeof value, i18n::Integer(long(info.freeBytes / 1024)));
        text(value, 12, 128); // Within the menu above the cards.
    }
}
} // namespace openosc::ui
