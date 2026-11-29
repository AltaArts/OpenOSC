// Scope calibration > Interleave offset (ZT703S): the controller's side of the measurement
// (DataAccess::beginInterleaveOffset): its start after the confirmation and its result.
#include "openosc/application/controller.hpp"
#include "openosc/i18n/text.hpp"
#include "openosc/ui/editors/confirmation.hpp"
#include <cstdio>
#include <cstdlib>

namespace openosc {
// MENU on the row: the confirmation (where the offset can be measured now), or the running measurement
// cancelled.
void ApplicationController::interleaveOffsetAction(uint32_t now) {
    if (data_.interleaveMeasurement().active()) { data_.cancelInterleaveOffset(); showSettings(); return; }
    if (!prefs_.scope.interleave) { view_.notify(Tooltip::Unavailable, tr(TextId::MsgTurnInterleaveCh1OnFirstPerformance), now); return; }
    if (data_.interleaveBlockers()) { view_.notify(Tooltip::Unavailable, tr(TextId::MsgNeedsCh1AloneAt1025Ns), now); return; }
    confirmOperation(ui::Confirmation(tr(TextId::MsgGroundCh1),tr(TextId::MsgMeasureInterleaveOffset),tr(TextId::MsgSteadyInputThisClockOnly)),
                     &ApplicationController::beginInterleaveOffset);
}
// After its confirmation: back to Settings on the row (the handler forgotten), where the row shows
// the measurement, MENU on it cancels and the result is told; a refusal returns there too.
void ApplicationController::beginInterleaveOffset(uint32_t now) {
    leaveConfirmation(now);
    switch (data_.beginInterleaveOffset(now)) {
    case DataStatus::Ok: interleaveWatched_ = true; view_.notify(Tooltip::Progress, tr(TextId::MsgMeasuringInterleaveOffset), now); break;
    case DataStatus::Uncalibrated: view_.notify(Tooltip::Critical, tr(TextId::MsgFactoryCalibrationRequired), now); break;
    case DataStatus::InvalidArgument: view_.notify(Tooltip::Unavailable, tr(TextId::MsgNeedsInterleaveActiveAndTriggerAuto), now); break;
    case DataStatus::Unsupported: view_.notify(Tooltip::Unavailable, tr(TextId::MsgNoInterleaveOffsetOnThisModel), now); break;
    default: view_.notify(Tooltip::Unavailable, tr(TextId::MsgFinishHoldCalibrationOrRecordingFirst), now); break;
    }
    if (state_.settingsOpen) showSettings();
}
// Its result once, as it ends (each outcome says what to do; the profile in force changed only when saved).
void ApplicationController::serviceInterleaveOffsetUi(uint32_t now) {
    if (!interleaveWatched_) return;
    const auto &m = data_.interleaveMeasurement();
    if (m.active()) return;
    interleaveWatched_ = false;
    using Result = calibration::InterleaveOffsetMeasurement::Result;
    const auto tenths = [](double value) { return int(value * 10 + (value < 0 ? -0.5 : 0.5)); };
    char text[144], number[16];
    const int offset = tenths(m.offset()), spread = tenths(m.spread());
    switch (m.result()) {
    case Result::Measured:
        std::snprintf(number, sizeof number, "%c%d.%d", offset < 0 ? '-' : '+', std::abs(offset) / 10, std::abs(offset) % 10);
        i18n::format<TextId::InterleaveOffsetSavedAt>(text, sizeof text, number, i18n::Integer(long(m.coreHz() / 1000000UL)));
        break;
    case Result::NotQuiet:
        std::snprintf(number, sizeof number, "%d.%d", spread / 10, spread % 10);
        i18n::format<TextId::InterleaveNotQuiet>(text, sizeof text, number);
        break;
    case Result::Clipped: i18n::copy(text, sizeof text, TextId::InterleaveClipped); break;
    case Result::OutOfRange: i18n::copy(text, sizeof text, TextId::InterleaveOutOfRange); break;
    case Result::Timeout: i18n::copy(text, sizeof text, TextId::InterleaveNoRecords); break;
    case Result::SaveFailed: i18n::copy(text, sizeof text, TextId::InterleaveCannotSave); break;
    case Result::Cancelled: i18n::copy(text, sizeof text, TextId::InterleaveCancelled); break;
    default: i18n::copy(text, sizeof text, TextId::InterleaveInterrupted); break;
    }
    // Saved or cancelled as asked; an input or a run it refused (nothing saved, the previous offset
    // stays); a save that failed or a measurement interrupted.
    const auto result = m.result();
    view_.notify(result == Result::Measured || result == Result::Cancelled ? Tooltip::Done
                 : result == Result::NotQuiet || result == Result::Clipped || result == Result::OutOfRange || result == Result::Timeout
                 ? Tooltip::Advisory : Tooltip::Critical, text, now);
    if (state_.settingsOpen && !settingsMenu_.information()) showSettings();
}
} // namespace openosc
