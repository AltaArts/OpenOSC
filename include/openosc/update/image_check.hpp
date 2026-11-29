#pragma once
#include "openosc/update/image_file.hpp"
#include "openosc/update/package.hpp"
#include "ff.h"
#include <cstddef>

namespace openosc {
// The whole check of an image file, shared by Recovery (UpdateOperation, before it flashes) and by the
// SCPI upload (FirmwareUpload, before it replaces a file in /openosc/UPDATE): a raw BIN's trailer, a
// format 1 image, or a format 2 package's header, its image and each resource (a font pack's own header
// too); the vectors and the CRC of every part. No screen: progress goes to the caller.
class ImageCheck {
public:
    using Progress = void (*)(void* context, const char* stage, uint32_t done, uint32_t total);
    // `buffer` is the read scratch (at least a font pack header, FontPackFile::headerBytes); `progress` may be null.
    ImageCheck(uint8_t* buffer, size_t bufferBytes, Progress progress = nullptr, void* context = nullptr)
        : buffer_(buffer), bufferBytes_(bufferBytes), progress_(progress), context_(context) {}
    // `file` is open for reading at offset 0; `kind` is the file name's (ImageFile::kind). nullptr: a whole
    // image of this board. Else the message; image(), package() and payloadOffset() are then unspecified.
    const char* file(FIL& file, ImageFile::Kind kind);
    // The image header (a raw BIN's is built from its trailer and payload CRC).
    const ImageHeader& image() const { return image_; }
    // A format 2 package's header: resourceCount 0 for the other formats.
    const PackageHeader& package() const { return package_; }
    uint32_t payloadOffset() const { return payloadOffset_; } // 0 for a raw BIN.
private:
    bool raw() const { return payloadOffset_ == 0; }
    const char* readPackage(FIL& file, uint32_t bytes);
    const char* checkPayload(FIL& file);
    const char* checkResources(FIL& file);
    void progress(const char* stage, uint32_t done, uint32_t total) { if (progress_) progress_(context_, stage, done, total); }
    ImageHeader image_{};
    PackageHeader package_{};
    uint32_t payloadOffset_ = sizeof(ImageHeader);
    uint8_t* buffer_;
    size_t bufferBytes_;
    Progress progress_;
    void* context_;
};
}
