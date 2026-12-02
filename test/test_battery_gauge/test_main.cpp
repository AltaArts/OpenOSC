// Battery gauge cutoff (include/openosc/power/battery.hpp): the factory firmware's 3.40 V.
// - percent reads 0 % at 3.40 V and above it just over;
// - 3.40 V and over never makes the battery low; under it for LowWindows windows does, PC9 high or not.
#include "openosc/power/battery.hpp"
#include <unity.h>

using openosc::power::BatteryGauge;
using openosc::power::LowBatteryPolicy;

namespace {
// The ADC code whose window average converts to `mv` on the factory scale (5000 mV per 4166 codes).
uint16_t code(uint32_t mv) { return uint16_t((mv * 4166 + 4999) / 5000); }

void feed(BatteryGauge &gauge, uint32_t mv, unsigned windows) {
    for (unsigned i = 0; i < windows * BatteryGauge::Window; ++i) gauge.sample(code(mv));
}
BatteryGauge onBattery() {
    BatteryGauge gauge;
    for (int i = 0; i < 11; ++i) gauge.digital(false, false);
    return gauge;
}
}

void setUp() {}
void tearDown() {}

void test_percent_zero_at_cutoff() {
    TEST_ASSERT_EQUAL_UINT8(0, BatteryGauge::percent(3400));
    TEST_ASSERT_EQUAL_UINT8(0, BatteryGauge::percent(3300));
    TEST_ASSERT_GREATER_THAN_UINT8(0, BatteryGauge::percent(3450));
    TEST_ASSERT_EQUAL_UINT8(25, BatteryGauge::percent(3550));
    TEST_ASSERT_EQUAL_UINT8(52, BatteryGauge::percent(3750));
    TEST_ASSERT_EQUAL_UINT8(98, BatteryGauge::percent(4100));
    TEST_ASSERT_EQUAL_UINT8(100, BatteryGauge::percent(BatteryGauge::TopMv));
    TEST_ASSERT_EQUAL_UINT8(100, BatteryGauge::percent(4200));
}

void test_not_low_at_cutoff() {
    auto gauge = onBattery();
    feed(gauge, 3420, 10);
    TEST_ASSERT_TRUE(gauge.state().valid);
    TEST_ASSERT_FALSE(gauge.state().low);
    feed(gauge, 3401, 10);
    TEST_ASSERT_FALSE(gauge.state().low);
}

void test_low_under_cutoff() {
    auto gauge = onBattery();
    feed(gauge, 3600, 2);
    feed(gauge, 3380, BatteryGauge::LowWindows - 1);
    TEST_ASSERT_FALSE(gauge.state().low);
    feed(gauge, 3380, 1);
    TEST_ASSERT_TRUE(gauge.state().low);
}

// PC9 stuck high on battery (GitHub #23, PC11 high as when full): the cell still runs down to a power-off.
void test_low_with_pc9_high() {
    BatteryGauge gauge;
    for (int i = 0; i < 11; ++i) gauge.digital(true, true);
    feed(gauge, 3600, 2);
    TEST_ASSERT_FALSE(gauge.state().low);
    feed(gauge, 3380, BatteryGauge::LowWindows);
    TEST_ASSERT_TRUE(gauge.state().low);
    LowBatteryPolicy policy;
    TEST_ASSERT_FALSE(policy.poll(gauge.state(), 1000).powerOff);
    TEST_ASSERT_TRUE(policy.poll(gauge.state(), 41000).warning);
    TEST_ASSERT_TRUE(policy.poll(gauge.state(), 61000).powerOff);
    feed(gauge, 3450, BatteryGauge::LowWindows);
    TEST_ASSERT_FALSE(gauge.state().low);
}

// A PC9 edge starts the verdict over: the windows before it don't count.
void test_pc9_edge_restarts_verdict() {
    auto gauge = onBattery();
    feed(gauge, 3600, 2);
    feed(gauge, 3380, BatteryGauge::LowWindows - 1);
    for (int i = 0; i < 11; ++i) gauge.digital(true, true);
    feed(gauge, 3380, BatteryGauge::LowWindows - 1);
    TEST_ASSERT_FALSE(gauge.state().low);
    feed(gauge, 3380, 1);
    TEST_ASSERT_TRUE(gauge.state().low);
}

// Charging (PC9 high, PC11 low): a flat cell on precharge is never low, and a plug-in ends a countdown.
void test_charging_never_low() {
    auto gauge = onBattery();
    feed(gauge, 3600, 2);
    feed(gauge, 3380, BatteryGauge::LowWindows);
    TEST_ASSERT_TRUE(gauge.state().low);
    for (int i = 0; i < 11; ++i) gauge.digital(true, false);
    feed(gauge, 3380, 1);
    TEST_ASSERT_FALSE(gauge.state().low);
    feed(gauge, 3200, 10);
    TEST_ASSERT_FALSE(gauge.state().low);
}

// Charging shows under 100 % until PC11 says full.
void test_charging_not_full() {
    BatteryGauge gauge;
    for (int i = 0; i < 11; ++i) gauge.digital(true, false);
    feed(gauge, 4150, 2);
    TEST_ASSERT_EQUAL_UINT8(99, gauge.state().percent);
    for (int i = 0; i < 11; ++i) gauge.digital(true, true);
    feed(gauge, 4150, 2);
    TEST_ASSERT_EQUAL_UINT8(100, gauge.state().percent);
}

// PC9 high with no cell on PC4: never low; a sag under NoCellMv keeps a verdict already made.
void test_no_cell_reading_skipped() {
    BatteryGauge gauge;
    for (int i = 0; i < 11; ++i) gauge.digital(true, true);
    feed(gauge, BatteryGauge::NoCellMv - 200, 4 * BatteryGauge::LowWindows);
    TEST_ASSERT_FALSE(gauge.state().low);
    feed(gauge, 3600, 2);
    feed(gauge, 3380, BatteryGauge::LowWindows);
    TEST_ASSERT_TRUE(gauge.state().low);
    feed(gauge, BatteryGauge::NoCellMv - 200, 1);
    TEST_ASSERT_TRUE(gauge.state().low);
}

// PC9 stuck high: a charger shows only on the charge status pin, and still ends a countdown at once.
void test_charger_with_pc9_stuck_clears_at_once() {
    BatteryGauge gauge;
    for (int i = 0; i < 11; ++i) gauge.digital(true, true);
    feed(gauge, 3600, 2);
    feed(gauge, 3380, BatteryGauge::LowWindows);
    TEST_ASSERT_TRUE(gauge.state().low);
    for (int i = 0; i < 11; ++i) gauge.digital(true, false);
    TEST_ASSERT_FALSE(gauge.state().low);
    LowBatteryPolicy policy;
    TEST_ASSERT_FALSE(policy.poll(gauge.state(), 61000).powerOff);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_percent_zero_at_cutoff);
    RUN_TEST(test_not_low_at_cutoff);
    RUN_TEST(test_low_under_cutoff);
    RUN_TEST(test_low_with_pc9_high);
    RUN_TEST(test_pc9_edge_restarts_verdict);
    RUN_TEST(test_charging_never_low);
    RUN_TEST(test_charging_not_full);
    RUN_TEST(test_no_cell_reading_skipped);
    RUN_TEST(test_charger_with_pc9_stuck_clears_at_once);
    return UNITY_END();
}
