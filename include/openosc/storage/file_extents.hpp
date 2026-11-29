#pragma once
#include "ff.h"
#include <cstdint>

namespace openosc {
// The sectors of a file that does not change, read without FatFs: map() takes its clusters through
// FatFs once (main loop, volume mounted; a walk bounded by the file's size); locate() then gives the
// medium's addresses of its bytes, for a reader that must not enter FatFs (an LVGL refresh: through
// the block device, its owner rule and newest cached block). Whoever maps a file keeps it from
// being deleted, rewritten or renamed while the map is used (its directory is protected).
class FileExtents {
public:
    // Fragments; a more scattered file is not mapped (Recovery publishes the font pack within them).
    static constexpr unsigned MaxRuns = 8;
    // Scattered: more runs than the map holds, or a chain that loops or leaves the volume (the file is
    // of no use as it lies). Unreadable: FatFs could not read the chain (nothing is known of the file).
    enum class Result : uint8_t { Mapped, Scattered, Unreadable };
    Result map(FIL& file);
    // Where byte `offset` of the file lies on the medium, and how many bytes from there are contiguous.
    bool locate(uint32_t offset, uint32_t& address, uint32_t& contiguous) const;
    void clear() { runs_ = 0; bytes_ = 0; }
    uint32_t bytes() const { return bytes_; }
    unsigned runs() const { return runs_; }
private:
    struct Run { uint32_t address, bytes; };
    Run run_[MaxRuns]{};
    unsigned runs_ = 0;
    uint32_t bytes_ = 0;
};
}
