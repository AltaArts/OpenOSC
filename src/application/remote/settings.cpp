#include "openosc/application/scpi_backend.hpp"
#include "openosc/application/controller.hpp"
#include "openosc/settings/setting_paths.hpp"
#include "openosc/platform/board.hpp"
#include "openosc/platform/clocks.hpp"

// SYSTem:SET (GitHub #333): the Settings pages by their settings.json keys. A write is checked by
// SettingPaths and applied through applySettings, as a committed Settings row is.
namespace openosc {
namespace {
int16_t code(SettingPaths::Status status) {
    using S = SettingPaths::Status;
    switch (status) {
    case S::Ok: return 0;
    case S::Unknown: case S::Illegal: return -224;
    case S::Type: return -104;
    case S::Range: return -222;
    default: return -221; // Unavailable on this board, Busy.
    }
}
} // namespace
int16_t InstrumentBackend::settingRead(const char *path, char *out, size_t size) {
    if (size) *out = 0;
    const auto *setting = SettingPaths::find(path);
    return setting ? code(SettingPaths::read(application_.prefs_, *setting, out, size)) : -224;
}
int16_t InstrumentBackend::settingKeys(const char *path, uint32_t start, char *out, size_t size, uint32_t &count, uint32_t &total) {
    return code(SettingPaths::keys(application_.prefs_, path, start, out, size, count, total));
}
int16_t InstrumentBackend::settingWrite(const char *path, const char *value, bool &capture) {
    capture = false;
    auto &a = application_;
    const auto *setting = SettingPaths::find(path);
    if (!setting) return -224;
    // Where the keys are refused too: a Bode sweep's settings, a calibration, AutoSetup, a shutdown or Recovery.
    const auto &d = a.data_;
    if (d.zeroBusy() || d.interleaveMeasurement().active() || a.autoBusy() || a.bodeOwns() || a.shutdown_ != ShutdownAction::None ||
        a.recoveryPending_) return -221;
    const bool runMode = SettingPaths::runMode(*setting);
    if (runMode && a.remote_) return -221; // Remote keeps 200 MHz and the user's profile (SYST:CORE).
    Preferences chosen;
    bool changes = false;
    if (const auto status = SettingPaths::choose(a.prefs_, *setting, value, chosen, changes); status != SettingPaths::Status::Ok) return code(status);
    const auto now = Board::milliseconds();
    // An unconfirmed Settings edit is undone first, never applied with this: the value on what remains.
    if (a.dropEdit(now)) {
        if (const auto status = SettingPaths::choose(a.prefs_, *setting, value, chosen, changes); status != SettingPaths::Status::Ok) return code(status);
    }
    // As CHAN:SCAL: this session's kept record does not hold back the capture the change restarts.
    if (changes && SettingPaths::capture(*setting)) { releaseFrame(); capture = true; }
    a.applySettings(chosen, now, runMode);
    if (a.state_.settingsOpen) a.showSettings();
    // The setter's own refusal (run mode, interleave, record memory, a language without its fonts): the
    // setting in force stays, and says so.
    if (!SettingPaths::same(a.prefs_, chosen, *setting)) return -221;
    if (runMode && ClockControl::activeMode() != chosen.scope.runMode) return -221; // Saved, but not running.
    return 0;
}
} // namespace openosc
