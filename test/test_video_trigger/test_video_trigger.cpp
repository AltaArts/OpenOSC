// The video trigger (TriggerType::Video, GitHub #82) on synthetic PAL and NTSC sync: negative sync
// tips at -60 codes, blanking at 0, picture at +30, fed point by point to TriggerQualifier.
#include "openosc/acquisition/trigger_qualifier.hpp"
#include <cmath>
#include <vector>
#include <unity.h>

using namespace openosc;
using namespace openosc::scope;

namespace {
constexpr uint32_t Rate = 10000000; // 0.1 us a point.
enum Kind { Eq, Line, Broad };
struct Pulse { double half; Kind kind; }; // Leading edge in half lines from the frame's line 1.0.
struct Standard { double lineNs; unsigned lines; std::vector<Pulse> pulses; };

// PAL: field 1 broad 1.0-3.0, field 2 broad 313.5-315.5; NTSC: field 1 broad 4.0-6.5, field 2 266.5-269.0.
Standard pal() {
    Standard s{64000, 625, {}};
    auto add = [&](double from, double to, Kind k, double step) { for (double l = from; l <= to + 1e-9; l += step) s.pulses.push_back({2 * (l - 1), k}); };
    add(1.0, 3.0, Broad, .5); add(3.5, 5.5, Eq, .5); add(6, 310, Line, 1);
    add(311, 313, Eq, .5); add(313.5, 315.5, Broad, .5); add(316, 318, Eq, .5); add(319, 623, Line, 1);
    add(623.5, 625.5, Eq, .5);
    return s;
}
Standard ntsc() {
    Standard s{63556, 525, {}};
    auto add = [&](double from, double to, Kind k, double step) { for (double l = from; l <= to + 1e-9; l += step) s.pulses.push_back({2 * (l - 1), k}); };
    add(1.0, 3.5, Eq, .5); add(4, 6.5, Broad, .5); add(7, 9.5, Eq, .5); add(10, 263, Line, 1);
    add(263.5, 266, Eq, .5); add(266.5, 269, Broad, .5); add(269.5, 272, Eq, .5); add(273, 525, Line, 1);
    return s;
}
double widthNs(Kind k) { return k == Eq ? 2350 : k == Line ? 4700 : 27300; }
uint32_t point(double ns) { return uint32_t(std::ceil(ns * Rate / 1e9)); }

struct Run { std::vector<uint32_t> hits; uint32_t frames; };
// `frames` frames from line 1.0 of the first, after the previous frame's last 12 lines.
Run run(const Standard &s, VideoEvent event, unsigned line = 1, unsigned frames = 3, uint32_t rate = Rate) {
    TriggerSettings t;
    t.type = TriggerType::Video; t.edge = Edge::Falling; t.level = -30;
    t.videoStandard = s.lines == 525 ? VideoStandard::Ntsc : VideoStandard::Pal;
    t.videoEvent = event; t.videoLine = uint16_t(line);
    TriggerQualifier q(t, Rational{rate, 1});
    const auto point = [rate](double ns) { return uint32_t(std::ceil(ns * rate / 1e9)); };
    const double frameNs = s.lineNs * s.lines, lead = 12 * s.lineNs;
    std::vector<std::pair<uint32_t, uint32_t>> tips;
    for (int f = -1; f < int(frames); ++f)
        for (const auto &p : s.pulses) {
            if (f < 0 && p.half <= 2 * (s.lines - 12)) continue;
            const double at = lead + f * frameNs + p.half * s.lineNs / 2;
            tips.push_back({point(at), point(at + widthNs(p.kind))});
        }
    Run r{{}, frames};
    const uint32_t total = point(lead + frames * frameNs);
    size_t k = 0;
    for (uint32_t i = 0; i < total; ++i) {
        while (k < tips.size() && tips[k].second <= i) ++k;
        const bool tip = k < tips.size() && i >= tips[k].first && i < tips[k].second;
        if (q.feed(int16_t(tip ? -60 : i % 640 > 120 ? 30 : 0))) r.hits.push_back(q.point());
    }
    return r;
}
// The trigger point: the trailing edge of the pulse of `kind` starting at `line`.
uint32_t at(const Standard &s, unsigned frame, double line, Kind kind) {
    return point(12 * s.lineNs + frame * s.lineNs * s.lines + (line - 1) * s.lineNs + widthNs(kind));
}
Kind kindAt(const Standard &s, double line) {
    for (const auto &p : s.pulses) if (std::fabs(p.half - 2 * (line - 1)) < 1e-6) return p.kind;
    return Line;
}
void near(uint32_t expected, uint32_t actual) { TEST_ASSERT_UINT32_WITHIN(1, expected, actual); }
} // namespace

