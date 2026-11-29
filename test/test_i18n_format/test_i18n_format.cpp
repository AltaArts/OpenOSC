// Formatting into fixed buffers and UTF-8 checks (src/i18n):
// - a text that does not fit keeps a prefix of itself, never a later argument without what precedes it;
// - an encoded U+FFFD is valid UTF-8, a broken sequence is not;
// - a missing variant resolves to the next longer one of the same language, with exact catalog texts;
// - an unknown language index resolves to English;
// - a number argument (i18n::Integer) gives its text only while it lives (checked at compile time).
#include "openosc/i18n/text.hpp"
#include "openosc/i18n/utf8.hpp"
#include <cstring>
#include <type_traits>
#include <unity.h>

using namespace openosc;
using i18n::Variant;

// L08: a pointer into a temporary Integer would dangle past its statement; only a named one converts.
static_assert(std::is_convertible_v<const i18n::Integer &, const char *>);
static_assert(!std::is_convertible_v<i18n::Integer &&, const char *>);

void setUp() { i18n::select(i18n::English); }
void tearDown() { i18n::select(i18n::English); }

void test_a_shortened_text_is_a_prefix() {
    const char *number[] = {"12"};
    char out[8];
    TEST_ASSERT_FALSE(i18n::expand(out, 3, "测{0}", number, 1)); // Two bytes of room: the ideograph does not fit.
    TEST_ASSERT_EQUAL_STRING("", out);
    TEST_ASSERT_FALSE(i18n::expand(out, 4, "测{0}", number, 1));
    TEST_ASSERT_EQUAL_STRING("测", out);
    TEST_ASSERT_TRUE(i18n::expand(out, 6, "测{0}", number, 1));
    TEST_ASSERT_EQUAL_STRING("测12", out);
    const char *words[] = {"Канал", "7"};
    TEST_ASSERT_FALSE(i18n::expand(out, sizeof out, "{0}: {1}", words, 2)); // 10 bytes then ": 7".
    TEST_ASSERT_EQUAL_STRING("Кан", out);
    TEST_ASSERT_FALSE(i18n::expand(out, 1, "{0}", words, 1));
    TEST_ASSERT_EQUAL_STRING("", out);
}

void test_replacement_character_is_valid() {
    TEST_ASSERT_TRUE(utf8::valid("\xEF\xBF\xBD"));       // U+FFFD, well formed.
    TEST_ASSERT_TRUE(utf8::valid("a\xEF\xBF\xBDz"));
    TEST_ASSERT_FALSE(utf8::valid("\xFF"));              // Not a lead byte.
    TEST_ASSERT_FALSE(utf8::valid("\xEF\xBF"));          // Cut sequence.
    TEST_ASSERT_FALSE(utf8::valid("\xED\xA0\x80"));      // A surrogate.
    TEST_ASSERT_FALSE(utf8::valid("\xE0\x80\xAF"));      // Overlong.
    unsigned bytes = 0;
    TEST_ASSERT_EQUAL_HEX32(0xFFFD, utf8::decode("\xEF\xBF\xBD", bytes));
    TEST_ASSERT_EQUAL_UINT(3, bytes);
    TEST_ASSERT_EQUAL_HEX32(utf8::Replacement, utf8::decode("\xFF", bytes));
    TEST_ASSERT_EQUAL_UINT(1, bytes);
}

void test_missing_variants_take_the_longer_one_of_the_language() {
    const uint8_t ru = i18n::find("ru");
    // Russian gives Full and Short: its Compact is its Short (English gives only Full).
    TEST_ASSERT_EQUAL_STRING("Пост. напряжение", tr(ru, TextId::FunctionVoltageDc, Variant::Full));
    TEST_ASSERT_EQUAL_STRING("Пост. U", tr(ru, TextId::FunctionVoltageDc, Variant::Short));
    TEST_ASSERT_EQUAL_STRING("Пост. U", tr(ru, TextId::FunctionVoltageDc, Variant::Compact));
    // English gives Full and Compact for the uptime: its Short is its Full.
    TEST_ASSERT_EQUAL_STRING("Up {0}", tr(i18n::English, TextId::Uptime, Variant::Full));
    TEST_ASSERT_EQUAL_STRING("Up {0}", tr(i18n::English, TextId::Uptime, Variant::Short));
    TEST_ASSERT_EQUAL_STRING("{0}", tr(i18n::English, TextId::Uptime, Variant::Compact));
    TEST_ASSERT_EQUAL_STRING("Работа {0}", tr(ru, TextId::Uptime, Variant::Short));
}

void test_unknown_language_index_is_english() {
    const auto unknown = uint8_t(i18n::languageCount());
    TEST_ASSERT_EQUAL_STRING("Back", tr(unknown, TextId::Back, Variant::Full));
    TEST_ASSERT_EQUAL_STRING("en", i18n::code(unknown));
    TEST_ASSERT_EQUAL_UINT8(i18n::English, i18n::find("qq-QQ")); // Not a language code anyone uses.
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_a_shortened_text_is_a_prefix);
    RUN_TEST(test_replacement_character_is_valid);
    RUN_TEST(test_missing_variants_take_the_longer_one_of_the_language);
    RUN_TEST(test_unknown_language_index_is_english);
    return UNITY_END();
}
