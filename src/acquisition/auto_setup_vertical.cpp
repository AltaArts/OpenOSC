#include "openosc/acquisition/auto_setup.hpp"
#include <algorithm>
#include <cmath>

namespace openosc::scope {
namespace {
// The analog offset (CalibrationData::transfer): position 0..160 puts 0 V on that screen line, 20
// lines a division about the centre at the displayed V/div, so it can centre a level that lies up
// to 4 divisions from 0 V. The ADC's window stays about the screen centre.
constexpr int CentrePosition = 80, LinesPerDivision = 20, OffsetDivisions = 4;
// Ignore small position changes caused by noisy extrema.
constexpr int PositionTolerance = 4;
} // namespace

bool AutoSetup::vertical(const FrameView &frame,SignalSummary (&summaries)[2],uint8_t &usable) {
    bool change=false;
    uint8_t clipped=0;
    const double height = verticalDivisions_ / 8.0;
    const double targetLimit = 3 * height, settleLimit = 3.5 * height;
    const auto rangeFor = [targetLimit](double peakMillivolts) {
        unsigned next = 0;
        while (next + 1 < VoltageRanges::Count && VoltageRanges::millivolts(next) < peakMillivolts / targetLimit) ++next;
        return next;
    };
    for (unsigned c=0;c<2;++c) {
        if (!trial_.frontend.enabled[c]) continue;
        const auto &channel=frame.metadata().channels[c];
        auto &range=trial_.frontend.range[c];
        auto &position=trial_.frontend.position[c];
        const auto s=summaries[c]=Analyzer::summarize(frame,Channel(c),false); // Extrema: the edges come later, on the band.
        if (!s.valid) continue;
        // A shorter trial follows the trigger source's period. A slower signal
        // on the other channel may show just one plateau, so keep its survey range.
        const bool adjust = c == channel_ || trial_.timebaseNs >= SurveyTimebaseNs;
        if (s.minimum<=-125 || s.maximum>=125) {
            if (adjust && range+1<VoltageRanges::Count) { ++range; change=true; }
            else clipped|=1U<<c;
            continue;
        }
        const double peak=std::max(std::abs(s.minimum-channel.zeroCode),std::abs(s.maximum-channel.zeroCode));
        if (s.maximum-s.minimum<4 && peak<4) {
            // Below 4 codes the signal is under 4 codes' worth: go straight to the range that would
            // show that much within the display's target height, not one step.
            if (adjust && range) { range=std::min(range-1,rangeFor(4*channel.voltsPerCode*1000)); change=true; }
            continue;
        }
        usable|=1U<<c;
        if (!adjust) continue;
        // Volts at the input, whatever position the record was taken at: AC and DC coupling of
        // the same peak-to-peak signal measure the same span. A jump uses the upper bound at this
        // record's resolution. Near a boundary, confirm the finer range with another capture.
        const double millivoltsPerCode=channel.voltsPerCode*1000;
        const double low=(s.minimum-channel.zeroCode)*millivoltsPerCode, high=(s.maximum-channel.zeroCode)*millivoltsPerCode;
        const double span=high-low, middle=(high+low)/2;
        const double zeroExtent=peak*millivoltsPerCode, centredExtent=span/2;
        // The offset can bring a signal into view even when its midpoint cannot reach the centre.
        // Include the residual offset at the end of the adjustment in the required headroom.
        // With residual offset, approach a finer range with more margin so quantization does not
        // undo the next trial. When the offset fits completely, rangeOf handles the span.
        unsigned reach=0;
        while (reach+1<VoltageRanges::Count) {
            const double division=VoltageRanges::millivolts(reach);
            const double residual=std::max(0.0, std::abs(middle)-OffsetDivisions*division);
            const double limit=reach<range ? targetLimit : settleLimit;
            if (residual==0 || centredExtent+residual<=limit*division) break;
            ++reach;
        }
        const auto rangeOf=[&](double extent, unsigned least) {
            const unsigned bound=std::max(rangeFor(extent+millivoltsPerCode),least);
            return bound==range ? std::max(rangeFor(std::max(extent-millivoltsPerCode,0.0)),least) : bound;
        };
        const unsigned centredRange=rangeOf(centredExtent,reach), zeroRange=rangeOf(zeroExtent,0);
        // Centre where that gives a finer range than about 0 V, but not a flat level (its span under
        // half a division there). Once centred, a quarter division and an equal range keep it, so
        // the choice does not alternate.
        const bool wasCentred=position!=CentrePosition;
        const bool level=span<(wasCentred ? .25 : .5)*VoltageRanges::millivolts(centredRange);
        const bool centre=!level && (wasCentred ? centredRange<=zeroRange : centredRange<zeroRange);
        const double extent=centre ? centredExtent : zeroExtent;
        // Hysteresis avoids alternating ranges because of one noisy ADC code: a finer range than the
        // target is kept while the extent stays within 3.5 of its 3 target divisions.
        const unsigned target=centre ? centredRange : zeroRange;
        const bool keep=target>range && (!centre || range>=reach) && extent<=settleLimit*VoltageRanges::millivolts(range);
        const unsigned next=keep ? unsigned(range) : target;
        const int line=centre ? std::clamp<int>(int(std::lround(CentrePosition+LinesPerDivision*middle/VoltageRanges::millivolts(next))),0,160)
                              : CentrePosition;
        if (next!=range || std::abs(line-position)>(centre ? PositionTolerance : 0)) { range=next; position=line; change=true; }
    }
    if (!change && clipped && !usable) state_=State::Clipped;
    return change;
}
} // namespace openosc::scope
