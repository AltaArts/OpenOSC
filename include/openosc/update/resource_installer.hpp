#pragma once
#include "openosc/update/package.hpp"
#include "openosc/display/display.hpp"
#include "openosc/storage/font_pack_file.hpp"
#include "ff.h"

namespace openosc {
// A package's resource published on the FAT volume before the application is touched (Recovery,
// the volume mounted and locally owned). The copy goes to one temporary file (one contiguous run
// where the volume has room for it), is synced, read back, checked and mapped as the application
// maps it (FileExtents), and only then renamed to the name its CRC gives; an interrupted or failed copy leaves
// at most that temporary file, removed by the next attempt. A published file of that name is kept
// when it checks out (a retry, or another version with the same fonts); one read back with a wrong
// size or CRC is replaced after the copy is verified; one that cannot be read stops the update.
// Files of other names, the installed application's among them, are left until it has been replaced.
class ResourceInstaller {
public:
    ResourceInstaller(Display& screen, uint8_t* buffer, uint32_t bufferBytes)
        : screen_(screen), buffer_(buffer), bufferBytes_(bufferBytes) {}
    bool publish(FIL& package, const PackageResource& resource);
    // After the new application is installed: the packs other than the one publish() last published,
    // and a temporary file left behind.
    void prune();
    const char* error() const { return error_; }
private:
    bool fail(const char* message) { error_ = message; return false; }
    bool copy(FIL& package, const PackageResource& resource);
    enum class Check { Match, Mismatch, Error };
    Check check(const char* path, const PackageResource& resource);
    bool room(uint32_t bytes);
    bool name(FIL& package, const PackageResource& resource);
    Check mapped(const char* path); // Match: the application can map it; Mismatch: too scattered.
    Display& screen_;
    uint8_t* const buffer_;
    const uint32_t bufferBytes_;
    const char* error_ = nullptr;
    char published_[FontPackFile::PathBytes]{};
};
}
