#pragma once
#include "openosc/ui/editors/property_list.hpp"
#include "openosc/i18n/utf8.hpp"
#include "openosc/platform/shutdown.hpp"
#include <cstdio>

namespace openosc::ui {
class Confirmation final : public PropertyList {
public:
    Confirmation(const char *title,const char *action,const char *notice=nullptr) : title_(title),action_(action),notice_(notice) {}
    explicit Confirmation(ShutdownAction action) : Confirmation(
        tr(action==ShutdownAction::Recovery ? TextId::ConfirmRecoveryTitle : action==ShutdownAction::Restart ? TextId::ConfirmRestartTitle : TextId::ConfirmPowerOffTitle),
        tr(action==ShutdownAction::Recovery ? TextId::ConfirmRecovery : action==ShutdownAction::Restart ? TextId::ConfirmRestart : TextId::ConfirmPowerOff)) {}
    const char *title() const override { return title_; }
    const char *notice() const override { return notice_; }
    unsigned count() const override { return 2; }
    PropertyKind kind(unsigned) const override { return PropertyKind::Action; }
    void name(unsigned row, char *output, size_t capacity) const override {
        utf8::copy(output, capacity, row == 0 ? tr(TextId::Cancel) : action_);
    }
private:
    const char *title_,*action_,*notice_;
};
} // namespace openosc::ui
