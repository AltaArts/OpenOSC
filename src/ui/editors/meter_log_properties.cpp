#include "openosc/ui/editors/meter_log_properties.hpp"
#include "openosc/i18n/text.hpp"
#include "openosc/i18n/utf8.hpp"
#include <cstdio>

namespace openosc::ui {
using Settings = dmm::LogSettings;
const char *MeterLogProperties::notice() const {
    if (state_.recording) return tr(TextId::LogNoticeRecording);
    return tr(settings_.mode() == dmm::LogMode::Event ? TextId::LogNoticeEvent : TextId::LogNoticeInterval);
}
const char *MeterLogProperties::endName(dmm::LogEnd end) {
    static constexpr TextId names[] = {TextId::LogEndNone, TextId::LogEndManual, TextId::LogEndDuration, TextId::LogEndModeChange,
                                       TextId::LogEndShutdown, TextId::LogEndStorageFull, TextId::LogEndError};
    static_assert(sizeof names / sizeof *names == unsigned(dmm::LogEnd::Count));
    return tr(names[unsigned(end) < unsigned(dmm::LogEnd::Count) ? unsigned(end) : 0]);
}
const char *MeterLogProperties::modeName(dmm::LogMode mode) {
    return tr(mode == dmm::LogMode::Event ? TextId::LogEvent : TextId::LogInterval);
}
PropertyKind MeterLogProperties::kind(unsigned row) const {
    switch (row) {
    case Action: return PropertyKind::Action;
    case Mode: case Interval: case Duration: case Threshold: return PropertyKind::Choice;
    case Sessions: return PropertyKind::Page;
    default: return PropertyKind::Info;
    }
}
TextId MeterLogProperties::nameId(unsigned row) const {
    static constexpr TextId names[] = {TextId::Count, TextId::Mode, TextId::LogIntervalRow, TextId::LogDuration, TextId::LogEventBand,
                                       TextId::LogEstimate, TextId::LogSavedSessions};
    if (row == Action) return state_.recording ? TextId::LogStop : state_.committing ? TextId::LogSaving : TextId::LogStart;
    return row < Count ? names[row] : TextId::Count;
}
unsigned MeterLogProperties::options(unsigned row) const {
    switch (row) {
    case Mode: return unsigned(dmm::LogMode::Count);
    case Interval: return Settings::IntervalCount;
    case Duration: return Settings::DurationCount;
    case Threshold: return Settings::BandCount;
    default: return 0;
    }
}
unsigned MeterLogProperties::option(unsigned row) const {
    switch (row) {
    case Mode: return unsigned(settings_.mode());
    case Interval: return settings_.intervalIndex();
    case Duration: return settings_.durationIndex();
    case Threshold: return settings_.bandIndex();
    default: return 0;
    }
}
void MeterLogProperties::optionName(unsigned row, unsigned index, char *output, size_t capacity) const {
    switch (row) {
    case Mode: utf8::copy(output, capacity, modeName(dmm::LogMode(index < options(row) ? index : 0))); break;
    case Interval: span(Settings::Intervals[index < Settings::IntervalCount ? index : 0], output, capacity); break;
    case Duration: span(Settings::Durations[index < Settings::DurationCount ? index : 0], output, capacity); break;
    case Threshold: percent(Settings::Bands[index < Settings::BandCount ? index : 0], output, capacity); break;
    default: PropertyList::optionName(row, index, output, capacity); break;
    }
}
void MeterLogProperties::value(unsigned row, char *output, size_t capacity) const {
    if (!capacity) return;
    switch (row) {
    case Action: {
        if (!state_.recording && !state_.committing) { i18n::copy(output, capacity, TextId::Ready); break; }
        char time[24];
        clock(uint64_t(state_.elapsedS) * 1000000, time, sizeof time);
        if (state_.recording) i18n::format<TextId::LogRecordingTime>(output, capacity, time);
        else i18n::format<TextId::LogSavingTime>(output, capacity, time);
        break;
    }
    case Estimate: {
        if (settings_.mode() == dmm::LogMode::Event) {
            i18n::format<TextId::LogUpToKilobytes>(output, capacity, i18n::Integer(long(settings_.reserveBytes() / 1024)));
            break;
        }
        const uint32_t rows = settings_.plannedRows();
        if (!settings_.fits()) {
            i18n::format<TextId::LogTooLong>(output, capacity, i18n::Integer(long(Settings::MaximumRows)));
            break;
        }
        i18n::format<TextId::LogRowsKilobytes>(output, capacity, i18n::Integer(long(rows)),
                                               i18n::Integer(long((settings_.reserveBytes() + 1023) / 1024)));
        break;
    }
    case Sessions: output[0] = 0; break;
    default: PropertyList::value(row, output, capacity); break;
    }
}
bool MeterLogProperties::choose(unsigned row, unsigned index) {
    if (index >= options(row)) return false;
    switch (row) {
    case Mode: return settings_.mode(dmm::LogMode(index));
    case Interval: return settings_.intervalIndex(index);
    case Duration: return settings_.durationIndex(index);
    case Threshold: return settings_.bandIndex(index);
    default: return false;
    }
}
void MeterLogProperties::span(uint32_t s, char *output, size_t capacity) {
    const auto u = [](uint32_t v) { return static_cast<unsigned long>(v); };
    if (s < 60) std::snprintf(output, capacity, "%lu s", u(s));
    else if (s < 3600) std::snprintf(output, capacity, "%lu min", u(s / 60));
    else if (s < 86400 || s % 86400) std::snprintf(output, capacity, "%lu h", u(s / 3600));
    else std::snprintf(output, capacity, "%lu d", u(s / 86400));
}
void MeterLogProperties::percent(uint32_t permille, char *output, size_t capacity) {
    std::snprintf(output, capacity, "%lu.%lu %%", static_cast<unsigned long>(permille / 10), static_cast<unsigned long>(permille % 10));
}
void MeterLogProperties::clock(uint64_t us, char *output, size_t capacity) {
    const uint64_t s = us / 1000000;
    std::snprintf(output, capacity, "%02lu:%02lu:%02lu", static_cast<unsigned long>(s / 3600),
                  static_cast<unsigned long>(s / 60 % 60), static_cast<unsigned long>(s % 60));
}
} // namespace openosc::ui
