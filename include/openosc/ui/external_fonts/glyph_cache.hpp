#pragma once
#include <cstddef>
#include <cstdint>

namespace openosc::fonts {
// Raw glyph bitmaps of external faces, kept in one memory block: pools of equal slots (a pool per
// glyph size, shared by every face of that size), the least recently used slot of a pool taken for a
// glyph not held. A glyph's bytes stay valid until its slot is taken again (LVGL's loader contract:
// until the next glyph).
class GlyphCache {
public:
    static constexpr unsigned MaxPools = 3;
    struct Shape { uint16_t slots, slotBytes; }; // A pool may have no slots.
    // Reads `bytes` of the glyph `key` names into `data`. False: not read (nothing is kept).
    using Load = bool (*)(void *context, uint32_t key, uint8_t *data, uint32_t bytes);
    static size_t bytes(const Shape *shapes, unsigned pools);
    // `memory`: bytes(shapes, pools) of it, 4-byte aligned. The cache then starts empty.
    bool attach(void *memory, const Shape *shapes, unsigned pools);
    void *detach(); // The memory given to attach(), now unused; null when none was.
    bool attached() const { return memory_ != nullptr; }
    void clear();
    // The bytes a slot of `pool` holds (0: none).
    uint16_t slotBytes(unsigned pool) const { return pool < poolCount_ ? pools_[pool].slotBytes : 0; }
    // The glyph's bytes, read through `load` into a slot when not held; without `load` only a lookup.
    const uint8_t *get(unsigned pool, uint32_t key, uint32_t bytes, Load load, void *context);
    uint32_t hits() const { return hits_; }
    uint32_t misses() const { return misses_; }
private:
    static constexpr uint32_t Empty = 0xffffffffU;
    struct Slot { uint32_t key, used; };
    struct Pool { Slot *slots; uint8_t *data; uint16_t count, slotBytes; };
    Pool pools_[MaxPools]{};
    unsigned poolCount_ = 0;
    void *memory_ = nullptr;
    uint32_t clock_ = 0, hits_ = 0, misses_ = 0;
};
} // namespace openosc::fonts
