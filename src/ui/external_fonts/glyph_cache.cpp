#include "openosc/ui/external_fonts/glyph_cache.hpp"

namespace openosc::fonts {
namespace {
size_t aligned(size_t bytes) { return (bytes + 3) & ~size_t(3); }
} // namespace
size_t GlyphCache::bytes(const Shape *shapes, unsigned pools) {
    size_t total = 0;
    for (unsigned i = 0; i < pools && i < MaxPools; ++i)
        total += shapes[i].slots * (sizeof(Slot) + aligned(shapes[i].slotBytes));
    return total;
}
bool GlyphCache::attach(void *memory, const Shape *shapes, unsigned pools) {
    if (!memory || (reinterpret_cast<uintptr_t>(memory) & 3) || !pools || pools > MaxPools) return false;
    auto *next = static_cast<uint8_t *>(memory);
    for (unsigned i = 0; i < pools; ++i) {
        if (shapes[i].slots && !shapes[i].slotBytes) return false;
        pools_[i].slots = reinterpret_cast<Slot *>(next);
        next += shapes[i].slots * sizeof(Slot);
        pools_[i].data = next;
        pools_[i].count = shapes[i].slots;
        pools_[i].slotBytes = shapes[i].slots ? uint16_t(aligned(shapes[i].slotBytes)) : 0;
        next += shapes[i].slots * pools_[i].slotBytes;
    }
    poolCount_ = pools;
    memory_ = memory;
    clear();
    return true;
}
void *GlyphCache::detach() {
    void *memory = memory_;
    memory_ = nullptr;
    poolCount_ = 0;
    return memory;
}
void GlyphCache::clear() {
    for (unsigned p = 0; p < poolCount_; ++p)
        for (unsigned i = 0; i < pools_[p].count; ++i) pools_[p].slots[i] = {Empty, 0};
    clock_ = hits_ = misses_ = 0;
}
const uint8_t *GlyphCache::get(unsigned pool, uint32_t key, uint32_t bytes, Load load, void *context) {
    if (!memory_ || pool >= poolCount_ || key == Empty) return nullptr;
    Pool &p = pools_[pool];
    if (!p.count || bytes > p.slotBytes) return nullptr;
    unsigned victim = 0;
    for (unsigned i = 0; i < p.count; ++i) {
        Slot &slot = p.slots[i];
        if (slot.key == key) {
            slot.used = ++clock_;
            ++hits_;
            return p.data + i * p.slotBytes;
        }
        const Slot &best = p.slots[victim]; // An empty slot first, else the least recently used.
        if (best.key != Empty && (slot.key == Empty || slot.used < best.used)) victim = i;
    }
    if (!load) return nullptr; // Only a lookup.
    ++misses_;
    uint8_t *data = p.data + victim * p.slotBytes;
    p.slots[victim].key = Empty; // Its bytes are being replaced.
    if (!load(context, key, data, bytes)) return nullptr;
    for (uint32_t i = bytes; i < p.slotBytes; ++i) data[i] = 0; // The RLE reader may look one byte ahead.
    p.slots[victim] = {key, ++clock_};
    return data;
}
} // namespace openosc::fonts
