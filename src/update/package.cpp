#include "openosc/update/package.hpp"
#include "openosc/update/crc32.hpp"
#include <cstring>

namespace openosc {
uint32_t PackageValidator::headerCrc(const PackageHeader& package) {
    return Crc32::compute(&package, offsetof(PackageHeader, headerCrc));
}
bool PackageValidator::recognizes(const uint8_t* prefix, uint32_t bytes) {
    return bytes >= sizeof PackageMagic && !std::memcmp(prefix, PackageMagic, sizeof PackageMagic - 1)
        && prefix[sizeof PackageMagic - 1] != ImageMagic[sizeof ImageMagic - 1];
}
ImageError PackageValidator::header(const PackageHeader& package, uint32_t fileBytes) {
    if (std::memcmp(package.magic, PackageMagic, sizeof PackageMagic - 1)) return ImageError::Header;
    if (std::memcmp(package.magic, PackageMagic, sizeof PackageMagic) || package.format != PackageFormat)
        return ImageError::Format;
    if (package.headerBytes != sizeof package || fileBytes < sizeof package) return ImageError::Header;
    if (package.headerCrc != headerCrc(package)) return ImageError::HeaderCrc;
    if (package.boardId != layout::BoardId) return ImageError::Board;
    for (uint8_t byte : package.reserved) if (byte) return ImageError::Header;
    if (package.imageOffset != sizeof package || package.imageBytes < sizeof(ImageHeader) + 8
        || package.imageBytes - sizeof(ImageHeader) > layout::MaxPayload) return ImageError::Range;
    if (package.resourceCount > MaxResources) return ImageError::Resource;
    uint32_t end = package.imageOffset + package.imageBytes;
    for (unsigned i = 0; i < MaxResources; ++i) {
        const PackageResource& resource = package.resources[i];
        if (i >= package.resourceCount) {
            if (resource.kind || resource.offset || resource.bytes || resource.crc) return ImageError::Resource;
            continue;
        }
        if (resource.kind != uint32_t(ResourceKind::Fonts) || resource.offset != end
            || !resource.bytes || resource.bytes > MaxResourceBytes) return ImageError::Resource;
        for (unsigned j = 0; j < i; ++j)
            if (package.resources[j].kind == resource.kind) return ImageError::Resource;
        end += resource.bytes;
    }
    return end == fileBytes ? ImageError::None : ImageError::Range;
}
const PackageResource* PackageValidator::find(const PackageHeader& package, ResourceKind kind) {
    for (unsigned i = 0; i < package.resourceCount && i < MaxResources; ++i)
        if (package.resources[i].kind == uint32_t(kind)) return &package.resources[i];
    return nullptr;
}
}
