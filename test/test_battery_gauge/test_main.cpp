// Battery gauge cutoff (include/openosc/power/battery.hpp): the factory firmware's 3.40 V.
// - percent reads 0 % at 3.40 V and above it just over;
// - 3.40 V and over never makes the battery low; under it for LowWindows windows does.
#include "openosc/power/battery.hpp"
#include <unity.h>

using openosc::power::BatteryGauge;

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
    TEST_ASSERT_EQUAL_UINT8(5, BatteryGauge::percent(3550));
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

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_percent_zero_at_cutoff);
    RUN_TEST(test_not_low_at_cutoff);
    RUN_TEST(test_low_under_cutoff);
    return UNITY_END();
}
