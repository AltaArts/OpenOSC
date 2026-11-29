#pragma once
#include "openosc/companion/protocol.hpp"

namespace openosc::companion {
// The module's 8N2 bytes (noninverted on PA13) in samples taken four times a bit, from the high byte
// of GPIOA IDR: a ring the sampling DMA fills, read as its parts complete. A byte straddling the
// ring's completed part is taken up again with the next part.
class UartSamples {
public:
    static constexpr unsigned PerBit = 4;
    static constexpr unsigned Center = PerBit / 2;
    static constexpr unsigned FirstStop = 9 * PerBit + Center;
    static constexpr unsigned LastStop = FirstStop + (StopBits - 1) * PerBit;
    static constexpr unsigned CharacterSamples = CharacterBits * PerBit;
    void reset() { at_ = 1; wire_.reset(); }
    // Samples [0, until) of the stream are in `ring` (`mask` + 1 bytes, a power of two, the stream's
    // last mask + 1 samples). True once a frame decodes into `reply`.
    bool advance(const uint8_t *ring, uint32_t mask, uint32_t until, uint8_t pin, Frame &reply) {
        const auto high = [&](uint32_t i) { return (ring[i & mask] & pin) != 0; };
        const uint32_t highWord = 0x01010101U * pin;
        while (at_ + LastStop < until) {
            if (mask >= 3 && !(at_ & 3U) && at_ + LastStop + 3 < until) {
                uint32_t samples;
                std::memcpy(&samples, ring + (at_ & mask), sizeof samples);
                if ((samples & highWord) == highWord) { at_ += 4; continue; }
            }
            if (!high(at_ - 1) || high(at_) || high(at_ + Center)) { ++at_; continue; }
            if (!(high(at_ + FirstStop) && high(at_ + LastStop))) { wire_.reset(); ++at_; continue; }
            uint8_t byte = 0;
            for (unsigned bit = 0; bit < 8; ++bit)
                if (high(at_ + (1 + bit) * PerBit + Center)) byte |= uint8_t(1u << bit);
            at_ += FirstStop + 1; // Look again before the next byte, even with clock skew.
            if (wire_.feed(byte, reply)) return true;
        }
        return false;
    }
private:
    uint32_t at_ = 1;
    Wire wire_;
};
// The timers' kernel clock for a speed: whole ticks a sample, at least MinTicks (the sampling DMA's
// own pace). PLL3_R first (the clock of the earlier speeds), then CLKP.
struct UartClock {
    enum class Source : uint8_t { None, Pll3, Clkp };
    static constexpr unsigned MinTicks = 4;
    static bool fits(uint32_t clockHz, unsigned baud) {
        const uint64_t rate = uint64_t(baud) * UartSamples::PerBit;
        return rate && clockHz >= rate * MinTicks && clockHz % rate == 0;
    }
    static Source choose(unsigned baud, uint32_t pll3Hz, uint32_t clkpHz) {
        return fits(pll3Hz, baud) ? Source::Pll3 : fits(clkpHz, baud) ? Source::Clkp : Source::None;
    }
};
// The bits the instrument sends, one ODR value each (`high` with PA14 up): 8N2 with every level
// inverted for the module (idle and stop low, start high). In place: `room` bytes hold the bits from
// their start and the encoded bytes at their end. Byte i is read before its bits are written, at
// room - n + i, and the bits before it end at CharacterBits * i. That stays at or before the read for
// every i < n while CharacterBits * n <= room (then (CharacterBits - 1) * (n - 1) < room - n).
struct UartBits {
    static constexpr unsigned capacity(size_t room) { return unsigned(room / CharacterBits); }
    static unsigned expand(const uint8_t *encoded, unsigned bytes, uint8_t low, uint8_t high, uint8_t *bits) {
        unsigned used = 0;
        for (unsigned i = 0; i < bytes; ++i) {
            const uint8_t value = encoded[i];
            bits[used++] = high;
            for (unsigned j = 0; j < 8; ++j) bits[used++] = (value & (1u << j)) ? low : high;
            for (unsigned j = 0; j < StopBits; ++j) bits[used++] = low;
        }
        return used;
    }
};
} // namespace openosc::companion
