// Host tests of the jig's hardware-free code: pio test -e native
#include <unity.h>

#include "command_parser.h"
#include "motor_profile.h"

using command_parser::Arg;
using command_parser::Command;
using command_parser::Parsed;
using command_parser::parse;
using namespace motor_profile;

// 170 MHz timer clock at 10 kHz
constexpr uint32_t kPeriodTicks = 17000;

void setUp() {}
void tearDown() {}

// --- duty ---------------------------------------------------------------

void test_compare_for_percent() {
    TEST_ASSERT_EQUAL_UINT32(0, compare_for_percent(0, kPeriodTicks));
    TEST_ASSERT_EQUAL_UINT32(6800, compare_for_percent(40, kPeriodTicks));
    TEST_ASSERT_EQUAL_UINT32(16830, compare_for_percent(99, kPeriodTicks));
}

void test_full_duty_is_one_whole_period() {
    // A compare value above the reload value keeps the PWM output high
    TEST_ASSERT_EQUAL_UINT32(kPeriodTicks, compare_for_percent(100, kPeriodTicks));
    TEST_ASSERT_EQUAL_UINT32(kPeriodTicks, compare_for_percent(250, kPeriodTicks));
}

void test_time_conversions() {
    TEST_ASSERT_EQUAL_UINT32(3000, periods_for_ms(300, 10000));
    TEST_ASSERT_EQUAL_UINT32(5, periods_for_ms(5, 1000));
    // Longest run at the highest frequency
    TEST_ASSERT_EQUAL_UINT32(3000000, periods_for_ms(kRunLimitS.max * 1000, kPwmFreqHz.max));
    TEST_ASSERT_EQUAL_UINT64(300000, us_for_periods(3000, 10000));
    TEST_ASSERT_EQUAL_UINT64(120000000, us_for_periods(3000000, 25000));
    TEST_ASSERT_EQUAL_UINT64(0, us_for_periods(100, 0));
}

// --- ramp ---------------------------------------------------------------

void test_default_ramp_matches_the_grinder_firmware() {
    const Settings settings;
    const Ramp ramp = make_ramp(settings.start_percent, settings.end_percent, settings.ramp_ms, settings.freq_hz,
                                kPeriodTicks);
    TEST_ASSERT_EQUAL_UINT32(6800, ramp.start_compare);   // 40 %
    TEST_ASSERT_EQUAL_UINT32(17000, ramp.end_compare);    // 100 %
    TEST_ASSERT_EQUAL_UINT32(3000, ramp.periods);         // 300 ms at 10 kHz
}

void test_ramp_is_linear_from_start_to_end() {
    const Ramp ramp = make_ramp(40, 100, 300, 10000, kPeriodTicks);
    TEST_ASSERT_EQUAL_UINT32(6800, ramp_compare(ramp, 0));
    TEST_ASSERT_EQUAL_UINT32(11900, ramp_compare(ramp, 1500));  // halfway: 70 %
    TEST_ASSERT_TRUE(ramp_compare(ramp, 2999) < 17000);
    TEST_ASSERT_EQUAL_UINT32(17000, ramp_compare(ramp, 3000));
    TEST_ASSERT_EQUAL_UINT32(17000, ramp_compare(ramp, 3000000));
}

void test_ramp_never_steps_down_or_past_the_end() {
    const Ramp ramp = make_ramp(40, 100, 300, 10000, kPeriodTicks);
    uint32_t previous = ramp_compare(ramp, 0);
    for (uint32_t period = 1; period <= ramp.periods + 10; ++period) {
        const uint32_t compare = ramp_compare(ramp, period);
        TEST_ASSERT_TRUE(compare >= previous);
        TEST_ASSERT_TRUE(compare <= ramp.end_compare);
        previous = compare;
    }
}

void test_longest_ramp_does_not_overflow() {
    // Largest product of duty span and period count the settings allow
    constexpr uint32_t kMaxPeriodTicks = 65535;
    const Ramp ramp = make_ramp(0, 100, kRampMs.max, kPwmFreqHz.max, kMaxPeriodTicks);
    TEST_ASSERT_EQUAL_UINT32(125000, ramp.periods);
    TEST_ASSERT_EQUAL_UINT32(0, ramp_compare(ramp, 0));
    TEST_ASSERT_EQUAL_UINT32(32767, ramp_compare(ramp, 62500));
    TEST_ASSERT_EQUAL_UINT32(65534, ramp_compare(ramp, 124999));
    TEST_ASSERT_EQUAL_UINT32(65535, ramp_compare(ramp, 125000));
}

void test_zero_ramp_time_starts_at_the_end_duty() {
    const Ramp ramp = make_ramp(40, 100, 0, 10000, kPeriodTicks);
    TEST_ASSERT_EQUAL_UINT32(0, ramp.periods);
    TEST_ASSERT_EQUAL_UINT32(17000, ramp_compare(ramp, 0));
}

