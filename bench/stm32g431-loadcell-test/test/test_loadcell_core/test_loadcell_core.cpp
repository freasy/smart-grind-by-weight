// Host tests of the load cell test's hardware-free code: pio test -e native
#include <unity.h>

#include <initializer_list>

#include "command_parser.h"
#include "scale_math.h"

using command_parser::Arg;
using command_parser::Command;
using command_parser::Parsed;
using command_parser::parse;
using namespace scale_math;

void setUp() {}
void tearDown() {}

// --- readings -----------------------------------------------------------

void test_decode_24bit() {
    TEST_ASSERT_EQUAL_INT32(0, decode_24bit(0x000000));
    TEST_ASSERT_EQUAL_INT32(1, decode_24bit(0x000001));
    TEST_ASSERT_EQUAL_INT32(-1, decode_24bit(0xFFFFFF));
    TEST_ASSERT_EQUAL_INT32(8388607, decode_24bit(0x7FFFFF));
    TEST_ASSERT_EQUAL_INT32(-8388608, decode_24bit(0x800000));
}

void test_saturated_only_at_the_ends_of_the_range() {
    TEST_ASSERT_TRUE(is_saturated(8388607));
    TEST_ASSERT_TRUE(is_saturated(-8388608));
    TEST_ASSERT_FALSE(is_saturated(8388606));
    TEST_ASSERT_FALSE(is_saturated(-8388607));
    TEST_ASSERT_FALSE(is_saturated(0));
}

void test_mv_per_v() {
    // Full scale at gain 128 is 0.5 V / 128 per volt of supply = 3.90625 mV/V
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 3.90625, to_mv_per_v(8388608));
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 1.0, to_mv_per_v(2147483.648));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, -3.90625, to_mv_per_v(-8388608));
}

void test_matching_rated_output() {
    TEST_ASSERT_EQUAL_DOUBLE(1.0, matching_rated_output(1.0));
    TEST_ASSERT_EQUAL_DOUBLE(1.0, matching_rated_output(0.91));
    TEST_ASSERT_EQUAL_DOUBLE(1.5, matching_rated_output(1.64));
    TEST_ASSERT_EQUAL_DOUBLE(2.0, matching_rated_output(-1.81));
    TEST_ASSERT_EQUAL_DOUBLE(0.0, matching_rated_output(0.5));
    TEST_ASSERT_EQUAL_DOUBLE(0.0, matching_rated_output(1.2));
    TEST_ASSERT_EQUAL_DOUBLE(0.0, matching_rated_output(2.3));
}

// --- statistics ---------------------------------------------------------

void test_stats_of_a_few_readings() {
    SampleStats stats;
    for (int32_t counts : {100002, 100004, 100004, 100004, 100005, 100005, 100007, 100009}) {
        stats.add(counts);
    }
    TEST_ASSERT_EQUAL_UINT32(8, stats.count());
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 100005.0, stats.mean());
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, 2.138090, stats.std_dev());  // sqrt(32 / 7)
    TEST_ASSERT_EQUAL_INT32(7, stats.spread());
}

void test_stats_without_enough_readings() {
    SampleStats stats;
    TEST_ASSERT_EQUAL_DOUBLE(0.0, stats.mean());
    TEST_ASSERT_EQUAL_DOUBLE(0.0, stats.std_dev());
    TEST_ASSERT_EQUAL_INT32(0, stats.spread());
    stats.add(-500);
    TEST_ASSERT_EQUAL_DOUBLE(-500.0, stats.mean());
    TEST_ASSERT_EQUAL_DOUBLE(0.0, stats.std_dev());
    stats.reset();
    TEST_ASSERT_EQUAL_UINT32(0, stats.count());
}

void test_stats_do_not_overflow() {
    // 10 s at 80 SPS, jumping between the ends of the range
    SampleStats stats;
    for (int i = 0; i < 400; ++i) {
        stats.add(-8388608);
        stats.add(8388607);
    }
    TEST_ASSERT_DOUBLE_WITHIN(1e-6, -0.5, stats.mean());
    TEST_ASSERT_DOUBLE_WITHIN(1.0, 8393855.5, stats.std_dev());
    TEST_ASSERT_EQUAL_INT32(16777215, stats.spread());
}

// --- calibration --------------------------------------------------------

void test_calibrate_and_weigh() {
    Calibration calibration;
    calibration.set_zero(-12000);
    TEST_ASSERT_FALSE(calibration.is_complete());
    TEST_ASSERT_TRUE(calibration.set_known_weight(417400, 200.0));
    TEST_ASSERT_TRUE(calibration.is_complete());
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 2147.0, calibration.counts_per_gram);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 0.0, calibration.grams(-12000));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 50.0, calibration.grams(-12000 + 50 * 2147));
}

void test_swapped_signal_wires_give_a_negative_factor() {
    Calibration calibration;
    calibration.set_zero(1000);
    TEST_ASSERT_TRUE(calibration.set_known_weight(1000 - 214700, 100.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, -2147.0, calibration.counts_per_gram);
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 10.0, calibration.grams(1000 - 21470));
}

