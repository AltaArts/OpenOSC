#pragma once
#include "openosc/acquisition/ranges.hpp"
#include <cstdint>

namespace openosc::plot {
class MathScale {
    // Extend the input presets in both directions for digital zoom and unequal input ranges.
    // These voltages are at CH1's input, before applying its probe factor to the label.
    // Their order is stored in math_view.scale_step (zero selects automatic scaling).
    static constexpr uint64_t Fine[] = {20, 50, 100, 200, 500, 1000, 2000, 5000, 10000};
    static constexpr uint64_t Coarse[] = {20000000, 50000000, 100000000, 200000000, 500000000,
                                         1000000000, 2000000000, 5000000000, 10000000000,
                                         20000000000, 50000000000, 100000000000, 200000000000, 500000000000};
    static constexpr unsigned FineCount = sizeof Fine / sizeof *Fine;
    static constexpr unsigned InputEnd = FineCount + scope::VoltageRanges::Count;

public:
    static constexpr unsigned Count = InputEnd + sizeof Coarse / sizeof *Coarse;
    static constexpr double volts(unsigned step) {
        if (!step || step > Count) return 0;
        if (step <= FineCount) return Fine[step - 1] / 1000000.0;
        if (step <= InputEnd) return scope::VoltageRanges::millivolts(step - FineCount - 1) / 1000.0;
        return Coarse[step - InputEnd - 1] / 1000000.0;
    }
    static unsigned atLeast(double division) {
        unsigned first = 1, last = Count;
        while (first < last) {
            const unsigned middle = first + (last - first) / 2;
            if (volts(middle) < division) first = middle + 1;
            else last = middle;
        }
        return first;
    }
};
} // namespace openosc::plot
