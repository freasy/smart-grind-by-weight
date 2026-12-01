#pragma once
#include <Arduino.h>
#include <atomic>
#include <esp_timer.h>
#include <functional>
#include "../config/constants.h"

// Forward declarations
struct GrindEventData;
enum class UIGrindEvent;

// Grinder motor switch. The motor pin is an LEDC PWM output:
// - start() / start_pulse() switch the motor on. With HW_MOTOR_SOFT_START_MS > 0
//   the duty ramps from HW_MOTOR_SOFT_START_DUTY_PERCENT to 100 % (esp_timer steps),
//   which keeps a DC motor's start current within the power supply. With 0 the pin
//   simply goes high, as a relay or SSR needs.
// - stop() is always immediate: the ramp is cancelled and the duty set to 0. With
//   an H-bridge (HW_MOTOR_IN1_PIN/IN2_PIN) the motor is braked (IN1 = IN2 = low);
//   a start sets IN1 high, IN2 low (forward).
// - A pulse ends on a one-shot esp_timer, so its length does not depend on the
//   grind control loop.
class Grinder {
private:
    int motor_pin;
    bool grinding;
    bool initialized;

    // Pulse state: pulse_active is owned by the calling task, pulse_ended_ is set
    // by the pulse timer when it has switched the motor off.
    bool pulse_active;
    std::atomic<bool> pulse_ended_{false};
    esp_timer_handle_t pulse_timer_ = nullptr;

    // Soft start: a periodic timer raises the duty one count per step.
    // motor_running_ and ramp_duty_ are guarded by motor_lock_.
    esp_timer_handle_t ramp_timer_ = nullptr;
    portMUX_TYPE motor_lock_ = portMUX_INITIALIZER_UNLOCKED;
    bool motor_running_ = false;
    uint32_t ramp_duty_ = 0;
    int64_t pulse_deadline_us_ = 0;  // end of the running pulse (esp_timer time), 0 = none

    // Motor settling tracking
    unsigned long motor_start_time;

    // Background indicator state (always compiled in)
    bool background_active;
    std::function<void(const GrindEventData&)> ui_event_callback;

    bool init_pwm();
    void motor_on(bool soft_start);
    void motor_off();
    void motor_off_locked();  // motor_lock_ held
    static void pulse_timer_callback(void* arg);
    static void ramp_timer_callback(void* arg);
    void emit_background_change(bool active);

public:
    void init(int pin);
    void start();
    void stop();

    // Runs the motor for duration_ms, then switches it off (soft start per HW_MOTOR_SOFT_START_PULSES)
    void start_pulse(uint32_t duration_ms);
    bool is_pulse_complete();

    bool is_grinding() const { return grinding; }
    bool is_initialized() const { return initialized; }
    bool is_motor_settled() const;

    // Background indicator setup (always compiled in)
    void set_ui_event_callback(const std::function<void(const GrindEventData&)>& callback);
};
