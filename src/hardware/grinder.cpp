#include "grinder.h"
#include "../controllers/grind_events.h"
#include "../config/constants.h"
#include <driver/gpio.h>
#include <driver/ledc.h>
#if DEBUG_ENABLE_LOADCELL_MOCK
#include "mock_hx711_driver.h"
#endif

namespace {
constexpr ledc_mode_t kMotorSpeedMode = static_cast<ledc_mode_t>(HW_MOTOR_LEDC_CHANNEL / SOC_LEDC_CHANNEL_NUM);
constexpr ledc_channel_t kMotorChannel = static_cast<ledc_channel_t>(HW_MOTOR_LEDC_CHANNEL % SOC_LEDC_CHANNEL_NUM);

// Duty 2^resolution keeps the output high for the whole period (fully on).
constexpr uint32_t kFullDuty = 1u << HW_MOTOR_PWM_RESOLUTION_BITS;
constexpr uint32_t kSoftStartDuty = kFullDuty * HW_MOTOR_SOFT_START_DUTY_PERCENT / 100;

// The ramp timer raises the duty by one count per step: (kFullDuty - kSoftStartDuty)
// steps spread over HW_MOTOR_SOFT_START_MS.
constexpr uint32_t kRampSteps = kFullDuty - kSoftStartDuty;
constexpr uint64_t kRampStepUs =
    static_cast<uint64_t>(HW_MOTOR_SOFT_START_MS) * 1000 / kRampSteps > 50
        ? static_cast<uint64_t>(HW_MOTOR_SOFT_START_MS) * 1000 / kRampSteps
        : 50;  // esp_timer's shortest period

constexpr bool kSoftStartEnabled = HW_MOTOR_SOFT_START_MS > 0;
constexpr bool kHasHBridge = HW_MOTOR_IN1_PIN >= 0 && HW_MOTOR_IN2_PIN >= 0;

// H-bridge direction inputs: IN1 high + IN2 low = forward, both low = brake.
void set_bridge(bool forward) {
    if (!kHasHBridge) {
        return;
    }
    // Plain register writes: also called inside the motor lock
    gpio_set_level(static_cast<gpio_num_t>(HW_MOTOR_IN2_PIN), 0);
    gpio_set_level(static_cast<gpio_num_t>(HW_MOTOR_IN1_PIN), forward ? 1 : 0);
}

void write_duty(uint32_t duty) {
    ledc_set_duty(kMotorSpeedMode, kMotorChannel, duty);
    ledc_update_duty(kMotorSpeedMode, kMotorChannel);  // takes effect at the next PWM period
}
}  // namespace

void Grinder::init(int pin) {
    motor_pin = pin;
    grinding = false;
    pulse_active = false;
    pulse_ended_ = false;
    motor_start_time = 0;

    // Initialize background indicator
    background_active = false;
    ui_event_callback = nullptr;

#if DEBUG_ENABLE_LOADCELL_MOCK
    initialized = true;
    return;
#endif

    initialized = init_pwm();
}

bool Grinder::init_pwm() {
    // Arduino's LEDC layer keeps the channel bookkeeping (the Guition backlight
    // uses it with an automatic channel); duty writes go straight to the IDF
    // driver on the same, fixed channel. The PWM output is driven low first, so
    // it is never live while the direction pins below change.
    if (!ledcAttachChannel(motor_pin, HW_MOTOR_PWM_FREQ_HZ, HW_MOTOR_PWM_RESOLUTION_BITS, HW_MOTOR_LEDC_CHANNEL)) {
        LOG_BLE("ERROR: Motor PWM setup failed on GPIO %d\n", motor_pin);
        return false;
    }
    write_duty(0);

    if (kHasHBridge) {
        // Brake until the first start. The pins' pull-ups hold the bridge idle
        // (IN1 = IN2 = high); with both outputs preloaded low, enabling IN2 before
        // IN1 passes through forward at 0 % duty (1,0) to brake (0,0), never reverse.
        set_bridge(false);
        pinMode(HW_MOTOR_IN2_PIN, OUTPUT);
        pinMode(HW_MOTOR_IN1_PIN, OUTPUT);
    }

    const esp_timer_create_args_t pulse_timer_args = {
        .callback = &Grinder::pulse_timer_callback,
        .arg = this,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "motor_pulse",
        .skip_unhandled_events = false,
    };
    const esp_timer_create_args_t ramp_timer_args = {
        .callback = &Grinder::ramp_timer_callback,
        .arg = this,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "motor_ramp",
        .skip_unhandled_events = true,  // a late step is simply the next step
    };
    esp_err_t timer_result = esp_timer_create(&pulse_timer_args, &pulse_timer_);
    if (timer_result == ESP_OK) {
        timer_result = esp_timer_create(&ramp_timer_args, &ramp_timer_);
    }
    if (timer_result != ESP_OK) {
        LOG_BLE("ERROR: Motor timer setup failed (%s)\n", esp_err_to_name(timer_result));
        return false;
    }

    if (kHasHBridge) {
        LOG_BLE("[MOTOR] H-bridge: PWM GPIO %d, IN1 GPIO %d, IN2 GPIO %d, braking stop\n", motor_pin,
                HW_MOTOR_IN1_PIN, HW_MOTOR_IN2_PIN);
    }
    if (kSoftStartEnabled) {
        LOG_BLE("[MOTOR] GPIO %d, PWM %d Hz: soft start %d%% -> 100%% in %lu ms%s\n", motor_pin,
                HW_MOTOR_PWM_FREQ_HZ, HW_MOTOR_SOFT_START_DUTY_PERCENT,
                (unsigned long)(kRampSteps * kRampStepUs / 1000),
                HW_MOTOR_SOFT_START_PULSES ? "" : " (pulses start at full duty)");
    } else {
        LOG_BLE("[MOTOR] GPIO %d: on/off switching (no soft start)\n", motor_pin);
    }
    return true;
}

