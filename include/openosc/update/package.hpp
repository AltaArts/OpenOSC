#pragma once
#include "openosc/update/image.hpp"

namespace openosc {
// Package format 2 (.OSC, scripts/package_image.py): this header, the application image of format 1
// exactly as Recovery programs it (ImageHeader, then its payload), then the package's resources.
// Each part has a CRC-32 of its own. Recovery older than format 2 takes "OPENOSC2" for an invalid
// image header and erases nothing. Resources never name a path: Recovery derives it from their kind
// and CRC (FontPackFile::path).
inline constexpr uint8_t PackageMagic[] = {'O','P','E','N','O','S','C','2'};
inline constexpr uint32_t PackageFormat = 2;
enum class ResourceKind : uint32_t { None = 0, Fonts = 1 };
struct PackageResource {
    uint32_t kind;   // ResourceKind
    uint32_t offset; // From the start of the file: the end of the part before it.
    uint32_t bytes;
    uint32_t crc;
};
inline constexpr unsigned MaxResources = 4;
inline constexpr uint32_t MaxResourceBytes = 1024U * 1024U;
struct PackageHeader {
    uint8_t magic[8];
    uint32_t format;
    uint32_t headerBytes;
    uint32_t boardId;
    uint32_t imageOffset;   // headerBytes: the image follows this header.
    uint32_t imageBytes;    // sizeof(ImageHeader) + its payloadBytes.
    uint32_t imageCrc;      // Of those bytes, the image header included.
    uint32_t resourceCount;
    PackageResource resources[MaxResources]; // Unused entries are zero.
    uint8_t reserved[256 - 36 - MaxResources * sizeof(PackageResource) - 4]; // Zero.
    uint32_t headerCrc;     // Of every byte before it.
};
static_assert(sizeof(PackageHeader) == 256);
static_assert(offsetof(PackageHeader, headerCrc) == 252);

class PackageValidator {
public:
    // The header of a package of `fileBytes`: its own CRC, the board, and parts that follow each
    // other without gaps up to the end of the file. The image's and resources' contents are checked
    // by reading them (UpdateOperation).
    static ImageError header(const PackageHeader& package, uint32_t fileBytes);
    // An "OPENOSC" magic whose version is not format 1: format 2, or one this Recovery cannot read.
    static bool recognizes(const uint8_t* prefix, uint32_t bytes);
    static uint32_t headerCrc(const PackageHeader& package);
    static const PackageResource* find(const PackageHeader& package, ResourceKind kind);
};
}
