#include "openosc/i18n/utf8.hpp"
#include <cstring>

namespace openosc::utf8 {
namespace {
// One code point: its value, its bytes (>= 1, 0 at NUL) and whether the sequence is well formed (an
// encoded U+FFFD is; a broken sequence decodes to Replacement and is not).
bool next(const char *text, unsigned &bytes, uint32_t &value) {
    const auto *p = reinterpret_cast<const unsigned char *>(text);
    value = Replacement;
    if (!p[0]) { bytes = 0; value = 0; return true; }
    const unsigned n = sequence(p[0]);
    if (!n) { bytes = 1; return false; }
    if (n == 1) { bytes = 1; value = p[0]; return true; }
    uint32_t code = p[0] & (0xFF >> (n + 1));
    for (unsigned i = 1; i < n; ++i) {
        if (!continuation(p[i])) { bytes = i; return false; }
        code = code << 6 | (p[i] & 0x3F);
    }
    bytes = n;
    // Overlong three- and four-byte forms, surrogates and values past U+10FFFF.
    if ((n == 3 && code < 0x800) || (n == 4 && (code < 0x10000 || code > 0x10FFFF)) || (code >= 0xD800 && code <= 0xDFFF))
        return false;
    value = code;
    return true;
}
} // namespace
uint32_t decode(const char *text, unsigned &bytes) {
    uint32_t value;
    next(text, bytes, value);
    return value;
}
bool valid(const char *text, size_t length) {
    size_t i = 0;
    while (i < length) {
        const unsigned n = sequence(static_cast<unsigned char>(text[i]));
        if (!n || i + n > length) return false;
        unsigned used = 0; // next() reads at most the n bytes checked above.
        uint32_t value;
        if (!next(text + i, used, value) || used != n) return false;
        i += n;
    }
    return true;
}
bool valid(const char *text) { return text && valid(text, std::strlen(text)); }
size_t codePoints(const char *text) {
    size_t n = 0;
    for (; text && *text; ++text) n += !continuation(static_cast<unsigned char>(*text));
    return n;
}
size_t boundary(const char *text, size_t length, size_t limit) {
    if (length <= limit) return length;
    size_t end = limit;
    while (end && continuation(static_cast<unsigned char>(text[end]))) --end; // text[end] starts the cut character.
    return end;
}
bool append(char *output, size_t capacity, size_t &used, const char *text, size_t length) {
    if (!capacity || used >= capacity) return false;
    const size_t room = capacity - 1 - used;
    const size_t n = boundary(text, length, room);
    std::memcpy(output + used, text, n);
    used += n;
    output[used] = 0;
    return n == length;
}
bool copy(char *output, size_t capacity, const char *text) {
    if (!capacity) return false;
    size_t used = 0;
    output[0] = 0;
    return append(output, capacity, used, text ? text : "", text ? std::strlen(text) : 0);
}
} // namespace openosc::utf8
