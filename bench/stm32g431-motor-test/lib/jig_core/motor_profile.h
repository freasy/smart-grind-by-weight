#pragma once
#include <cstdint>

// Settings and duty-ramp arithmetic of the motor test jig. No hardware access,
// so the host tests cover it (pio test -e native).
namespace motor_profile {

struct Range {
    uint32_t min;
    uint32_t max;
    uint32_t initial;
};

// The initial values are the grinder firmware's (src/config/hardware.h, Guition board).
constexpr Range kStartDutyPercent{0, 100, 40};   // HW_MOTOR_SOFT_START_DUTY_PERCENT
constexpr Range kEndDutyPercent{1, 100, 100};
constexpr Range kRampMs{0, 5000, 300};           // HW_MOTOR_SOFT_START_MS
constexpr Range kPwmFreqHz{1000, 25000, 10000};  // HW_MOTOR_PWM_FREQ_HZ
constexpr Range kRunLimitS{1, 120, 10};
constexpr Range kPulseMs{5, 10000, 100};
constexpr Range kStopMs{0, 2000, 200};

// How a run ends by itself (end of a pulse, run limit). A stop from the console
// or the KEY button always brakes at once.
enum class StopMode : uint8_t {
    Brake,     // IN1 = IN2 = low at once: the grinder firmware's safety stop
    RampDown,  // the duty ramps to 0 over stop_ms, then brake
    PwmOff,    // duty 0 at once with the direction inputs kept for stop_ms (the DRI0042
               // lets the motor coast), then brake: the Guition firmware's normal stop
};

constexpr bool in_range(const Range& range, uint32_t value) {
    return value >= range.min && value <= range.max;
}

struct Settings {
    uint32_t start_percent = kStartDutyPercent.initial;
    uint32_t end_percent = kEndDutyPercent.initial;
    uint32_t ramp_ms = kRampMs.initial;
    uint32_t freq_hz = kPwmFreqHz.initial;
    uint32_t run_limit_s = kRunLimitS.initial;
    bool reverse = false;
    bool soft_start_pulses = true;  // HW_MOTOR_SOFT_START_PULSES
    StopMode stop_mode = StopMode::Brake;
    uint32_t stop_ms = kStopMs.initial;  // length of the RampDown or PwmOff phase
};

// Timer compare value for a duty in percent. period_ticks is one PWM period in
// timer ticks (ARR + 1). 100 % gives period_ticks: in PWM mode 1 the output then
// stays high for the whole period.
constexpr uint32_t compare_for_percent(uint32_t percent, uint32_t period_ticks) {
    if (percent >= 100) {
        return period_ticks;
    }
    return static_cast<uint32_t>(static_cast<uint64_t>(period_ticks) * percent / 100);
}

constexpr uint32_t periods_for_ms(uint32_t ms, uint32_t freq_hz) {
    return static_cast<uint32_t>(static_cast<uint64_t>(ms) * freq_hz / 1000);
}

// Microseconds that `periods` PWM periods take.
constexpr uint64_t us_for_periods(uint32_t periods, uint32_t freq_hz) {
    return freq_hz == 0 ? 0 : static_cast<uint64_t>(periods) * 1000000u / freq_hz;
}

// Linear duty ramp, stepped once per PWM period.
struct Ramp {
    uint32_t start_compare = 0;
    uint32_t end_compare = 0;
    uint32_t periods = 0;  // 0: no ramp, the duty starts at end_compare
};

// A start duty above the end duty is treated as "no ramp": the duty never
// starts higher than where it should end.
constexpr Ramp make_ramp(uint32_t start_percent, uint32_t end_percent, uint32_t ramp_ms, uint32_t freq_hz,
                         uint32_t period_ticks) {
    Ramp ramp;
    ramp.end_compare = compare_for_percent(end_percent, period_ticks);
    const uint32_t start_compare = compare_for_percent(start_percent, period_ticks);
    ramp.start_compare = start_compare < ramp.end_compare ? start_compare : ramp.end_compare;
    ramp.periods = ramp.start_compare < ramp.end_compare ? periods_for_ms(ramp_ms, freq_hz) : 0;
    return ramp;
}

// Compare value of PWM period number `period` (0 = the first one after the start).
constexpr uint32_t ramp_compare(const Ramp& ramp, uint32_t period) {
    if (ramp.periods == 0 || period >= ramp.periods) {
        return ramp.end_compare;
    }
    const uint64_t span = ramp.end_compare - ramp.start_compare;
    return ramp.start_compare + static_cast<uint32_t>(span * period / ramp.periods);
}

// Compare value of PWM period number `period` (0 = the first) of a linear ramp
// from start_compare down to 0 over `periods` periods.
constexpr uint32_t ramp_down_compare(uint32_t start_compare, uint32_t periods, uint32_t period) {
    if (periods == 0 || period >= periods) {
        return 0;
    }
    return start_compare - static_cast<uint32_t>(static_cast<uint64_t>(start_compare) * period / periods);
}

}  // namespace motor_profile
