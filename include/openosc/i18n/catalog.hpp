#pragma once
#include "openosc/i18n/text_id.hpp"

namespace openosc::i18n {
// The generated tables (src/i18n/catalog.cpp, scripts/i18n.py): per language its code, its own name,
// a blob of NUL-terminated UTF-8 texts and, for every TextId, the offsets of its full, short and
// compact variants in that blob (16 or 32 bits each). Every table is constant: it stays in flash.
inline constexpr unsigned VariantCount = 3;
struct Catalog {
    const char *code, *name;
    const char *text;
    uint32_t textBytes;
    const void *offsets;
    uint8_t offsetBytes;
};
extern const Catalog Catalogs[];
extern const unsigned CatalogCount;
} // namespace openosc::i18n