// The duty and the bridge are only changed under motor_lock_, so a ramp step that
// runs late (esp_timer task) can never switch a stopped motor on again.
void Grinder::motor_on(bool soft_start) {
    const bool ramp = soft_start && kSoftStartEnabled;
    esp_timer_stop(ramp_timer_);  // a ramp may still run from the last start

    portENTER_CRITICAL(&motor_lock_);
    motor_running_ = true;
    ramp_duty_ = ramp ? kSoftStartDuty : kFullDuty;
    set_bridge(true);  // forward; the duty sets the speed
    write_duty(ramp_duty_);
    portEXIT_CRITICAL(&motor_lock_);

    if (ramp && esp_timer_start_periodic(ramp_timer_, kRampStepUs) != ESP_OK) {
        // No ramp timer: run at full duty rather than stay at the start duty
        portENTER_CRITICAL(&motor_lock_);
        if (motor_running_) {
            ramp_duty_ = kFullDuty;
            write_duty(ramp_duty_);
        }
        portEXIT_CRITICAL(&motor_lock_);
        LOG_BLE("ERROR: Motor ramp timer failed, full duty\n");
    }
}

void Grinder::motor_off() {
    portENTER_CRITICAL(&motor_lock_);
    motor_off_locked();
    portEXIT_CRITICAL(&motor_lock_);
}

void Grinder::motor_off_locked() {
    motor_running_ = false;
    pulse_deadline_us_ = 0;  // any stop also ends a pulse
    set_bridge(false);       // H-bridge: brake at once, whatever the PWM input does
    write_duty(0);
    esp_timer_stop(ramp_timer_);  // not running: ESP_ERR_INVALID_STATE, nothing to do
}

void Grinder::ramp_timer_callback(void* arg) {
    // esp_timer task: one step of the soft start. The timer is stopped inside the
    // lock, so a start that follows can re-arm it without this callback stopping
    // the new ramp.
    auto* grinder = static_cast<Grinder*>(arg);

    portENTER_CRITICAL(&grinder->motor_lock_);
    bool ramp_done = !grinder->motor_running_;  // stopped meanwhile: the duty stays 0
    if (!ramp_done) {
        grinder->ramp_duty_ = grinder->ramp_duty_ + 1 < kFullDuty ? grinder->ramp_duty_ + 1 : kFullDuty;
        write_duty(grinder->ramp_duty_);
        ramp_done = grinder->ramp_duty_ >= kFullDuty;
    }
    if (ramp_done) {
        esp_timer_stop(grinder->ramp_timer_);
    }
    portEXIT_CRITICAL(&grinder->motor_lock_);
}

void Grinder::pulse_timer_callback(void* arg) {
    // esp_timer task: end of a pulse. A callback that runs late, after the next
    // pulse already started, comes before that pulse's deadline and is ignored.
    auto* grinder = static_cast<Grinder*>(arg);

    portENTER_CRITICAL(&grinder->motor_lock_);
    const bool this_pulse_ends = grinder->pulse_deadline_us_ != 0 &&
                                 esp_timer_get_time() >= grinder->pulse_deadline_us_;
    if (this_pulse_ends) {
        grinder->motor_off_locked();
    }
    portEXIT_CRITICAL(&grinder->motor_lock_);

    if (this_pulse_ends) {
        grinder->pulse_ended_.store(true);
    }
}

