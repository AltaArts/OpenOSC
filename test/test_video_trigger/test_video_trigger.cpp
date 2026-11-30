// The video trigger (TriggerType::Video, GitHub #82) on synthetic PAL and NTSC sync: negative sync
// tips at -60 codes, blanking at 0, picture at +30, fed point by point to TriggerQualifier.
#include "openosc/acquisition/trigger_qualifier.hpp"
#include "openosc/acquisition/sample_plan.hpp"
#include "openosc/acquisition/trigger_record.hpp"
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
// `frames` frames from line 1.0 of the first, after the previous frame's last 12 lines. The record
// starts `skip` points into that stream (a capture that began inside a pulse); hits count from the stream.
Run run(const Standard &s, VideoEvent event, unsigned line = 1, unsigned frames = 3, Rational rate = {Rate, 1}, uint32_t skip = 0) {
    TriggerSettings t;
    t.type = TriggerType::Video; t.edge = Edge::Falling; t.level = -30;
    t.videoStandard = s.lines == 525 ? VideoStandard::Ntsc : VideoStandard::Pal;
    t.videoEvent = event; t.videoLine = uint16_t(line);
    TriggerQualifier q(t, rate);
    const auto point = [&rate](double ns) { return uint32_t(std::ceil(ns * rate.value() / 1e9)); };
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
        if (i >= skip && q.feed(int16_t(tip ? -60 : i % 640 > 120 ? 30 : 0))) r.hits.push_back(skip + q.point());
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
// A record that starts inside the broad pulses of a vertical interval: its second or later broad pulse
// is no field start. Cut inside a pulse and inside a serration, for both standards; the next whole
// vertical interval still triggers.
void test_cut_vertical_interval() {
    for (const auto &s : {pal(), ntsc()}) {
        const bool isPal = s.lines == 625;
        const double first = isPal ? 1.0 : 4.0, next = isPal ? 313.5 : 266.5;
        for (const double into : {0.2, 0.45, 0.7, 1.2, 1.45, 1.7, 2.2}) { // Lines after the first broad pulse's start.
            const uint32_t skip = point(12 * s.lineNs + (first - 1 + into) * s.lineNs);
            const auto r = run(s, VideoEvent::AnyField, 1, 1, {Rate, 1}, skip);
            TEST_ASSERT_EQUAL_MESSAGE(1, r.hits.size(), isPal ? "PAL cut interval" : "NTSC cut interval");
            near(at(s, 0, next, Broad), r.hits[0]);
        }
    }
}
// Every event works from MinimumVideoRate (1 MS/s, also as a rational rate), where an equalizing pulse
// spans 2 or 3 points and is never a line sync; below it none triggers, rather than on a misread pulse.
void test_minimum_rate() {
    const auto s = pal(), n = ntsc();
    static_assert(TriggerSettings::MinimumVideoRate == 1000000, "The documented minimum");
    for (const Rational rate : {Rational{1000000, 1}, Rational{3000000, 3}}) {
        TEST_ASSERT_EQUAL(6, run(s, VideoEvent::AnyField, 1, 3, rate).hits.size());
        TEST_ASSERT_EQUAL(3, run(s, VideoEvent::Field1, 1, 3, rate).hits.size());
        TEST_ASSERT_EQUAL(3, run(s, VideoEvent::Field2, 1, 3, rate).hits.size());
        TEST_ASSERT_EQUAL(3 * (305 + 305) + 9, run(s, VideoEvent::AnyLine, 1, 3, rate).hits.size());
        TEST_ASSERT_EQUAL(3, run(s, VideoEvent::Line, 400, 3, rate).hits.size());
        TEST_ASSERT_EQUAL(3, run(n, VideoEvent::Field1, 1, 3, rate).hits.size());
        TEST_ASSERT_EQUAL(3, run(n, VideoEvent::Field2, 1, 3, rate).hits.size());
    }
    // 500 kS/s once took equalizing pulses for line syncs, 80 kS/s any one-point sync for a broad pulse.
    for (const Rational rate : {Rational{999999, 1}, Rational{500000, 1}, Rational{80000, 1}})
        for (const auto event : {VideoEvent::AnyField, VideoEvent::Field1, VideoEvent::Field2, VideoEvent::AnyLine, VideoEvent::Line}) {
            TEST_ASSERT_EQUAL(0, run(s, event, 100, 3, rate).hits.size());
            TEST_ASSERT_EQUAL(0, run(n, event, 100, 3, rate).hits.size());
        }
}
void test_late_line_from_timed_capture() {
    constexpr uint32_t Capacity = FrameMetadata::MaximumRing / 2; // Both channels on.
    constexpr uint32_t Depth = RecordBudget::Default / 2;
    constexpr uint32_t TimerRate = MaximumSampleRate;
    TriggerSettings settings;
    settings.type = TriggerType::Video;
    settings.mode = TriggerMode::Normal;
    settings.edge = Edge::Falling;
    settings.level = -30;
    settings.videoEvent = VideoEvent::Line;
    settings.videoLine = 200;
    SamplePlan plan;
    TEST_ASSERT_TRUE(SamplePlan::calculate(20000, Depth, TimerRate, Capacity, plan,
                                         SamplePlan::FullSpeedHeadroom, 1, Depth, settings.videoSearchMs(), Depth));
    TEST_ASSERT_EQUAL(Depth, plan.count);
    TEST_ASSERT_TRUE(plan.rate.value() >= TriggerSettings::MinimumVideoRate && plan.rate.value() < 50000000);

    const uint32_t history = SamplePlan::durationPoints(plan.rate, settings.videoSearchMs());
    const uint32_t captured = plan.count + history;
    TEST_ASSERT_TRUE(captured + SamplePlan::FullSpeedHeadroom <= Capacity);
    FrameMetadata metadata;
    metadata.samples = metadata.ring = captured;
    metadata.layout = Layout::Linear;
    metadata.channels[1].enabled = false;
    metadata.samplesPerSecond = plan.rate;
    std::vector<uint16_t> samples(captured, 0);
    const uint16_t *banks[4]{samples.data()};
    const FrameView ring(metadata, banks, captured);
    TEST_ASSERT_TRUE(ring.valid());

    // Begin after the first field start. The first line 200 is in the ring but cannot be qualified.
    // The next frame includes both its field start and line 200, well before the timer's event.
    const auto standard = pal();
    const double offsetNs = 7000000, frameNs = standard.lineNs * standard.lines;
    const auto index = [&](double ns) {
        return int32_t(std::ceil((ns - offsetNs) * plan.rate.value() / 1e9));
    };
    for (unsigned f = 0; f < 2; ++f) {
        for (const auto &pulse : standard.pulses) {
            const double start = f * frameNs + pulse.half * standard.lineNs / 2;
            const int32_t first = std::max<int32_t>(0, index(start));
            const int32_t end = std::min<int32_t>(captured, index(start + widthNs(pulse.kind)));
            if (first < end) std::fill(samples.begin() + first, samples.begin() + end, uint8_t(-60));
        }
    }
    const uint32_t expected = index(frameNs + (settings.videoLine - 1) * standard.lineNs + widthNs(Line));
    for (const uint16_t position : {uint16_t(0), uint16_t(250), uint16_t(1000)}) {
        settings.position = position;
        const uint32_t pre = (plan.count - 1) * settings.position / 1000;
        const uint32_t target = history + pre;
        TEST_ASSERT_TRUE(target - expected > plan.count / TriggerRecord::SlackDivisor);
        const auto frame = TriggerRecord::select(ring, settings, plan.count, target);
        TEST_ASSERT_TRUE(frame.valid() && frame.metadata().triggered);
        TEST_ASSERT_EQUAL(plan.count, frame.metadata().samples);
        TEST_ASSERT_EQUAL(pre, frame.metadata().triggerIndex);
        near(expected, frame.metadata().origin + frame.metadata().triggerIndex);
    }

    // A timed window with no video is retried until Auto's wait expires. A force still returns data.
    std::fill(samples.begin(), samples.end(), 0);
    TEST_ASSERT_FALSE(TriggerRecord::select(ring, settings, plan.count, history).valid());
    settings.mode = TriggerMode::Auto;
    TEST_ASSERT_FALSE(TriggerRecord::select(ring, settings, plan.count, history, false, false, false).valid());
    const auto automatic = TriggerRecord::select(ring, settings, plan.count, history);
    TEST_ASSERT_TRUE(automatic.valid() && !automatic.metadata().triggered);
    const auto forced = TriggerRecord::select(ring, settings, plan.count, history, true);
    TEST_ASSERT_TRUE(forced.valid() && !forced.metadata().triggered);

    // The ordinary gate can time out before the video wait expires, even without comparator edges.
    settings.videoEvent = VideoEvent::AnyLine;
    TEST_ASSERT_FALSE(TriggerRecord::select(ring, settings, plan.count, history, false, false, false).valid());
    TEST_ASSERT_TRUE(TriggerRecord::select(ring, settings, plan.count, history).valid());
}

void test_video_reserves_memory_at_full_depth() {
    constexpr uint32_t Capacity = FrameMetadata::MaximumRing / 2;
    constexpr uint32_t Depth = RecordBudget::Default / 2, HistoryMs = 64;
    SamplePlan small, large;
    TEST_ASSERT_TRUE(SamplePlan::calculate(20000, Depth, MaximumSampleRate, Capacity, small,
                                         SamplePlan::FullSpeedHeadroom, 1, Depth, HistoryMs, Depth));
    TEST_ASSERT_TRUE(SamplePlan::calculate(20000, Capacity, MaximumSampleRate, Capacity, large,
                                         SamplePlan::FullSpeedHeadroom, 1, Depth, HistoryMs, Depth));
    TEST_ASSERT_EQUAL(small.rate.value(), large.rate.value());
    TEST_ASSERT_TRUE(large.count >= Depth);
    TEST_ASSERT_TRUE(large.count + SamplePlan::durationPoints(large.rate, HistoryMs) + SamplePlan::FullSpeedHeadroom <= Capacity);
    TEST_ASSERT_TRUE(SamplePlan::calculate(10000000, Capacity, MaximumSampleRate, Capacity, large,
                                         SamplePlan::FullSpeedHeadroom, 1, 0, HistoryMs, Depth));
    TEST_ASSERT_TRUE(large.count >= large.rate.value() * .1);
}

int main(int, char **) {
    UNITY_BEGIN();
    RUN_TEST(test_pal_fields);
    RUN_TEST(test_pal_lines);
    RUN_TEST(test_line_rate_off_nominal);
    RUN_TEST(test_ntsc);
    RUN_TEST(test_cut_vertical_interval);
    RUN_TEST(test_minimum_rate);
    RUN_TEST(test_late_line_from_timed_capture);
    RUN_TEST(test_video_reserves_memory_at_full_depth);
    return UNITY_END();
}
