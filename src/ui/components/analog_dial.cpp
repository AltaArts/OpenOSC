#include "openosc/ui/components/analog_dial.hpp"
#include "openosc/i18n/text.hpp"
#include "openosc/i18n/utf8.hpp"
#include "openosc/ui/components/elements.hpp"
#include "openosc/ui/format/meter.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace openosc::ui {
namespace {
constexpr float Degree = 3.14159265f / 180;
}
lv_obj_t *AnalogDial::create(lv_obj_t *parent) {
    object_ = lv_obj_create(parent);
    lv_obj_remove_style_all(object_);
    lv_obj_set_scrollable(object_, false);
    lv_obj_add_event_cb(object_, draw, LV_EVENT_DRAW_MAIN, this);
    lv_obj_add_event_cb(object_, [](lv_event_t *event) {
        auto &self = *static_cast<AnalogDial *>(lv_event_get_user_data(event));
        self.object_ = self.hold_ = nullptr; // HOLD's label goes with the screen's root, as the dial.
    }, LV_EVENT_DELETE, this);
    lv_obj_set_hidden(object_, true);
    // After the dial: drawn over its top edge, where the function sign's row is.
    hold_ = Elements::label(parent, "HOLD", 0, 0);
    lv_obj_set_size(hold_, LV_SIZE_CONTENT, Elements::font(HoldFont)->line_height);
    lv_obj_set_style_text_font(hold_, Elements::font(HoldFont), 0);
    lv_obj_set_hidden(hold_, true);
    decimals_ = 256;
    marking_[0] = 0;
    scale(255, "");
    motion_.reset();
    drawn_ = 0;
    return object_;
}
void AnalogDial::place(int x, int y, int width, int height) {
    lv_obj_set_pos(object_, x, y);
    lv_obj_set_size(object_, width, height);
}
void AnalogDial::visible(bool value) {
    if (!object_) return;
    if (value != shown()) {
        lv_obj_set_hidden(object_, !value);
        // Shown again, the needle rises from rest as on switching a meter on; hidden, it stops.
        motion_.reset();
        drawn_ = 0;
    }
    showHold();
}
void AnalogDial::holdPlace(int x, int y) {
    if (hold_ && (lv_obj_get_style_x(hold_, LV_PART_MAIN) != x || lv_obj_get_style_y(hold_, LV_PART_MAIN) != y)) lv_obj_set_pos(hold_, x, y);
}
void AnalogDial::showHold() {
    if (!hold_) return;
    Elements::textColor(hold_, look_.palette.alert);
    const bool hidden = !(shown() && held_);
    if (lv_obj_is_hidden(hold_) != hidden) lv_obj_set_hidden(hold_, hidden);
}
void AnalogDial::palette(const MeterLook &look) {
    if (look == look_) return;
    look_ = look;
    measure(); // The numbers' font may have changed.
    if (object_) lv_obj_invalidate(object_);
    showHold(); // Its alert colour.
}
void AnalogDial::reading(const dmm::BarReading &value, bool held, bool reposition) {
    const auto state = value.status == DataStatus::Ok ? State::Live
                       : value.status == DataStatus::Overload ? State::Overload
                       : value.status == DataStatus::Stale ? State::Stale : State::NoData;
    // Stale readings carry no counts: the frozen needle keeps its polarity.
    const bool negative = state == State::Stale ? negative_ : state != State::NoData && value.counts < 0;
    // The coordinates of the old needle have a different meaning on the new temperature band.
    if (state == State::Live && reposition) {
        motion_.reset(value.fraction());
        drawn_ = motion_.position();
        if (shown()) lv_obj_invalidate(object_);
    } else if (state == State::Live || state == State::Overload)
        motion_.target(state == State::Overload ? NeedleMotion::High : value.fraction());
    else if (state == State::NoData) motion_.target(0); // Stale keeps the last position.
    const char *caption = MeterText::caption(value.status);
    const bool alert = MeterText::alert(value.status);
    if (state != state_ || negative != negative_ || held != held_ || caption != caption_ || alert != alert_) {
        state_ = state; negative_ = negative; held_ = held; caption_ = caption; alert_ = alert;
        if (shown()) lv_obj_invalidate(object_); // Colours and captions change.
        showHold();
    }
}
bool AnalogDial::scale(unsigned decimals, const char *unit, dmm::CountScale counts) {
    char legend[sizeof legend_];
    const bool known = decimals <= 6;
    utf8::copy(legend, sizeof legend, known ? unit : tr(TextId::DialThousandCounts));
    if (decimals == decimals_ && counts == counts_ && !std::strcmp(legend, legend_)) return false;
    decimals_ = decimals;
    counts_ = counts;
    std::memcpy(legend_, legend, sizeof legend_);
    // The labelled ticks in display units (MeterText::scaleNumber, shared with the bar); unknown
    // decimals: thousands of counts.
    const int major = counts_.major;
    for (int i = 0; i < counts_.labels(); ++i)
        MeterText::scaleNumber(known ? counts_.tickValue(i * major) : i * major, known ? decimals : 0, labels_[i], sizeof labels_[i]);
    measure();
    if (shown()) lv_obj_invalidate(object_);
    return true;
}
void AnalogDial::marking(const char *text, uint32_t color) {
    if (!std::strcmp(text, marking_) && color == markingColor_) return;
    std::snprintf(marking_, sizeof marking_, "%s", text);
    markingColor_ = color;
    if (shown()) lv_obj_invalidate(object_);
}
void AnalogDial::range(const char *mode, uint32_t modeColor, const char *range, uint32_t rangeColor, const char *relative) {
    if (!relative) relative = "";
    if (!std::strcmp(mode, mode_) && !std::strcmp(range, range_) && !std::strcmp(relative, relative_) &&
        modeColor == modeColor_ && rangeColor == rangeColor_) return;
    std::snprintf(mode_, sizeof mode_, "%s", mode);
    std::snprintf(range_, sizeof range_, "%s", range);
    std::snprintf(relative_, sizeof relative_, "%s", relative);
    modeColor_ = modeColor; rangeColor_ = rangeColor;
    if (shown()) lv_obj_invalidate(object_);
}
lv_area_t AnalogDial::markingArea() const {
    lv_area_t area;
    lv_obj_get_coords(object_, &area);
    lv_point_t size;
    lv_text_get_size(&size, marking_, look_.text(MeterRole::Secondary, MarkingFont), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return {area.x2 - size.x + 1, area.y1 + markingY_, area.x2, area.y1 + markingY_ + MarkingHeight - 1};
}
void AnalogDial::measure() {
    const lv_font_t *font = look_.text(MeterRole::ScaleNumbers, 12);
    for (int i = 0; i < counts_.labels() && i < dmm::MaxScaleLabels; ++i) {
        auto &e = extents_[i];
        lv_point_t size;
        lv_text_get_size(&size, labels_[i], font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        e = Extent{uint8_t(size.x)};
        int32_t pen = 0, x1 = INT32_MAX, y1 = INT32_MAX, x2 = INT32_MIN, y2 = INT32_MIN;
        for (const char *c = labels_[i]; *c; ++c) { // The labels are ASCII: digits, '.', '-', 'k'.
            lv_font_glyph_dsc_t g;
            if (!lv_font_get_glyph_dsc(font, &g, uint8_t(*c), uint8_t(c[1]))) continue;
            if (g.box_w && g.box_h) { // As lv_draw_label places a letter.
                const int32_t left = pen + g.ofs_x, top = font->line_height - font->base_line - g.box_h - g.ofs_y;
                x1 = std::min(x1, left); x2 = std::max(x2, left + int32_t(g.box_w) - 1);
                y1 = std::min(y1, top); y2 = std::max(y2, top + int32_t(g.box_h) - 1);
            }
            pen += g.adv_w;
        }
        if (x1 <= x2) { e.x1 = int8_t(x1); e.y1 = int8_t(y1); e.x2 = int8_t(x2); e.y2 = int8_t(y2); }
    }
}
float AnalogDial::clearRadius() const {
    // The arc's stroke, the overload zone's (4 px) and the needle's pointed tip at radius + 2.
    const float reach = std::max({look_.arcWidth / 2.f, 2.f, 2.f + 1.f});
    return geometry().radius + reach + LabelGap;
}
// Where it always was (centred LabelOffset past the arc) while that is clear; otherwise outward along
// its radius by its own half extents, kept inside the face and lifted off the arc's circle there.
[[gnu::noinline]] lv_area_t AnalogDial::numberArea(int major, const lv_area_t &face) const {
    const auto &e = extents_[std::clamp(major, 0, dmm::MaxScaleLabels - 1)];
    const auto g = geometry();
    const float a = angle(float(major * counts_.major) / counts_.ticks()) * Degree, s = std::sin(a), c = std::cos(a);
    const float clear = clearRadius();
    // The ink at a box's top left (x, y) lies inside the face (1 px margin) and `away` from the pivot.
    const auto fits = [&](int32_t x, int32_t y, float away) {
        const float l = float(x + e.x1), r = float(x + e.x2 + 1), t = float(y + e.y1), b = float(y + e.y2 + 1);
        const float dx = std::max({l - g.px, g.px - r, 0.f}), dy = std::max({t - g.py, g.py - b, 0.f});
        return dx * dx + dy * dy >= away * away && x + e.x1 > face.x1 && x + e.x2 < face.x2 && y + e.y1 > face.y1;
    };
    const auto box = [&](int32_t x, int32_t y) {
        const int height = look_.text(MeterRole::ScaleNumbers, 12)->line_height;
        return lv_area_t{x, y, x + e.width - 1, y + height - 1};
    };
    const float r = g.radius + LabelOffset; // The legacy place: its line box centred there, 7 px above.
    const int32_t legacyX = int32_t(std::lround(g.px + s * r)) - e.width / 2, legacyY = int32_t(std::lround(g.py - c * r)) - 7;
    // Kept there while its ink touches nothing (1 px apart); a new place keeps the whole LabelGap.
    if (fits(legacyX, legacyY, clear - (LabelGap - 1)) || e.x1 > e.x2) return box(legacyX, legacyY);
    // The ink's centre on the radius, far enough out that its nearest corner clears the circle.
    const float hw = (e.x2 - e.x1 + 1) / 2.f, hh = (e.y2 - e.y1 + 1) / 2.f;
    const float d = clear + hw * std::fabs(s) + hh * std::fabs(c);
    int32_t x = int32_t(std::lround(g.px + s * d - hw)) - e.x1, y = int32_t(std::lround(g.py - c * d - hh)) - e.y1;
    x = std::clamp(x, face.x1 + 1 - e.x1, std::max(face.x1 + 1 - e.x1, face.x2 - 1 - e.x2)); // Inside the face.
    // Rounded, or clamped towards the pivot: lifted until its ink clears the circle (never above the face).
    while (!fits(x, y, clear) && y + e.y1 > face.y1 + 1) --y;
    return box(x, y);
}
lv_area_t AnalogDial::numberInk(int major, const lv_area_t &face) const {
    const auto &e = extents_[std::clamp(major, 0, dmm::MaxScaleLabels - 1)];
    const auto b = numberArea(major, face);
    return {b.x1 + e.x1, b.y1 + e.y1, b.x1 + e.x2, b.y1 + e.y2};
}
AnalogDial::Geometry AnalogDial::geometry() const {
    lv_area_t area;
    lv_obj_get_coords(object_, &area);
    const float half = float(lv_area_get_width(&area) - 1) / 2;
    // On whole pixels, as LVGL draws the arc (its centre and radius are integers): the ticks, the
    // numbers and the needle on the same circle, not up to a pixel off it.
    const float radius = std::floor(std::max(10.f, (half - SideMargin) / std::sin(HalfAngle * Degree)));
    return {std::round(float(area.x1) + half), std::round(float(area.y1) + TopMargin + radius), radius};
}
float AnalogDial::needleTip(float fraction) const {
    const float stroke = fraction > 1 ? std::max(float(look_.arcWidth), 4.f) : float(look_.arcWidth); // The overload zone: 4 px.
    return geometry().radius - stroke - NeedleClear; // LVGL's arc: `radius` its outer edge, the width inside.
}
lv_area_t AnalogDial::needleArea(float fraction) const {
    const auto g = geometry();
    const float a = angle(fraction) * Degree, s = std::sin(a), c = std::cos(a);
    lv_area_t object;
    lv_obj_get_coords(object_, &object);
    // From its tail (the body's start, or the face's bottom edge where it enters) to the tip.
    const float tip = needleTip(fraction), along = (g.py - float(object.y2 + 1)) / std::max(c, .05f);
    const float tail = std::max(tip - NeedleTip - NeedleLength, along);
    const float tipX = g.px + s * tip, tipY = g.py - c * tip;
    const float baseX = g.px + s * tail, baseY = std::min(float(object.y2), g.py - c * tail);
    const int margin = look_.needleWidth / 2 + 2;
    return {int32_t(std::floor(std::min(tipX, baseX))) - margin, int32_t(std::floor(std::min(tipY, baseY))) - margin,
            int32_t(std::ceil(std::max(tipX, baseX))) + margin, std::min<int32_t>(object.y2, int32_t(std::ceil(baseY)) + margin)};
}
bool AnalogDial::service(uint32_t now) {
    if (!shown()) return false;
    const bool moved = motion_.step(now);
    const float position = motion_.position();
    if (position == drawn_ || (!moved && !motion_.settled())) return false;
    if (!motion_.settled() && uint32_t(now - drawnAt_) < FrameMs) return false;
    const lv_area_t old = needleArea(drawn_), next = needleArea(position);
    lv_area_t both = {std::min(old.x1, next.x1), std::min(old.y1, next.y1), std::max(old.x2, next.x2), std::max(old.y2, next.y2)};
    lv_obj_invalidate_area(object_, &both);
    drawn_ = position;
    drawnAt_ = now;
    return true;
}
void AnalogDial::draw(lv_event_t *event) {
    auto &self = *static_cast<AnalogDial *>(lv_event_get_user_data(event));
    self.paint(lv_event_get_layer(event));
}
void AnalogDial::paint(lv_layer_t *layer) const {
    lv_area_t area;
    lv_obj_get_coords(object_, &area);
    const auto g = geometry();
    const bool live = state_ == State::Live || state_ == State::Overload;
    // Live: each part in its own colour; no live reading: all of the scale muted, as before.
    const auto part = [&](MeterRole role) { return lv_color_hex(live ? look_.color(role) : look_.palette.muted); };
    const auto scale = part(MeterRole::ScaleNumbers);
    lv_draw_rect_dsc_t face;
    lv_draw_rect_dsc_init(&face);
    face.bg_color = lv_color_hex(look_.color(MeterRole::Background));
    lv_draw_rect(layer, &face, &area);
    // The arc, its overload zone past full scale, the ticks and the numbers.
    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init(&arc);
    arc.center = {int32_t(std::lround(g.px)), int32_t(std::lround(g.py))};
    arc.radius = uint16_t(g.radius);
    arc.width = look_.arcWidth; arc.color = part(MeterRole::Arc);
    arc.start_angle = 270 - HalfAngle; arc.end_angle = 270 + HalfAngle;
    lv_draw_arc(layer, &arc);
    // Its left end ArcLead degrees past the zero tick, so it meets the thick tick's whole width: LVGL's
    // arc takes whole degrees, so a stroke along the arc's middle from there to the zero tick.
    {
        const float middle = g.radius - look_.arcWidth / 2.f;
        const auto on = [&](float degrees) {
            const float a = degrees * Degree;
            return lv_point_precise_t{lv_value_precise_t(std::lround(g.px + std::sin(a) * middle)),
                                      lv_value_precise_t(std::lround(g.py - std::cos(a) * middle))};
        };
        lv_draw_line_dsc_t lead;
        lv_draw_line_dsc_init(&lead);
        lead.color = arc.color; lead.width = look_.arcWidth;
        lead.p1 = on(angle(0) - ArcLead); lead.p2 = on(angle(0) + ArcLead); // Into the arc: no seam.
        lv_draw_line(layer, &lead);
    }
    arc.width = 4; arc.color = lv_color_hex(look_.palette.alert);
    arc.start_angle = 270 + HalfAngle; arc.end_angle = 270 + angle(NeedleMotion::High);
    lv_draw_arc(layer, &arc);
    lv_draw_line_dsc_t tick;
    lv_draw_line_dsc_init(&tick);
    tick.color = part(MeterRole::Ticks);
    lv_draw_label_dsc_t number;
    lv_draw_label_dsc_init(&number);
    number.font = look_.text(MeterRole::ScaleNumbers, 12); number.color = scale; number.align = LV_TEXT_ALIGN_CENTER;
    // A needle frame redraws a thin strip: what lies outside it is not even queued.
    const lv_area_t &clip = layer->_clip_area;
    const auto hits = [&](float x1, float y1, float x2, float y2, float pad) {
        return std::min(x1, x2) - pad <= clip.x2 && std::max(x1, x2) + pad >= clip.x1 &&
               std::min(y1, y2) - pad <= clip.y2 && std::max(y1, y2) + pad >= clip.y1;
    };
    const int ticks = counts_.ticks(), step = counts_.major;
    for (int i = 0; i <= ticks; ++i) {
        const bool major = i % step == 0;
        const float a = angle(float(i) / ticks) * Degree, s = std::sin(a), c = std::cos(a);
        // From inside the arc's outer edge (LVGL's arc: `radius` its outer edge), rounded (integer
        // coordinates: a cast would floor them, up to a pixel past the arc), never out of the stroke.
        const float outer = g.radius - 1, inner = g.radius - (major ? 9 : 5);
        tick.width = look_.tickWidth + (major ? 1 : 0);
        tick.p1 = {lv_value_precise_t(std::lround(g.px + s * outer)), lv_value_precise_t(std::lround(g.py - c * outer))};
        tick.p2 = {lv_value_precise_t(std::lround(g.px + s * inner)), lv_value_precise_t(std::lround(g.py - c * inner))};
        if (hits(tick.p1.x, tick.p1.y, tick.p2.x, tick.p2.y, tick.width + 1)) lv_draw_line(layer, &tick);
        if (!major) continue;
        const lv_area_t box = numberArea(i / step, area);
        if (!hits(box.x1, box.y1, box.x2, box.y2, 0)) continue;
        number.text = labels_[i / step]; number.text_local = 1;
        lv_draw_label(layer, &number, &box);
    }
    // The unit of the numbers, under the top of the arc.
    lv_draw_label_dsc_t unit;
    lv_draw_label_dsc_init(&unit);
    unit.font = look_.text(MeterRole::ScaleNumbers, 14); unit.color = scale; unit.align = LV_TEXT_ALIGN_CENTER;
    unit.text = legend_; unit.text_local = 1;
    const int centre = int(std::lround(g.px)), below = int(std::lround(g.py - g.radius)) + 14;
    const lv_area_t legendBox = {centre - 60, below, centre + 60, below + 16};
    lv_draw_label(layer, &unit, &legendBox);
    // Under the unit: the range mode, then the range, centred as one row; the REL reference under them.
    if (*mode_ || *range_ || *relative_) {
        const lv_font_t *modeFont = look_.text(MeterRole::Mode, RangeFont), *rangeFont = look_.text(MeterRole::Range, RangeFont);
        const auto width = [](const char *text, const lv_font_t *font) {
            if (!*text) return 0;
            lv_point_t size;
            lv_text_get_size(&size, text, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
            return int(size.x);
        };
        const int modeWidth = width(mode_, modeFont), rangeWidth = width(range_, rangeFont);
        const int total = modeWidth + rangeWidth + (modeWidth && rangeWidth ? RangeGap : 0);
        const int top = below + 17;
        int x = centre - total / 2;
        lv_draw_label_dsc_t text;
        lv_draw_label_dsc_init(&text);
        text.text_local = 1;
        if (modeWidth) {
            text.font = modeFont; text.color = live ? lv_color_hex(modeColor_) : lv_color_hex(look_.palette.muted); text.text = mode_;
            const lv_area_t box = {x, top, x + modeWidth - 1, top + RangeHeight - 1};
            lv_draw_label(layer, &text, &box);
            x += modeWidth + RangeGap;
        }
        if (rangeWidth) {
            text.font = rangeFont; text.color = live ? lv_color_hex(rangeColor_) : lv_color_hex(look_.palette.muted); text.text = range_;
            const lv_area_t box = {x, top, x + rangeWidth - 1, top + RangeHeight - 1};
            lv_draw_label(layer, &text, &box);
        }
        if (const int relativeWidth = width(relative_, rangeFont)) {
            const int y = modeWidth || rangeWidth ? top + RangeHeight : top, left = centre - relativeWidth / 2;
            text.font = rangeFont; text.color = live ? lv_color_hex(rangeColor_) : lv_color_hex(look_.palette.muted); text.text = relative_;
            const lv_area_t box = {left, y, left + relativeWidth - 1, y + RangeHeight - 1};
            lv_draw_label(layer, &text, &box);
        }
    }
    // The marking (jacks, RMS) in the top right corner.
    if (*marking_) {
        lv_draw_label_dsc_t mark;
        lv_draw_label_dsc_init(&mark);
        mark.font = look_.text(MeterRole::Secondary, MarkingFont); mark.color = lv_color_hex(markingColor_);
        mark.align = LV_TEXT_ALIGN_RIGHT; mark.text = marking_; mark.text_local = 1;
        const lv_area_t box = {area.x1 + lv_area_get_width(&area) / 2, area.y1 + markingY_, area.x2, area.y1 + markingY_ + MarkingHeight - 1};
        lv_draw_label(layer, &mark, &box);
    }
    // Bottom left, in reading order: the polarity, then the state (OL, HOLD...) after it.
    const char *caption = this->caption();
    lv_draw_label_dsc_t text;
    lv_draw_label_dsc_init(&text);
    const int signLeft = area.x1 + SignX;
    if (negative_) {
        text.font = Elements::font(24); text.text = "\xe2\x88\x92"; text.color = lv_color_hex(look_.color(MeterRole::Needle)); // − U+2212
        const lv_area_t sign = {signLeft, area.y2 - 26, signLeft + SignWidth - 1, area.y2};
        lv_draw_label(layer, &text, &sign);
    }
    text.font = Elements::font(14);
    text.color = lv_color_hex(captionAlert() ? look_.palette.alert : look_.palette.muted);
    text.text = caption; text.text_local = 1;
    const int captionLeft = negative_ ? signLeft + SignWidth + 2 : signLeft;
    const lv_area_t left = {captionLeft, area.y2 - 17, captionLeft + 80, area.y2};
    if (*caption) lv_draw_label(layer, &text, &left);
    // The needle: its body needleWidth wide and NeedleLength long (from the bottom edge where it enters
    // later, at a steep angle), then a NeedleTip point ending NeedleClear before the arc's inner edge.
    const float a = angle(drawn_) * Degree, s = std::sin(a), c = std::cos(a);
    const auto color = lv_color_hex(state_ == State::Overload ? look_.palette.alert : look_.color(MeterRole::Needle));
    const float tip = needleTip(drawn_), along = (g.py - float(area.y2 + 1)) / std::max(c, .05f); // Pivot to the bottom edge.
    const float shoulder = tip - NeedleTip, tail = std::max(shoulder - NeedleLength, along);
    // Integer coordinates (LV_USE_FLOAT 0): every point rounded here, the point's corners from the same
    // rounded axis as the body, so the two never drift apart by a pixel from one angle to the next.
    const auto round = [](float x, float y) { return lv_point_precise_t{lv_value_precise_t(std::lround(x)), lv_value_precise_t(std::lround(y))}; };
    const auto at = [&](float r) { return round(g.px + s * r, g.py - c * r); };
    const lv_point_precise_t from = at(tail), joint = at(shoulder), end = at(tip);
    if (shoulder > tail) {
        lv_draw_line_dsc_t body;
        lv_draw_line_dsc_init(&body);
        body.color = color; body.width = look_.needleWidth;
        body.p1 = from; body.p2 = joint;
        lv_draw_line(layer, &body);
    }
    // The point: from the joint (and 1 px back into the body: no seam), as wide as the body there, to
    // the end. Its sides across the rounded axis joint -> end.
    const float ax = float(end.x - joint.x), ay = float(end.y - joint.y), length = std::sqrt(ax * ax + ay * ay);
    const float ux = length > 0 ? ax / length : s, uy = length > 0 ? ay / length : -c; // Along the needle.
    const float half = look_.needleWidth / 2.f * (NeedleTip + 1) / NeedleTip;
    const float bx = float(joint.x) - ux, by = float(joint.y) - uy; // 1 px back.
    lv_draw_triangle_dsc_t point;
    lv_draw_triangle_dsc_init(&point);
    point.color = color; point.opa = LV_OPA_COVER;
    point.p[0] = round(bx - uy * half, by + ux * half); point.p[1] = round(bx + uy * half, by - ux * half); point.p[2] = end;
    lv_draw_triangle(layer, &point);

}
} // namespace openosc::ui
