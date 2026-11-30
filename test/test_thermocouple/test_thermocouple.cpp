// Thermocouple conversion (src/measurement/dmm/thermocouple.cpp) against the NIST ITS-90 reference
// functions (NIST Monograph 175, NIST SRD 60):
// - every type converts a terminal voltage with its cold junction to the NIST temperature;
// - type K converts as before the other types were added (TypeK), down to -270 degC, with a manual
//   junction anywhere in the setting's -50..100 degC;
// - each type's cold junction window, type B's lower end and the voltage range ends;
// - an invalid type and a non-finite voltage or junction give no temperature.
// Each voltage is E(T) - E(Tj) of the NIST reference function, in mV.
#include "openosc/measurement/dmm/thermocouple.hpp"
#include <cmath>
#include <cstdio>
#include <limits>
#include <unity.h>

using namespace openosc::dmm;

namespace {
struct Point { ThermocoupleType type; double millivolts, junction, celsius; };

// Mosaic's segments are within 0.06 degC of NIST at these points (S at 1700 degC: 0.051 degC).
constexpr double Tolerance = 0.06;
// TypeK inverts the NIST polynomial itself: 20 bisections over -270..1372 degC.
constexpr double TypeKTolerance = 0.002;

constexpr Point Points[] = {
    {ThermocoupleType::B, 0.433141, 25.0, 300.0},
    {ThermocoupleType::B, 4.836831, 25.0, 1000.0},
    {ThermocoupleType::B, 13.593796, 25.0, 1800.0},
    {ThermocoupleType::B, 1.791868, 0.0, 600.0},
    {ThermocoupleType::B, 6.753223, 100.0, 1200.0},
    {ThermocoupleType::E, -10.319693, 25.0, -200.0},
    {ThermocoupleType::E, 4.823819, 25.0, 100.0},
    {ThermocoupleType::E, 69.368132, -10.0, 900.0},
    {ThermocoupleType::J, -9.167772, 25.0, -200.0},
    {ThermocoupleType::J, 5.769593, -10.0, 100.0},
    {ThermocoupleType::J, 62.514929, 25.0, 1100.0},
    {ThermocoupleType::K, -6.891646, 25.0, -200.0},
    {ThermocoupleType::K, 4.488084, -10.0, 100.0},
    {ThermocoupleType::K, 51.410032, 25.0, 1300.0},
    {ThermocoupleType::N, -3.729974, -10.0, -200.0},
    {ThermocoupleType::N, 2.115478, 25.0, 100.0},
    {ThermocoupleType::N, 45.035268, 25.0, 1250.0},
    {ThermocoupleType::R, -0.140579, 25.0, 0.0},
    {ThermocoupleType::R, 5.634931, -10.0, 600.0},
    {ThermocoupleType::R, 20.081117, 25.0, 1700.0},
    {ThermocoupleType::S, 0.052748, -10.0, 0.0},
    {ThermocoupleType::S, 5.096092, 25.0, 600.0},
    {ThermocoupleType::S, 17.804704, 25.0, 1700.0},
    {ThermocoupleType::T, -6.594938, 25.0, -200.0},
    {ThermocoupleType::T, 1.375028, -10.0, 25.0},
    {ThermocoupleType::T, 16.826692, 25.0, 350.0},
};
constexpr ThermocoupleType Types[] = {ThermocoupleType::B, ThermocoupleType::E, ThermocoupleType::J, ThermocoupleType::K,
                                      ThermocoupleType::N, ThermocoupleType::R, ThermocoupleType::S, ThermocoupleType::T};

bool convert(ThermocoupleType type, double millivolts, double junction, double &celsius) {
    return Thermocouple::convert(millivolts / 1000, junction, type, celsius);
}
} // namespace

void setUp() {}
void tearDown() {}

void test_every_type_matches_nist() {
    unsigned covered = 0;
    for (const auto &p : Points) {
        char message[96];
        std::snprintf(message, sizeof message, "type %s, %.1f degC, junction %.1f degC", Thermocouple::letter(p.type), p.celsius,
                      p.junction);
        double celsius = NAN;
        TEST_ASSERT_TRUE_MESSAGE(convert(p.type, p.millivolts, p.junction, celsius), message);
        TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(Tolerance, p.celsius, celsius, message);
        covered |= 1u << unsigned(p.type);
    }
    TEST_ASSERT_EQUAL_HEX(0xFF, covered); // A point of each of the eight types.
}

void test_type_k_as_before() {
    const auto window = Thermocouple::junctionWindow(ThermocoupleType::K);
    TEST_ASSERT_EQUAL_INT(-270, window.from);
    TEST_ASSERT_EQUAL_INT(1372, window.to);
    double celsius = NAN;
    TEST_ASSERT_TRUE(convert(ThermocoupleType::K, -7.441333, 25.0, celsius)); // Below Mosaic's -250 degC.
    TEST_ASSERT_DOUBLE_WITHIN(TypeKTolerance, -260.0, celsius);
    TEST_ASSERT_TRUE(convert(ThermocoupleType::K, 5.805482, -45.0, celsius)); // A manual junction below -40 degC.
    TEST_ASSERT_DOUBLE_WITHIN(TypeKTolerance, 100.0, celsius);
    TEST_ASSERT_TRUE(convert(ThermocoupleType::K, -7.457906, 25.0, celsius));
    TEST_ASSERT_DOUBLE_WITHIN(TypeKTolerance, -269.9, celsius);
    TEST_ASSERT_TRUE(convert(ThermocoupleType::K, 53.882733, 25.0, celsius));
    TEST_ASSERT_DOUBLE_WITHIN(TypeKTolerance, 1371.9, celsius);
    TEST_ASSERT_FALSE(convert(ThermocoupleType::K, 53.887122, 25.0, celsius)); // 1 uV above 1372 degC.
    TEST_ASSERT_FALSE(convert(ThermocoupleType::K, -7.459, 25.0, celsius));    // Below -270 degC.
}