void test_calibration_is_refused() {
    Calibration calibration;
    TEST_ASSERT_FALSE(calibration.set_known_weight(400000, 200.0));  // no zero yet
    calibration.set_zero(0);
    TEST_ASSERT_FALSE(calibration.set_known_weight(999, 200.0));     // no weight on the cell
    TEST_ASSERT_FALSE(calibration.set_known_weight(-999, 200.0));
    TEST_ASSERT_FALSE(calibration.set_known_weight(400000, 0.0));
    TEST_ASSERT_FALSE(calibration.has_factor);
}

void test_refused_calibration_keeps_the_old_factor() {
    Calibration calibration;
    calibration.set_zero(0);
    TEST_ASSERT_TRUE(calibration.set_known_weight(214700, 100.0));
    TEST_ASSERT_FALSE(calibration.set_known_weight(10, 100.0));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 2147.0, calibration.counts_per_gram);
}

void test_overload_counts_the_tared_platform() {
    Calibration calibration;
    calibration.set_zero(300 * 2147);  // 300 g platform, tared away
    calibration.has_factor = true;
    calibration.counts_per_gram = 2147;
    TEST_ASSERT_DOUBLE_WITHIN(1e-9, 900.0, calibration.total_load_g(900 * 2147));
    TEST_ASSERT_FALSE(calibration.is_overloaded(900 * 2147));  // shows 600 g
    TEST_ASSERT_TRUE(calibration.is_overloaded(1001 * 2147));  // shows 701 g
    TEST_ASSERT_TRUE(calibration.is_overloaded(-1001 * 2147));
}

void test_no_overload_warning_without_a_factor() {
    Calibration calibration;
    TEST_ASSERT_FALSE(calibration.is_overloaded(8388607));
}

// --- console lines ------------------------------------------------------

void expect(const char* line, Command command, Arg arg, double number = 0) {
    const Parsed parsed = parse(line);
    TEST_ASSERT_EQUAL_INT_MESSAGE(static_cast<int>(command), static_cast<int>(parsed.command), line);
    TEST_ASSERT_EQUAL_INT_MESSAGE(static_cast<int>(arg), static_cast<int>(parsed.arg), line);
    if (arg == Arg::Number) {
        TEST_ASSERT_DOUBLE_WITHIN_MESSAGE(1e-9, number, parsed.number, line);
    }
}

void test_commands() {
    expect("", Command::None, Arg::None);
    expect("   ", Command::None, Arg::None);
    expect("help", Command::Help, Arg::None);
    expect("?", Command::Help, Arg::None);
    expect("status", Command::Status, Arg::None);
    expect("  TARE ", Command::Tare, Arg::None);
    expect("live", Command::Live, Arg::None);
    expect("noise", Command::Noise, Arg::None);
    expect("dfu", Command::Dfu, Arg::None);
    expect("tar", Command::Unknown, Arg::None);
    expect("tares", Command::Unknown, Arg::None);
}

void test_numbers() {
    expect("cal 200", Command::Calibrate, Arg::Number, 200);
    expect("cal 199.98", Command::Calibrate, Arg::Number, 199.98);
    expect("cal 199,98", Command::Calibrate, Arg::Number, 199.98);
    expect("check 0", Command::Check, Arg::Number, 0);
    expect("factor -2147.25", Command::Factor, Arg::Number, -2147.25);
    expect("factor +.5", Command::Factor, Arg::Number, 0.5);
    expect("cal 5.", Command::Calibrate, Arg::Number, 5);
}

void test_malformed_numbers() {
    for (const char* line : {"cal x", "cal 1.2.3", "cal 1,234.5", "cal 200g", "cal -", "cal .", "cal 1e3", "cal 0x10",
                             "cal 100 200", "cal 1234567890", "cal --5"}) {
        expect(line, Command::Calibrate, Arg::Invalid);
    }
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_decode_24bit);
    RUN_TEST(test_saturated_only_at_the_ends_of_the_range);
    RUN_TEST(test_mv_per_v);
    RUN_TEST(test_matching_rated_output);
    RUN_TEST(test_stats_of_a_few_readings);
    RUN_TEST(test_stats_without_enough_readings);
    RUN_TEST(test_stats_do_not_overflow);
    RUN_TEST(test_calibrate_and_weigh);
    RUN_TEST(test_swapped_signal_wires_give_a_negative_factor);
    RUN_TEST(test_calibration_is_refused);
    RUN_TEST(test_refused_calibration_keeps_the_old_factor);
    RUN_TEST(test_overload_counts_the_tared_platform);
    RUN_TEST(test_no_overload_warning_without_a_factor);
    RUN_TEST(test_commands);
    RUN_TEST(test_numbers);
    RUN_TEST(test_malformed_numbers);
    return UNITY_END();
}