void test_start_duty_above_end_duty_means_no_ramp() {
    const Ramp ramp = make_ramp(80, 50, 300, 10000, kPeriodTicks);
    TEST_ASSERT_EQUAL_UINT32(0, ramp.periods);
    TEST_ASSERT_EQUAL_UINT32(8500, ramp.start_compare);
    TEST_ASSERT_EQUAL_UINT32(8500, ramp_compare(ramp, 0));
}

void test_ramp_to_a_reduced_end_duty() {
    const Ramp ramp = make_ramp(20, 60, 100, 10000, kPeriodTicks);
    TEST_ASSERT_EQUAL_UINT32(3400, ramp_compare(ramp, 0));
    TEST_ASSERT_EQUAL_UINT32(10200, ramp_compare(ramp, 1000));
}

void test_ramp_down_is_linear_to_zero() {
    TEST_ASSERT_EQUAL_UINT32(17000, ramp_down_compare(17000, 2000, 0));
    TEST_ASSERT_EQUAL_UINT32(8500, ramp_down_compare(17000, 2000, 1000));  // halfway: 50 %
    TEST_ASSERT_TRUE(ramp_down_compare(17000, 2000, 1999) > 0);
    TEST_ASSERT_EQUAL_UINT32(0, ramp_down_compare(17000, 2000, 2000));
    TEST_ASSERT_EQUAL_UINT32(0, ramp_down_compare(17000, 2000, 3000000));
}

void test_ramp_down_never_steps_up() {
    // From a duty reached halfway through a soft start (a pulse shorter than the ramp)
    uint32_t previous = ramp_down_compare(10200, 2000, 0);
    for (uint32_t period = 1; period <= 2010; ++period) {
        const uint32_t compare = ramp_down_compare(10200, 2000, period);
        TEST_ASSERT_TRUE(compare <= previous);
        previous = compare;
    }
    TEST_ASSERT_EQUAL_UINT32(0, previous);
}

void test_ramp_down_without_time_or_duty_is_zero() {
    TEST_ASSERT_EQUAL_UINT32(0, ramp_down_compare(17000, 0, 0));  // no ramp-down time
    TEST_ASSERT_EQUAL_UINT32(0, ramp_down_compare(0, 2000, 0));   // PWM off: nothing to ramp
    TEST_ASSERT_EQUAL_UINT32(0, ramp_down_compare(0, 2000, 1000));
}

void test_longest_ramp_down_does_not_overflow() {
    const uint32_t periods = periods_for_ms(kStopMs.max, kPwmFreqHz.max);  // 2 s at 25 kHz
    TEST_ASSERT_EQUAL_UINT32(50000, periods);
    TEST_ASSERT_EQUAL_UINT32(65535, ramp_down_compare(65535, periods, 0));
    TEST_ASSERT_EQUAL_UINT32(32768, ramp_down_compare(65535, periods, 25000));
    TEST_ASSERT_EQUAL_UINT32(2, ramp_down_compare(65535, periods, 49999));
}

void test_stop_defaults_to_the_grinder_firmwares_brake() {
    const Settings settings;
    TEST_ASSERT_TRUE(settings.stop_mode == StopMode::Brake);
    TEST_ASSERT_EQUAL_UINT32(200, settings.stop_ms);
    TEST_ASSERT_TRUE(in_range(kStopMs, 0));
    TEST_ASSERT_FALSE(in_range(kStopMs, 2001));
}

void test_setting_ranges() {
    TEST_ASSERT_TRUE(in_range(kPwmFreqHz, 1000));
    TEST_ASSERT_TRUE(in_range(kPwmFreqHz, 25000));
    TEST_ASSERT_FALSE(in_range(kPwmFreqHz, 999));
    TEST_ASSERT_FALSE(in_range(kPwmFreqHz, 25001));
    TEST_ASSERT_FALSE(in_range(kEndDutyPercent, 0));
    TEST_ASSERT_TRUE(in_range(kStartDutyPercent, 0));
    TEST_ASSERT_FALSE(in_range(kPulseMs, 4));
}

// --- command parser -----------------------------------------------------

void assert_parsed(const char* line, Command command, Arg arg, uint32_t number = 0) {
    const Parsed parsed = parse(line);
    TEST_ASSERT_EQUAL_MESSAGE(static_cast<int>(command), static_cast<int>(parsed.command), line);
    TEST_ASSERT_EQUAL_MESSAGE(static_cast<int>(arg), static_cast<int>(parsed.arg), line);
    if (arg == Arg::Number) {
        TEST_ASSERT_EQUAL_UINT32_MESSAGE(number, parsed.number, line);
    }
}

void test_empty_lines() {
    assert_parsed("", Command::None, Arg::None);
    assert_parsed("   \t ", Command::None, Arg::None);
}

void test_commands_without_argument() {
    assert_parsed("run", Command::Run, Arg::None);
    assert_parsed("stop", Command::Stop, Arg::None);
    assert_parsed("status", Command::Status, Arg::None);
    assert_parsed("help", Command::Help, Arg::None);
    assert_parsed("?", Command::Help, Arg::None);
    assert_parsed("defaults", Command::Defaults, Arg::None);
    assert_parsed("dfu", Command::Dfu, Arg::None);
}

