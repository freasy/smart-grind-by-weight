#pragma once
#include <cstdint>

#include "motor_profile.h"

// DRI0042 H-bridge drive, the same sequence as the grinder firmware's Grinder class:
// - start: IN1 high / IN2 low (reverse: the other way round), then the PWM duty ramps
//   from the start duty to the end duty and stays there.
// - stop: IN1 = IN2 = low (brake) and duty 0, at once.
// - A run that ends by itself (end of a pulse, run limit) can stop softly first
//   (motor_profile::StopMode): the duty ramps down to 0, or goes to 0 at once with
//   the direction inputs kept, for a set time; then the brake. stop() and the KEY
//   button always brake at once, also during a soft stop.
// The ramps, the end of a pulse, the run limit and the KEY stop are all handled in the
// PWM timer's period interrupt, so none of them depends on the main loop or on USB.
namespace motor_drive {

enum class StartResult : uint8_t {
    Started,
    NotReady,              // begin() failed
    AlreadyRunning,
    BrakeBeforeReversing,  // too soon after a run in the other direction
};

enum class StopReason : uint8_t {
    None,
    Console,
    Key,
    RunLimit,
    PulseDone,
};

// What the last run did. The times are millis() values.
struct Report {
    uint32_t start_ms = 0;
    uint32_t ramp_done_ms = 0;
    uint32_t stop_ms = 0;
    uint32_t on_periods = 0;  // PWM periods from the start to the stop (to the soft stop, if there was one)
    uint32_t freq_hz = 0;
    StopReason reason = StopReason::None;
    // Soft stop before the brake, if the run ended with one
    bool soft_stop = false;
    motor_profile::StopMode stop_mode = motor_profile::StopMode::Brake;
    uint32_t soft_stop_ms = 0;        // when it began
    uint32_t soft_stop_periods = 0;   // PWM periods it lasted (less than planned if it was cut short)
    // Read back from the pins and the timer just before the stop began: what the
    // DRI0042 was actually given
    bool in1_at_stop = false;
    bool in2_at_stop = false;
    uint32_t duty_percent_at_stop = 0;
};

// Levels read back from the pins, and the duty the timer is set to.
struct Outputs {
    bool pwm = false;
    bool in1 = false;
    bool in2 = false;
    uint32_t duty_percent = 0;
};

constexpr uint32_t kEventRampDone = 1u << 0;
constexpr uint32_t kEventStopped = 1u << 1;
constexpr uint32_t kEventSoftStopBegun = 1u << 2;

// Brakes the bridge and starts the PWM timer with the output low. Call it first in setup().
bool begin();

// pulse_ms 0: run until stop() or the run limit. Otherwise the run ends after pulse_ms.
StartResult start(const motor_profile::Settings& settings, uint32_t pulse_ms);
void stop(StopReason reason);  // brake at once
bool is_running();             // true until the brake, so also during a soft stop

// Events since the last call (kEvent... bits) and the report they belong to.
uint32_t take_events(Report& report);

// True from a KEY press that stopped a run until the key is released again:
// that press must not start the next run.
bool key_stopped_run();

// What the outputs do right now (the PWM level is a single sample: only meaningful at 0 % or 100 %).
Outputs read_outputs();

}  // namespace motor_drive
