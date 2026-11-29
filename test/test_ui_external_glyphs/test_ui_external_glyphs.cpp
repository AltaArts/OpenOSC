// The GlyphCache behind the font pack's glyph loader (src/ui/external_fonts/glyph_cache.cpp): a glyph
// is read once and kept, the least recently used slot of its pool goes, faces of one pool share its
// slots, a failed read keeps nothing, a lookup never reads, the bytes after a glyph are zero (LVGL's
// RLE reader looks one ahead), a glyph larger than a slot or of no pool is refused, a pool may have no
// slots. The pixels through the real loader and the FAT volume: the private suite (tests/native/cjk_fonts).
#include "openosc/ui/external_fonts/glyph_cache.hpp"
#include <cstring>
#include <vector>
#include <unity.h>

using openosc::fonts::GlyphCache;

namespace {
struct Source {
    unsigned reads = 0;
    bool failing = false;
} source;
// Glyph `gid` of `face` (key face << 16 | gid): bytes of value gid + face * 100.
bool load(void *, uint32_t key, uint8_t *data, uint32_t bytes) {
    ++source.reads;
    if (source.failing) return false;
    std::memset(data, int((key & 0xffff) + (key >> 16) * 100), bytes);
    return true;
}
uint32_t key(uint32_t gid, unsigned face) { return face << 16 | gid; }
GlyphCache cache;
std::vector<uint8_t> memory;
void attach(uint16_t slots) {
    const GlyphCache::Shape shapes[] = {{slots, 9}, {1, 20}, {0, 0}};
    cache.detach();
    memory.assign(GlyphCache::bytes(shapes, 3), 0xee);
    TEST_ASSERT_TRUE(cache.attach(memory.data(), shapes, 3));
}
// Pool 0 holds faces 0 and 2, pool 1 face 1.
const uint8_t *get(uint32_t gid, uint32_t bytes = 5, unsigned face = 0) {
    return cache.get(face == 1 ? 1 : 0, key(gid, face), bytes, load, nullptr);
}
void holds(const uint8_t *data, uint32_t gid, uint32_t bytes = 5, unsigned face = 0) {
    TEST_ASSERT_NOT_NULL(data);
    for (uint32_t i = 0; i < bytes; ++i) TEST_ASSERT_EQUAL_UINT8(gid + face * 100, data[i]);
}
} // namespace

void setUp() { source = {}; }
void tearDown() {}

void test_a_glyph_is_read_once_and_kept() {
    attach(2);
    holds(get(10), 10);
    holds(get(10), 10);
    TEST_ASSERT_EQUAL(1, source.reads);
    TEST_ASSERT_EQUAL(1, cache.hits());
    TEST_ASSERT_EQUAL(1, cache.misses());
}
void test_the_least_recently_used_slot_goes() {
    attach(2);
    get(10); get(11); get(10); // 10 is the more recent: 11 goes for 12.
    TEST_ASSERT_EQUAL(2, source.reads);
    holds(get(12), 12);
    holds(get(10), 10);
    TEST_ASSERT_EQUAL(3, source.reads);
    holds(get(11), 11); // Now 12 goes.
    holds(get(10), 10);
    TEST_ASSERT_EQUAL(4, source.reads);
    holds(get(12), 12);
    TEST_ASSERT_EQUAL(5, source.reads);
}
void test_one_slot_still_gives_every_glyph() {
    attach(1);
    for (uint32_t gid = 1; gid < 40; ++gid) holds(get(gid), gid);
    TEST_ASSERT_EQUAL(39, source.reads);
}
void test_a_failed_read_keeps_nothing() {
    attach(2);
    holds(get(10), 10);
    source.failing = true;
    TEST_ASSERT_NULL(get(11));
    holds(get(10), 10); // The cached glyph still there, no read.
    TEST_ASSERT_EQUAL(2, source.reads);
    source.failing = false;
    holds(get(11), 11); // Read again when asked again.
    TEST_ASSERT_EQUAL(3, source.reads);
}
void test_a_lookup_never_reads() {
    attach(2);
    holds(get(10), 10);
    holds(cache.get(0, key(10, 0), 5, nullptr, nullptr), 10);
    TEST_ASSERT_NULL(cache.get(0, key(11, 0), 5, nullptr, nullptr));
    TEST_ASSERT_EQUAL(1, source.reads);
}
void test_the_bytes_after_a_glyph_are_zero() {
    attach(1);
    const uint8_t *data = get(7, 3);
    holds(data, 7, 3);
    for (unsigned i = 3; i < 12; ++i) TEST_ASSERT_EQUAL_UINT8(0, data[i]); // The slot: 9 rounded up to 12.
}
void test_faces_of_a_pool_share_its_slots() {
    attach(2);
    holds(get(10, 5, 0), 10, 5, 0);
    holds(get(10, 5, 2), 10, 5, 2); // The same glyph id of another face: its own entry.
    holds(get(10, 5, 0), 10, 5, 0);
    TEST_ASSERT_EQUAL(2, source.reads);
    holds(get(11, 5, 2), 11, 5, 2); // Pool 0 is full: face 2's glyph 10 goes.
    holds(get(10, 5, 2), 10, 5, 2);
    TEST_ASSERT_EQUAL(4, source.reads);
    TEST_ASSERT_EQUAL(9, cache.slotBytes(0) - 3); // 9 rounded up to 12.
}
void test_refused_requests() {
    attach(2);
    TEST_ASSERT_NULL(get(10, 13)); // Larger than a slot.
    TEST_ASSERT_NULL(cache.get(3, key(10, 0), 5, load, nullptr)); // No such pool.
    TEST_ASSERT_NULL(cache.get(2, key(10, 0), 5, load, nullptr)); // A pool without slots.
    TEST_ASSERT_EQUAL(0, cache.slotBytes(2));
    TEST_ASSERT_EQUAL(0, source.reads);
    holds(get(10, 20, 1), 10, 20, 1); // The other face's own slot size.
    TEST_ASSERT_TRUE(cache.detach() == memory.data());
    TEST_ASSERT_NULL(get(10));
    TEST_ASSERT_NULL(cache.detach());
    const GlyphCache::Shape none[] = {{3, 0}}; // Slots of no size.
    TEST_ASSERT_FALSE(cache.attach(memory.data(), none, 1));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_a_glyph_is_read_once_and_kept);
    RUN_TEST(test_the_least_recently_used_slot_goes);
    RUN_TEST(test_one_slot_still_gives_every_glyph);
    RUN_TEST(test_a_failed_read_keeps_nothing);
    RUN_TEST(test_a_lookup_never_reads);
    RUN_TEST(test_the_bytes_after_a_glyph_are_zero);
    RUN_TEST(test_faces_of_a_pool_share_its_slots);
    RUN_TEST(test_refused_requests);
    return UNITY_END();
}
