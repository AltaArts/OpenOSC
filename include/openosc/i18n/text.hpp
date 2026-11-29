#pragma once
#include "openosc/i18n/catalog.hpp"
#include <cstddef>
#include <cstdio>
#include <limits>

namespace openosc::i18n {
// Localized user interface texts. tr() returns a text of the language in force from flash: no copy,
// no allocation, constant time. A string a language lacks is English's (scripts/i18n.py resolves the
// fallbacks when it builds the tables); an unknown language index is English.
//
// Each text has up to three variants, Full, Short and Compact: a missing Short is Full, a missing
// Compact is Short. Components choose one by the room they have (ui::TextFit), never by a character
// count.
enum class Variant : uint8_t { Full, Short, Compact };
inline constexpr uint8_t English = 0;
// The languages of locales/languages.json, and the pseudo-locale last in host test builds.
#if defined(OPENOSC_I18N_PSEUDO)
inline constexpr unsigned LanguageCount = GeneratedLanguageCount + 1;
#else
inline constexpr unsigned LanguageCount = GeneratedLanguageCount;
#endif
unsigned languageCount();
uint8_t language();
// Makes `index` the language in force; false (and nothing changes) when there is no such language.
bool select(uint8_t index);
// The index of `code` ("en", "zh-CN", "ru"; a case-insensitive match), English when unknown or null.
uint8_t find(const char *code);
bool known(const char *code);
const char *code(uint8_t index);       // The settings key: English's for an unknown index.
const char *nativeName(uint8_t index); // The language's own name ("简体中文", "Русский").
// Increments whenever the language changes: views keep the texts they measured with it.
uint32_t revision();

const char *tr(TextId id, Variant variant = Variant::Full);
const char *tr(uint8_t language, TextId id, Variant variant);

// A template's {0}..{3} replaced by `arguments` (pre-formatted texts: numbers, units, names), the
// arguments in the order of the English placeholders (text_id.hpp lists them); {{ and }} are braces.
// A translation may place them in any order. False when the output was shortened (on a code point).
bool expand(char *output, size_t capacity, const char *pattern, const char *const *arguments, unsigned count);
// format<TextId::X>(buffer, sizeof buffer, a, b): the argument count is checked at compile time.
template <TextId Id, class... Arguments>
bool format(char *output, size_t capacity, Arguments... arguments) {
    static_assert(sizeof...(Arguments) == argumentCount(Id), "the template takes another number of arguments");
    const char *list[sizeof...(Arguments) ? sizeof...(Arguments) : 1] = {static_cast<const char *>(arguments)...};
    return expand(output, capacity, tr(Id), list, sizeof...(Arguments));
}
template <TextId Id, class... Arguments>
bool format(char *output, size_t capacity, Variant variant, Arguments... arguments) {
    static_assert(sizeof...(Arguments) == argumentCount(Id), "the template takes another number of arguments");
    const char *list[sizeof...(Arguments) ? sizeof...(Arguments) : 1] = {static_cast<const char *>(arguments)...};
    return expand(output, capacity, tr(Id, variant), list, sizeof...(Arguments));
}
// A number as a template argument: format<TextId::ChannelOff>(out, n, Integer(2)).
struct Integer {
    char text[std::numeric_limits<long>::digits10 + 3]; // Every digit, a sign and NUL: 12 bytes on the instrument.
    explicit Integer(long value) { std::snprintf(text, sizeof text, "%ld", value); }
    // Only a named Integer gives its text: a pointer into a temporary would dangle past its statement
    // (`const char *list[] = {Integer(n)}`), so that does not compile. format<Id>(.., Integer(n)) is fine.
    operator const char *() const & { return text; }
    operator const char *() const && = delete;
};
// tr() of `id` into `output` (a text a caller edits further).
bool copy(char *output, size_t capacity, TextId id, Variant variant = Variant::Full);

#if defined(OPENOSC_TEXT_DIAGNOSTICS)
// Host tests: how many texts were shortened to fit a buffer since the last reset.
unsigned truncations();
void resetTruncations();
// The first TruncationCapacity of them: the template (or text) and the buffer it did not fit.
struct Truncation { const char *pattern = ""; size_t capacity = 0; };
constexpr unsigned TruncationCapacity = 16;
Truncation truncation(unsigned index);
#endif
} // namespace openosc::i18n

namespace openosc {
using i18n::TextId;
using i18n::tr;
} // namespace openosc
