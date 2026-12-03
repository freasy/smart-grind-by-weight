#include "motor_drive.h"

#include <Arduino.h>
#include <HardwareTimer.h>

#include "PeripheralPins.h"
#include "board_pins.h"

namespace motor_drive {
namespace {

using board_pins::kKey;
using board_pins::kMotorIn1;
using board_pins::kMotorIn2;
using board_pins::kMotorPwm;
using motor_profile::Ramp;
using motor_profile::StopMode;

constexpr uint32_t kKeyDebounceMs = 20;
constexpr uint32_t kBrakeBeforeReversingMs = 500;  // DFRobot asks for more than 100 ms

HardwareTimer pwm_timer;      // set up in begin()
TIM_TypeDef* tim = nullptr;   // nullptr: begin() has not succeeded
uint32_t channel = 0;
uint32_t pwm_freq_hz = 0;
uint32_t pwm_period_ticks = 0;

// Everything below is shared with the PWM period interrupt. Code outside the
// interrupt changes it with interrupts off.
struct Run {
    volatile bool running = false;
    bool ramping = false;
    bool pulse = false;
    Ramp ramp;
    uint32_t period = 0;          // PWM periods since the start
    uint32_t stop_at_period = 0;  // end of the pulse, or the run limit
    // Soft stop: how this run ends by itself, and its progress
    StopMode stop_mode = StopMode::Brake;
    uint32_t soft_stop_periods = 0;   // planned length, 0 = brake at once
    bool stopping = false;            // soft stop in progress
    uint32_t stop_period = 0;         // PWM periods since it began
    uint32_t stop_start_compare = 0;  // duty it ramps down from (0 for StopMode::PwmOff)
    StopReason soft_stop_reason = StopReason::None;
    volatile uint32_t events = 0;
    Report report;
};
Run run;

struct StopKey {
    uint32_t debounce_periods = 1;
    uint32_t pressed_periods = 0;
    uint32_t released_periods = 0;
    bool armed = false;                 // released since it last started or stopped a run
    volatile bool stopped_run = false;
};
StopKey stop_key;

bool ran_before = false;
bool last_run_was_reverse = false;

void set_compare(uint32_t ticks) {
    switch (channel) {
        case 1: LL_TIM_OC_SetCompareCH1(tim, ticks); break;
        case 2: LL_TIM_OC_SetCompareCH2(tim, ticks); break;
        case 3: LL_TIM_OC_SetCompareCH3(tim, ticks); break;
        default: LL_TIM_OC_SetCompareCH4(tim, ticks); break;
    }
}

// The compare value the timer is set to (while ramping: the one of the next period).
uint32_t get_compare() {
    switch (channel) {
        case 1: return LL_TIM_OC_GetCompareCH1(tim);
        case 2: return LL_TIM_OC_GetCompareCH2(tim);
        case 3: return LL_TIM_OC_GetCompareCH3(tim);
        default: return LL_TIM_OC_GetCompareCH4(tim);
    }
}

uint32_t duty_percent() {
    return pwm_period_ticks == 0 ? 0 : get_compare() * 100 / pwm_period_ticks;
}

// The compare and reload registers are preloaded: an update event makes new
// values take effect and restarts the PWM period. It raises no interrupt
// (update source = counter overflow only, see begin()).
void apply_registers_now() {
    LL_TIM_GenerateEvent_UPDATE(tim);
}

void brake() {
    digitalWriteFast(kMotorIn1, LOW);
    digitalWriteFast(kMotorIn2, LOW);
}

void set_direction(bool reverse) {
    // Never both inputs high: the one that must be low goes low first
    if (reverse) {
        digitalWriteFast(kMotorIn1, LOW);
        digitalWriteFast(kMotorIn2, HIGH);
    } else {
        digitalWriteFast(kMotorIn2, LOW);
        digitalWriteFast(kMotorIn1, HIGH);
    }
}

// The end of the motor-on time: what the driver was given, and for how long.
void record_end_of_run() {
    run.report.in1_at_stop = digitalReadFast(kMotorIn1) != 0;
    run.report.in2_at_stop = digitalReadFast(kMotorIn2) != 0;
    run.report.duty_percent_at_stop = duty_percent();
    run.report.on_periods = run.period;
}

// Brake at once. Interrupt context, or interrupts off.
void stop_now(StopReason reason) {
    if (run.stopping) {
        run.report.soft_stop_periods = run.stop_period;  // the run's end was recorded when the soft stop began
    } else {
        record_end_of_run();
    }

    brake();  // stops the motor at once, whatever the PWM input does
    set_compare(0);
    apply_registers_now();
    run.running = false;
    run.ramping = false;
    run.stopping = false;
    run.report.stop_ms = millis();
    run.report.reason = reason;
    run.events |= kEventStopped;
}

// The run ends by itself: brake at once, or begin the soft stop it was started
// with. Interrupt context.
void end_run(StopReason reason) {
    if (run.soft_stop_periods == 0) {
        stop_now(reason);
        return;
    }
    record_end_of_run();
    run.report.soft_stop = true;
    run.report.stop_mode = run.stop_mode;
    run.report.soft_stop_ms = millis();
    run.ramping = false;
    run.stopping = true;
    run.stop_period = 0;
    run.soft_stop_reason = reason;
    if (run.stop_mode == StopMode::PwmOff) {
        run.stop_start_compare = 0;
        set_compare(0);
        apply_registers_now();  // PWM low now, not at the end of the period
    } else {
        // Preloaded: the period that has just begun keeps the old duty, the ramp
        // takes effect from the next one
        run.stop_start_compare = get_compare();
        set_compare(motor_profile::ramp_down_compare(run.stop_start_compare, run.soft_stop_periods, 1));
    }
    run.events |= kEventSoftStopBegun;
}

// Once per PWM period, also while the motor is off. True when the KEY has been
// held long enough to stop a run (a press that started the run does not count
// until the key was released).
bool update_stop_key() {
    const uint32_t debounce = stop_key.debounce_periods;
    if (digitalReadFast(kKey) != 0) {
        stop_key.released_periods = 0;
        if (stop_key.pressed_periods < debounce) {
            ++stop_key.pressed_periods;
        }
        return stop_key.armed && stop_key.pressed_periods >= debounce;
    }
    stop_key.pressed_periods = 0;
    if (stop_key.released_periods < debounce) {
        ++stop_key.released_periods;
    }
    if (stop_key.released_periods >= debounce) {
        stop_key.armed = true;
        stop_key.stopped_run = false;
    }
    return false;
}

// Timer update interrupt: one call at the end of every PWM period.
void on_pwm_period() {
    const bool key_stop = update_stop_key();
    if (!run.running) {
        return;
    }
    if (key_stop) {
        stop_key.armed = false;
        stop_key.stopped_run = true;
        stop_now(StopReason::Key);
        return;
    }
    if (run.stopping) {
        run.stop_period = run.stop_period + 1;
        if (run.stop_period >= run.soft_stop_periods) {
            stop_now(run.soft_stop_reason);
            return;
        }
        set_compare(motor_profile::ramp_down_compare(run.stop_start_compare, run.soft_stop_periods,
                                                     run.stop_period + 1));
        return;
    }

    run.period = run.period + 1;
    if (run.period >= run.stop_at_period) {
        end_run(run.pulse ? StopReason::PulseDone : StopReason::RunLimit);
        return;
    }
    if (run.ramping) {
        // Preloaded: the value written now is the duty of the period after the
        // one that has just begun.
        const uint32_t next_period = run.period + 1;
        set_compare(motor_profile::ramp_compare(run.ramp, next_period));
        if (next_period >= run.ramp.periods) {
            run.ramping = false;
            run.report.ramp_done_ms = millis();
            run.events |= kEventRampDone;
        }
    }
}

// Motor off only: the compare value is 0, so the output stays low throughout.
void set_frequency(uint32_t freq_hz) {
    pwm_timer.setOverflow(freq_hz, HERTZ_FORMAT);  // prescaler and reload value
    apply_registers_now();
    pwm_period_ticks = pwm_timer.getOverflow(TICK_FORMAT);
    pwm_freq_hz = freq_hz;
    const uint32_t debounce = motor_profile::periods_for_ms(kKeyDebounceMs, freq_hz);
    stop_key.debounce_periods = debounce > 0 ? debounce : 1;
}

}  // namespace

bool begin() {
    // Brake first: with IN1 = IN2 = low the DRI0042 stays stopped whatever its PWM
    // input sees while the timer pin is set up below. The output registers are 0
    // after reset, so the pins drive low from the moment they become outputs.
    pinMode(pinNametoDigitalPin(kMotorIn1), OUTPUT);
    pinMode(pinNametoDigitalPin(kMotorIn2), OUTPUT);
    brake();
    pinMode(pinNametoDigitalPin(kKey), INPUT_PULLDOWN);

    auto* const instance = static_cast<TIM_TypeDef*>(pinmap_peripheral(kMotorPwm, PinMap_TIM));
    if (instance == nullptr) {
        return false;
    }
    channel = STM_PIN_CHANNEL(pinmap_function(kMotorPwm, PinMap_TIM));

    pwm_timer.setup(instance);
    // Update events from software (apply_registers_now) must not count as a period
    LL_TIM_SetUpdateSource(instance, LL_TIM_UPDATESOURCE_COUNTER);
    pwm_timer.setCaptureCompare(channel, 0, TICK_COMPARE_FORMAT);
    pwm_timer.setMode(channel, TIMER_OUTPUT_COMPARE_PWM1, kMotorPwm);
    // The core's pin map pulls timer pins up. Pull down instead: should the timer
    // output ever be switched off, the motor's PWM input still reads low.
    LL_GPIO_SetPinPull(get_GPIO_Port(STM_PORT(kMotorPwm)), STM_LL_GPIO_PIN(kMotorPwm), LL_GPIO_PULL_DOWN);

    tim = instance;
    set_frequency(motor_profile::kPwmFreqHz.initial);
    // Above USB (priority 1): a period interrupt that comes late would stretch
    // a pulse or the run limit.
    pwm_timer.setInterruptPriority(0, 0);
    pwm_timer.attachInterrupt(on_pwm_period);
    pwm_timer.resume();
    return true;
}

StartResult start(const motor_profile::Settings& settings, uint32_t pulse_ms) {
    if (tim == nullptr) {
        return StartResult::NotReady;
    }
    if (run.running) {
        return StartResult::AlreadyRunning;
    }
    if (ran_before && settings.reverse != last_run_was_reverse &&
        millis() - run.report.stop_ms < kBrakeBeforeReversingMs) {
        return StartResult::BrakeBeforeReversing;
    }

    if (settings.freq_hz != pwm_freq_hz) {
        set_frequency(settings.freq_hz);
    }
    const bool with_ramp = pulse_ms == 0 || settings.soft_start_pulses;
    const Ramp ramp = motor_profile::make_ramp(settings.start_percent, settings.end_percent,
                                               with_ramp ? settings.ramp_ms : 0, pwm_freq_hz, pwm_period_ticks);
    uint32_t stop_at_period = motor_profile::periods_for_ms(settings.run_limit_s * 1000, pwm_freq_hz);
    if (pulse_ms != 0) {
        const uint32_t pulse_periods = motor_profile::periods_for_ms(pulse_ms, pwm_freq_hz);
        stop_at_period = pulse_periods < stop_at_period ? pulse_periods : stop_at_period;
    }
    if (stop_at_period == 0) {
        stop_at_period = 1;
    }

    noInterrupts();
    run.ramp = ramp;
    run.ramping = ramp.periods > 0;
    run.pulse = pulse_ms != 0;
    run.period = 0;
    run.stop_at_period = stop_at_period;
    run.stop_mode = settings.stop_mode;
    run.soft_stop_periods = settings.stop_mode == StopMode::Brake
                                ? 0
                                : motor_profile::periods_for_ms(settings.stop_ms, pwm_freq_hz);
    run.stopping = false;
    run.stop_period = 0;
    run.events = 0;
    run.report = Report{};
    run.report.start_ms = millis();
    run.report.freq_hz = pwm_freq_hz;
    if (digitalReadFast(kKey) != 0) {
        stop_key.armed = false;  // this press started the run: it must be released before it can stop it
    }

    set_direction(settings.reverse);
    set_compare(motor_profile::ramp_compare(ramp, 0));
    apply_registers_now();                              // period 0 starts here with the start duty
    LL_TIM_ClearFlag_UPDATE(tim);                       // an overflow from before the start is not a period
    set_compare(motor_profile::ramp_compare(ramp, 1));  // preloaded for period 1
    run.running = true;
    interrupts();

    ran_before = true;
    last_run_was_reverse = settings.reverse;
    return StartResult::Started;
}

void stop(StopReason reason) {
    noInterrupts();
    if (run.running) {
        stop_now(reason);
    }
    interrupts();
}

bool is_running() {
    return run.running;
}

uint32_t take_events(Report& report) {
    noInterrupts();
    const uint32_t events = run.events;
    run.events = 0;
    report = run.report;
    interrupts();
    return events;
}

bool key_stopped_run() {
    return stop_key.stopped_run;
}

Outputs read_outputs() {
    Outputs outputs;
    if (tim == nullptr) {
        return outputs;
    }
    outputs.pwm = digitalReadFast(kMotorPwm) != 0;
    outputs.in1 = digitalReadFast(kMotorIn1) != 0;
    outputs.in2 = digitalReadFast(kMotorIn2) != 0;
    outputs.duty_percent = duty_percent();
    return outputs;
}

}  // namespace motor_drive