void setUp() {}
void tearDown() {}

void test_pal_fields() {
    const auto s = pal();
    const auto any = run(s, VideoEvent::AnyField);
    TEST_ASSERT_EQUAL(6, any.hits.size());
    const auto f1 = run(s, VideoEvent::Field1), f2 = run(s, VideoEvent::Field2);
    TEST_ASSERT_EQUAL(3, f1.hits.size()); TEST_ASSERT_EQUAL(3, f2.hits.size());
    for (unsigned f = 0; f < 3; ++f) { near(at(s, f, 1.0, Broad), f1.hits[f]); near(at(s, f, 313.5, Broad), f2.hits[f]); }
}
void test_pal_lines() {
    const auto s = pal();
    TEST_ASSERT_EQUAL(3 * (305 + 305) + 9, run(s, VideoEvent::AnyLine).hits.size()); // + the lead-in: lines 615-623.
    for (const unsigned line : {1u, 6u, 100u, 313u, 400u, 623u}) {
        const auto r = run(s, VideoEvent::Line, line);
        // Line 1 and 313 start with a broad/equalizing pulse, the rest with a line sync; one a frame.
        TEST_ASSERT_EQUAL_MESSAGE(3, r.hits.size(), "PAL line");
        for (unsigned f = 0; f < 3; ++f) near(at(s, f, line, kindAt(s, line)), r.hits[f]);
    }
}
// A source whose lines run 1 % long or short still triggers on the counted line.
void test_line_rate_off_nominal() {
    for (const double scale : {1.01, 0.99}) {
        auto s = pal();
        s.lineNs *= scale;
        for (const unsigned line : {300u, 600u}) {
            const auto r = run(s, VideoEvent::Line, line);
            TEST_ASSERT_EQUAL_MESSAGE(3, r.hits.size(), "off-nominal line");
            for (unsigned f = 0; f < 3; ++f) near(at(s, f, line, Line), r.hits[f]);
        }
    }
}
void test_ntsc() {
    const auto s = ntsc();
    const auto f1 = run(s, VideoEvent::Field1), f2 = run(s, VideoEvent::Field2);
    TEST_ASSERT_EQUAL(3, f1.hits.size()); TEST_ASSERT_EQUAL(3, f2.hits.size());
    for (unsigned f = 0; f < 3; ++f) { near(at(s, f, 4.0, Broad), f1.hits[f]); near(at(s, f, 266.5, Broad), f2.hits[f]); }
    for (const unsigned line : {10u, 100u, 263u, 300u, 525u}) {
        const auto r = run(s, VideoEvent::Line, line);
        TEST_ASSERT_EQUAL_MESSAGE(3, r.hits.size(), "NTSC line");
        for (unsigned f = 0; f < 3; ++f) near(at(s, f, line, kindAt(s, line)), r.hits[f]);
    }
    const auto two = run(s, VideoEvent::Line, 2); // From the previous frame's field 2: frames 2 and 3 only.
    TEST_ASSERT_EQUAL(2, two.hits.size());
    near(at(s, 1, 2, Eq), two.hits[0]);
}
// At 1 MS/s an equalizing pulse spans 2 or 3 points: never a line sync, so field parity holds.
void test_slow_rate() {
    const auto s = pal();
    for (const auto event : {VideoEvent::Field1, VideoEvent::Field2}) TEST_ASSERT_EQUAL(3, run(s, event, 1, 3, 1000000).hits.size());
    // Below 1 MS/s the field is not told: Field 1 and 2 stay silent rather than firing on the wrong one.
    for (const auto event : {VideoEvent::Field1, VideoEvent::Field2}) TEST_ASSERT_EQUAL(0, run(s, event, 1, 3, 500000).hits.size());
    TEST_ASSERT_EQUAL(6, run(s, VideoEvent::AnyField, 1, 3, 500000).hits.size());
}
int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_pal_fields);
    RUN_TEST(test_pal_lines);
    RUN_TEST(test_line_rate_off_nominal);
    RUN_TEST(test_ntsc);
    RUN_TEST(test_slow_rate);
    return UNITY_END();
}