void test_case_and_spacing_do_not_matter() {
    assert_parsed("RUN", Command::Run, Arg::None);
    assert_parsed("  Run  ", Command::Run, Arg::None);
    assert_parsed("\tPulse\t 100 ", Command::Pulse, Arg::Number, 100);
    assert_parsed("DIR REV", Command::Dir, Arg::Reverse);
}

void test_commands_with_a_number() {
    assert_parsed("pulse 100", Command::Pulse, Arg::Number, 100);
    assert_parsed("start 40", Command::StartDuty, Arg::Number, 40);
    assert_parsed("end 100", Command::EndDuty, Arg::Number, 100);
    assert_parsed("ramp 0", Command::Ramp, Arg::Number, 0);
    assert_parsed("freq 20000", Command::Freq, Arg::Number, 20000);
    assert_parsed("limit 120", Command::Limit, Arg::Number, 120);
    assert_parsed("softpulse 1", Command::SoftPulse, Arg::Number, 1);
    assert_parsed("pulse 999999999", Command::Pulse, Arg::Number, 999999999);
}

void test_direction_words() {
    assert_parsed("dir fwd", Command::Dir, Arg::Forward);
    assert_parsed("dir rev", Command::Dir, Arg::Reverse);
    assert_parsed("dir sideways", Command::Dir, Arg::Invalid);
}

void test_stop_mode_commands() {
    assert_parsed("stopmode brake", Command::StopMode, Arg::Brake);
    assert_parsed("stopmode ramp", Command::StopMode, Arg::Ramp);
    assert_parsed("STOPMODE PWM0", Command::StopMode, Arg::PwmOff);
    assert_parsed("stopmode soft", Command::StopMode, Arg::Invalid);
    assert_parsed("stopmode", Command::StopMode, Arg::None);
    assert_parsed("stoptime 200", Command::StopTime, Arg::Number, 200);
    // "ramp" is both a command and a stop mode word
    assert_parsed("ramp 300", Command::Ramp, Arg::Number, 300);
    assert_parsed("ramp ramp", Command::Ramp, Arg::Ramp);
}

void test_bad_arguments_are_invalid_not_guessed() {
    assert_parsed("pulse abc", Command::Pulse, Arg::Invalid);
    assert_parsed("pulse -5", Command::Pulse, Arg::Invalid);
    assert_parsed("pulse 1e3", Command::Pulse, Arg::Invalid);
    assert_parsed("pulse 12.5", Command::Pulse, Arg::Invalid);
    assert_parsed("pulse 100ms", Command::Pulse, Arg::Invalid);
    assert_parsed("pulse 100 200", Command::Pulse, Arg::Invalid);
    assert_parsed("pulse 1000000000", Command::Pulse, Arg::Invalid);     // ten digits
    assert_parsed("pulse 99999999999999999999", Command::Pulse, Arg::Invalid);
}

void test_unknown_words_never_become_a_command() {
    assert_parsed("go", Command::Unknown, Arg::None);
    assert_parsed("runn", Command::Unknown, Arg::None);
    assert_parsed("ru", Command::Unknown, Arg::None);
    assert_parsed("AT+GCAP", Command::Unknown, Arg::None);  // a modem probe on the serial port
    assert_parsed("go 5", Command::Unknown, Arg::Number, 5);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_compare_for_percent);
    RUN_TEST(test_full_duty_is_one_whole_period);
    RUN_TEST(test_time_conversions);
    RUN_TEST(test_default_ramp_matches_the_grinder_firmware);
    RUN_TEST(test_ramp_is_linear_from_start_to_end);
    RUN_TEST(test_ramp_never_steps_down_or_past_the_end);
    RUN_TEST(test_longest_ramp_does_not_overflow);
    RUN_TEST(test_zero_ramp_time_starts_at_the_end_duty);
    RUN_TEST(test_start_duty_above_end_duty_means_no_ramp);
    RUN_TEST(test_ramp_to_a_reduced_end_duty);
    RUN_TEST(test_ramp_down_is_linear_to_zero);
    RUN_TEST(test_ramp_down_never_steps_up);
    RUN_TEST(test_ramp_down_without_time_or_duty_is_zero);
    RUN_TEST(test_longest_ramp_down_does_not_overflow);
    RUN_TEST(test_stop_defaults_to_the_grinder_firmwares_brake);
    RUN_TEST(test_setting_ranges);
    RUN_TEST(test_empty_lines);
    RUN_TEST(test_commands_without_argument);
    RUN_TEST(test_case_and_spacing_do_not_matter);
    RUN_TEST(test_commands_with_a_number);
    RUN_TEST(test_direction_words);
    RUN_TEST(test_stop_mode_commands);
    RUN_TEST(test_bad_arguments_are_invalid_not_guessed);
    RUN_TEST(test_unknown_words_never_become_a_command);
    return UNITY_END();
}
