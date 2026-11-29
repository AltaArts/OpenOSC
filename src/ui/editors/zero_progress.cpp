#include "openosc/ui/editors/zero_progress.hpp"
#include "openosc/i18n/text.hpp"
#include "openosc/ui/scope/format.hpp"
#include "openosc/calibration/zero_profile.hpp"
#include <cstdio>

namespace openosc::ui {
namespace {
using Phase=calibration::ZeroOperation::Phase;
TextId stateName(const calibration::ZeroProcedure &process,Phase phase) {
    return phase==Phase::Applying ? TextId::ZeroApplying : phase==Phase::Restoring ? TextId::ZeroRestoring : phase==Phase::Resuming ? TextId::ZeroNewCapture :
        process.state()==calibration::ZeroProcedure::State::Settling ? TextId::ZeroSettling : TextId::ZeroSampling;
}
bool counting(Phase phase) { return phase==Phase::Applying || phase==Phase::Collecting; }
}
void ZeroProgress::name(unsigned row,char *output,size_t capacity) const {
    if (row==0) i18n::copy(output,capacity,TextId::MeterRangeRow);
    else if (row==1) i18n::copy(output,capacity,TextId::SettingsProgress);
    else if (row==2) i18n::copy(output,capacity,counting(phase_) ? stateName(process_,phase_) : TextId::ZeroState);
    else i18n::copy(output,capacity,phase_==Phase::Restoring || phase_==Phase::Resuming ? TextId::ZeroResumeRun : TextId::Cancel);
}
void ZeroProgress::value(unsigned row,char *output,size_t capacity) const {
    if (row==0) {
        const unsigned index=process_.range()<calibration::ZeroProfile::Ranges ? process_.range() : calibration::ZeroProfile::Ranges-1;
        plot::Format::quantity(scope::VoltageRanges::millivolts(index)/1000.0,"V/div",output,capacity);
    } else if (row==1) std::snprintf(output,capacity,"%u%%",process_.percent());
    else if (row==2) {
        if (!counting(phase_)) i18n::copy(output,capacity,stateName(process_,phase_));
        else {
            process_.detail(output,capacity); // The hardware zero's node and iteration.
            if (!*output) std::snprintf(output,capacity,"%u/%u",process_.point()+1,calibration::ZeroProfile::Points);
        }
    } else if (capacity) output[0]=0;
}
} // namespace openosc::ui