void test_cold_junction_windows() {
    double celsius = NAN;
    for (const auto type : Types) {
        if (type == ThermocoupleType::K) continue; // test_type_k_as_before.
        const auto window = Thermocouple::junctionWindow(type);
        TEST_ASSERT_EQUAL_INT(type == ThermocoupleType::B ? 0 : -40, window.from);
        TEST_ASSERT_EQUAL_INT(100, window.to);
        TEST_ASSERT_TRUE(Thermocouple::junctionInRange(type, window.from));
        TEST_ASSERT_TRUE(Thermocouple::junctionInRange(type, window.to));
        TEST_ASSERT_FALSE(Thermocouple::junctionInRange(type, window.from - 0.1));
        TEST_ASSERT_FALSE(Thermocouple::junctionInRange(type, window.to + 0.1));
        // A voltage every type converts at its window's ends (B: 1.8 mV, about 600 degC).
        const double millivolts = type == ThermocoupleType::B ? 1.8 : 1.0;
        TEST_ASSERT_TRUE(convert(type, millivolts, window.from, celsius));
        TEST_ASSERT_TRUE(convert(type, millivolts, window.to, celsius));
        TEST_ASSERT_FALSE(convert(type, millivolts, window.from - 0.1, celsius));
        TEST_ASSERT_FALSE(convert(type, millivolts, window.to + 0.1, celsius));
    }
}

void test_type_b_lower_end() {
    // Type B converts from 0.291 mV (about 250 degC), where its EMF rises monotonically. Below about
    // 42 degC its EMF is not monotonic, so there is no temperature for a smaller voltage.
    double celsius = NAN;
    TEST_ASSERT_TRUE(convert(ThermocoupleType::B, 0.293772, 25.0, celsius)); // 250 degC.
    TEST_ASSERT_DOUBLE_WITHIN(Tolerance, 250.0, celsius);
    TEST_ASSERT_FALSE(convert(ThermocoupleType::B, 0.291252, 25.0, celsius)); // 249 degC.
    TEST_ASSERT_FALSE(convert(ThermocoupleType::B, 0.0, 25.0, celsius));      // Both junctions at 25 degC.
    TEST_ASSERT_FALSE(convert(ThermocoupleType::B, -0.01, 25.0, celsius));
}

void test_range_ends() {
    // The other types stop at Mosaic's segment ends (NIST's table voltages): beyond them no temperature.
    double celsius = NAN;
    TEST_ASSERT_TRUE(convert(ThermocoupleType::J, 68.270167, 25.0, celsius)); // 1199.9 degC.
    TEST_ASSERT_DOUBLE_WITHIN(Tolerance, 1199.9, celsius);
    TEST_ASSERT_FALSE(convert(ThermocoupleType::J, 69.6, 25.0, celsius));
    TEST_ASSERT_FALSE(convert(ThermocoupleType::E, 80.0, 25.0, celsius));
    TEST_ASSERT_FALSE(convert(ThermocoupleType::T, -7.3, 25.0, celsius));
    TEST_ASSERT_FALSE(convert(ThermocoupleType::R, 22.0, 25.0, celsius));
}

void test_invalid_type_and_non_finite_input() {
    const auto none = ThermocoupleType::Count;
    const auto window = Thermocouple::junctionWindow(none);
    TEST_ASSERT_TRUE(window.from > window.to); // Empty: no junction is in it.
    TEST_ASSERT_FALSE(Thermocouple::junctionInRange(none, 25.0));
    TEST_ASSERT_EQUAL_STRING("", Thermocouple::letter(none));
    double celsius = NAN;
    TEST_ASSERT_FALSE(convert(none, 1.0, 25.0, celsius));
    TEST_ASSERT_FALSE(convert(ThermocoupleType(200), 1.0, 25.0, celsius));
    const double nan = std::numeric_limits<double>::quiet_NaN(), inf = std::numeric_limits<double>::infinity();
    for (const auto type : Types) {
        TEST_ASSERT_FALSE(convert(type, nan, 25.0, celsius));
        TEST_ASSERT_FALSE(convert(type, inf, 25.0, celsius));
        TEST_ASSERT_FALSE(convert(type, -inf, 25.0, celsius));
        TEST_ASSERT_FALSE(convert(type, 1.0, nan, celsius));
        TEST_ASSERT_FALSE(Thermocouple::junctionInRange(type, nan));
    }
}

void test_letters() {
    const char *letters[] = {"B", "E", "J", "K", "N", "R", "S", "T"};
    for (unsigned i = 0; i < unsigned(ThermocoupleType::Count); ++i)
        TEST_ASSERT_EQUAL_STRING(letters[i], Thermocouple::letter(ThermocoupleType(i)));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_every_type_matches_nist);
    RUN_TEST(test_type_k_as_before);
    RUN_TEST(test_cold_junction_windows);
    RUN_TEST(test_type_b_lower_end);
    RUN_TEST(test_range_ends);
    RUN_TEST(test_invalid_type_and_non_finite_input);
    RUN_TEST(test_letters);
    return UNITY_END();
}
