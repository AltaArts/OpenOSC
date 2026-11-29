#include "openosc/storage/font_pack_file.hpp"
#include "openosc/update/crc32.hpp"
#include <cstdio>
#include <cstring>

namespace openosc {
namespace {
constexpr uint8_t Magic[] = {'O', 'S', 'C', 'F', 'O', 'N', 'T', '1'};
constexpr uint32_t FaceBytes = 12;
char upper(char c) { return c >= 'a' && c <= 'z' ? char(c - 'a' + 'A') : c; }
bool hex(char c) { c = upper(c); return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'F'); }
uint32_t le32(const uint8_t *p) { return p[0] | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
uint16_t le16(const uint8_t *p) { return uint16_t(p[0] | p[1] << 8); }
unsigned maxFaces(uint32_t format) { return format == 1 ? 3 : format == 2 ? FontPackHeader::MaxFaces : 0; }
bool prefix(const char *name, const char *expected) {
    for (unsigned i = 0; i < 4; ++i) if (upper(name[i]) != expected[i]) return false;
    return true;
}
} // namespace

uint32_t FontPackFile::headerBytes(uint32_t format) {
    const unsigned faces = maxFaces(format);
    return faces ? PrefixBytes + faces * FaceBytes + 4 : 0;
}
bool FontPackFile::read(const uint8_t *data, uint32_t available, uint32_t fileBytes, FontPackHeader &header) {
    header = {};
    if (!data || available < PrefixBytes || std::memcmp(data, Magic, sizeof Magic)) return false;
    header.format = le32(data + 8);
    header.headerBytes = le32(data + 12);
    header.faceCount = le32(data + 16);
    header.packBytes = le32(data + 20);
    const uint32_t size = headerBytes(header.format);
    const unsigned faces = maxFaces(header.format);
    if (!size || header.headerBytes != size || available < size || fileBytes < size || header.packBytes != fileBytes
        || !header.faceCount || header.faceCount > faces || le32(data + size - 4) != Crc32::compute(data, size - 4)) return false;
    uint32_t end = size;
    for (unsigned i = 0; i < faces; ++i) {
        const uint8_t *entry = data + PrefixBytes + i * FaceBytes;
        const FontPackHeader::Face face{le16(entry), le16(entry + 2), le32(entry + 4), le32(entry + 8)};
        if (i >= header.faceCount) {
            if (face.pixels || face.flags || face.offset || face.bytes) return false;
            continue;
        }
        if (!face.pixels || !face.bytes || (face.flags & ~FontPackHeader::Compressed) || face.offset != end
            || face.bytes > fileBytes - end) return false;
        header.faces[i] = face;
        end += face.bytes;
    }
    return end == fileBytes;
}
bool FontPackFile::path(uint32_t crc, uint32_t format, char *output, size_t size) {
    if (!maxFaces(format)) return false;
    const int length = std::snprintf(output, size, "%s/%s-%08lX.FNT", Directory, format == 1 ? "CJK" : "LNG",
                                     static_cast<unsigned long>(crc));
    return length > 0 && size_t(length) < size;
}
bool FontPackFile::guards(const char *path) {
    if (!path) return false;
    size_t i = 0;
    for (; path[i] && Directory[i]; ++i) if (upper(path[i]) != upper(Directory[i])) return false;
    if (!Directory[i]) return !path[i] || path[i] == '/';                     // The directory or below it.
    return i > 1 && !path[i] && (Directory[i] == '/' || path[i - 1] == '/'); // A directory above it.
}
bool FontPackFile::published(const char *name) {
    if (!name || std::strlen(name) != 16 || !(prefix(name, "LNG-") || prefix(name, "CJK-"))) return false;
    for (unsigned i = 4; i < 12; ++i) if (!hex(name[i])) return false;
    for (unsigned i = 12; i < 16; ++i) if (upper(name[i]) != ".FNT"[i - 12]) return false;
    return true;
}
}
