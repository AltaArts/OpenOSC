#pragma once
#include <cstddef>
#include <cstdint>

namespace openosc {
// The font pack on the SPI flash (scripts/font_pack.py): the bitmaps of the localized faces that are
// not built in (format 2: up to 16 faces; format 1, earlier firmware: the 3 CJK faces). Recovery
// publishes it from a format 2 package; its CRC-32 names it, so an application uses only the pack it
// was built with, and a pack another version needs is never replaced by it.
struct FontPackHeader {
    struct Face {
        uint16_t pixels;
        uint16_t flags;  // Compressed: LVGL's RLE (bitmap_format 1).
        uint32_t offset; // From the start of the file.
        uint32_t bytes;
    };
    static constexpr unsigned MaxFaces = 16;
    static constexpr uint16_t Compressed = 1;
    uint32_t format = 0, headerBytes = 0, faceCount = 0, packBytes = 0;
    Face faces[MaxFaces]{};
};

class FontPackFile {
public:
    static constexpr const char *Directory = "/openosc/FONTS";
    static constexpr const char *Temporary = "/openosc/FONTS/CJK.TMP"; // Any format's copy in progress.
    static constexpr size_t PathBytes = 32;           // "/openosc/FONTS/LNG-XXXXXXXX.FNT" and NUL.
    static constexpr uint32_t PrefixBytes = 24;       // Magic, format, header bytes, faces, pack bytes.
    static constexpr uint32_t MaxHeaderBytes = 220;   // Format 2's.
    // Format 1: 64 bytes (3 faces); format 2: 220 (16 faces); 0: no such format.
    static uint32_t headerBytes(uint32_t format);
    // The header in the first `available` bytes of a pack of `fileBytes`: magic, a known format, its CRC,
    // faces inside the file in order and filling it. False: `header` is not to be used.
    static bool read(const uint8_t *data, uint32_t available, uint32_t fileBytes, FontPackHeader &header);
    // The published name of a pack of this format whose content has this CRC-32 (format 1: CJK-).
    static bool path(uint32_t crc, uint32_t format, char *output, size_t size);
    // A directory entry of that form ("LNG-XXXXXXXX.FNT" or "CJK-XXXXXXXX.FNT", any case).
    static bool published(const char *name);
    // A path whose removal or renaming would reach a pack in use: the directory, a file in it, or a
    // directory above it (any case).
    static bool guards(const char *path);
};
}