void Grinder::start() {
#if DEBUG_ENABLE_LOADCELL_MOCK
    if (!initialized) return;
    MockHX711Driver::notify_grinder_start();
    pulse_active = false;
    grinding = true;
    motor_start_time = millis();
    emit_background_change(true);
    return;
#endif
    if (!initialized) return;
    if (grinding && !pulse_active) {
        return;  // already running: a second start would restart the ramp
    }

    // A continuous run replaces a pulse
    esp_timer_stop(pulse_timer_);
    pulse_active = false;
    motor_start_time = millis();

    motor_on(true);
    grinding = true;
    emit_background_change(true);
}

void Grinder::stop() {
#if DEBUG_ENABLE_LOADCELL_MOCK
    if (!initialized) return;
    MockHX711Driver::notify_grinder_stop();
    grinding = false;
    pulse_active = false;
    emit_background_change(false);
    return;
#endif
    if (!initialized) return;

    esp_timer_stop(pulse_timer_);  // not running: ESP_ERR_INVALID_STATE, nothing to do
    motor_off();

    grinding = false;
    pulse_active = false;
    emit_background_change(false);
}

void Grinder::start_pulse(uint32_t duration_ms) {
#if DEBUG_ENABLE_LOADCELL_MOCK
    if (!initialized) return;
    MockHX711Driver::notify_pulse(duration_ms);
    pulse_active = true;
    grinding = true;
    motor_start_time = millis();
    emit_background_change(true);
    return;
#endif
    if (!initialized) return;

    esp_timer_stop(pulse_timer_);
    portENTER_CRITICAL(&motor_lock_);
    pulse_deadline_us_ = 0;  // a late callback of the last pulse must not end this one
    portEXIT_CRITICAL(&motor_lock_);
    pulse_ended_.store(false);
    pulse_active = true;
    grinding = true;
    motor_start_time = millis();

    motor_on(HW_MOTOR_SOFT_START_PULSES != 0);
    const uint64_t duration_us = static_cast<uint64_t>(duration_ms) * 1000;
    portENTER_CRITICAL(&motor_lock_);
    pulse_deadline_us_ = esp_timer_get_time() + static_cast<int64_t>(duration_us);  // the timer fires at or after it
    portEXIT_CRITICAL(&motor_lock_);

    const esp_err_t result = esp_timer_start_once(pulse_timer_, duration_us);
    if (result != ESP_OK) {
        // Without the timer the pulse would not end: switch off at once.
        LOG_BLE("ERROR: Motor pulse timer failed (%s), motor off\n", esp_err_to_name(result));
        motor_off();
        pulse_ended_.store(true);
    }
    emit_background_change(true);
}

bool Grinder::is_pulse_complete() {
#if DEBUG_ENABLE_LOADCELL_MOCK
    if (!pulse_active) return true;
    if (!MockHX711Driver::is_pulse_active()) {
        pulse_active = false;
        grinding = false;
        emit_background_change(false);
        return true;
    }
    return false;
#endif
    if (!pulse_active) return true;

    if (pulse_ended_.load()) {
        pulse_active = false;
        grinding = false;
        emit_background_change(false);
        return true;
    }
    return false;
}

bool Grinder::is_motor_settled() const {
    // Return true if sufficient time has passed since motor start
    if (motor_start_time == 0) {
        return false;  // Motor has never started
    }
    return (millis() - motor_start_time) >= HW_GRINDER_SETTLING_TIME_MS;
}

void Grinder::set_ui_event_callback(const std::function<void(const GrindEventData&)>& callback) {
    ui_event_callback = callback;
}

void Grinder::emit_background_change(bool active) {
    if (background_active == active) {
        return; // No change
    }

    background_active = active;

    if (ui_event_callback) {
        // Properly initialize all required fields to prevent null pointer crashes
        GrindEventData event_data = {};
        event_data.event = UIGrindEvent::BACKGROUND_CHANGE;
        event_data.phase = GrindPhase::IDLE;  // Safe default
        event_data.current_weight = 0.0f;
        event_data.progress_percent = 0;
        event_data.phase_display_text = "BACKGROUND";  // Safe string for logging
        event_data.show_taring_text = false;
        event_data.background_active = active;

        ui_event_callback(event_data);

        LOG_BLE("[Grinder] Background change: %s\n", active ? "ACTIVE" : "INACTIVE");
    }
}
