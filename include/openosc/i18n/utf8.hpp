#pragma once
#include <cstddef>
#include <cstdint>

namespace openosc::utf8 {
// UTF-8 for fixed buffers. Byte lengths stay what strlen() says (storage, protocols); what a
// buffer keeps when it is too small ends on a code point, so a text is never cut inside a character.
inline constexpr uint32_t Replacement = 0xFFFD;
// The bytes of the sequence `lead` starts (1..4), 0 for a continuation or invalid byte.
constexpr unsigned sequence(unsigned char lead) {
    return lead < 0x80 ? 1 : lead < 0xC2 ? 0 : lead < 0xE0 ? 2 : lead < 0xF0 ? 3 : lead < 0xF5 ? 4 : 0;
}
constexpr bool continuation(unsigned char byte) { return (byte & 0xC0) == 0x80; }
// The code point at `text` (Replacement for an invalid sequence) and the bytes it takes (>= 1, 0 at NUL).
uint32_t decode(const char *text, unsigned &bytes);
bool valid(const char *text, size_t bytes);
bool valid(const char *text);
size_t codePoints(const char *text);
// The longest prefix of `text` within `limit` bytes that ends on a code point boundary.
size_t boundary(const char *text, size_t length, size_t limit);
// `text` into `output` (NUL-terminated); false when it had to be shortened (on a boundary).
bool copy(char *output, size_t capacity, const char *text);
// Appends `text` at `used` (< capacity); false when shortened. `used` becomes the new length.
bool append(char *output, size_t capacity, size_t &used, const char *text, size_t length);
} // namespace openosc::utf8
