#include "calibration_flow.h"

#include <Arduino.h>
#include <cmath>
#include "../../config/constants.h"
#include "../../system/diagnostics_controller.h"
#include "../components/ui_operations.h"
#include "../ui_manager.h"

namespace {
// Noise check timings, from entering CalibrationStep::NOISE_CHECK
constexpr unsigned long kNoiseMinWaitMs = 3000;     // "checking" at least this long
constexpr unsigned long kNoiseStableWaitMs = 5000;  // quiet this long to pass
constexpr unsigned long kNoiseForcePassMs = 15000;  // passes anyway after this

bool same_value(float a, float b) {
    return a == b || (std::isnan(a) && std::isnan(b));
}
}  // namespace

CalibrationFlow::CalibrationFlow(UIManager* manager)
    : ui_manager_(manager) {}

void CalibrationFlow::start(float known_weight_g) {
    if (running_ && step_ == CalibrationStep::NOISE_CHECK) {
        restore_calibration_snapshot();  // starting over leaves the unfinished run
    }
    ++run_;  // completions of an earlier run are ignored from now on
    running_ = true;
    known_weight_g_ = known_weight_g;
    baseline_adc_ = 0;
    display_weight_g_ = 0.0f;
    enter_step(CalibrationStep::EMPTY);
    if (WeightSensor* sensor = weight_sensor()) {
        live_reading_ = sensor->get_raw_adc_instant();
    }
}

void CalibrationFlow::cancel() {
    if (!running_) {
        return;
    }
    if (step_ == CalibrationStep::NOISE_CHECK) {
        restore_calibration_snapshot();  // calibrated, not finished: keep the old calibration
    }
    end_run();
    ui_manager_->refresh_auto_action_settings();
}

void CalibrationFlow::confirm() {
    if (!action_enabled()) {
        return;
    }
    switch (step_) {
        case CalibrationStep::EMPTY:
            begin_tare();
            break;
        case CalibrationStep::WEIGHT:
            begin_calibration();
            break;
        case CalibrationStep::NOISE_CHECK:
            complete();
            break;
        case CalibrationStep::COMPLETE:
            end_run();  // Finish
            break;
    }
}

void CalibrationFlow::adjust_weight(int signed_steps) {
    ProfileController* profiles = ui_manager_->get_profile_controller();
    if (!running_ || signed_steps == 0 || !profiles) {
        return;
    }

    const float step_g = signed_steps > 0 ? USER_FINE_WEIGHT_ADJUSTMENT_G : -USER_FINE_WEIGHT_ADJUSTMENT_G;
    const int step_count = signed_steps > 0 ? signed_steps : -signed_steps;
    float weight_g = known_weight_g_;
    for (int i = 0; i < step_count; ++i) {
        weight_g = profiles->clamp_weight(weight_g + step_g);
    }

    set_known_weight(weight_g);
}

void CalibrationFlow::set_known_weight(float weight_g) {
    ProfileController* profiles = ui_manager_->get_profile_controller();
    if (!running_ || !profiles) {
        return;
    }
    weight_g = profiles->clamp_weight(weight_g);
    if (weight_g != known_weight_g_) {
        known_weight_g_ = weight_g;
        mark_changed();
    }
}

void CalibrationFlow::update() {
    if (!running_) {
        return;
    }

    reset_sustained_noise_diagnostic();

    WeightSensor* sensor = weight_sensor();
    if (!sensor) {
        return;
    }

    switch (step_) {
        case CalibrationStep::EMPTY:
            set_live_reading(sensor->get_raw_adc_instant());
            break;
        case CalibrationStep::WEIGHT:
            set_live_reading(sensor->get_raw_adc_instant());
            update_weight_detection();
            break;
        case CalibrationStep::NOISE_CHECK:
            update_noise_check(*sensor);
            break;
        case CalibrationStep::COMPLETE:
            set_display_weight(sensor->get_display_weight());
            break;
    }
}

bool CalibrationFlow::action_enabled() const {
    if (!running_) {
        return false;
    }
    switch (step_) {
        case CalibrationStep::EMPTY:
            return true;
        case CalibrationStep::WEIGHT:
            return weight_detected_;
        case CalibrationStep::NOISE_CHECK:
            return noise_check_passed();
        case CalibrationStep::COMPLETE:
            return true;
    }
    return false;
}

WeightSensor* CalibrationFlow::weight_sensor() const {
    HardwareManager* hardware = ui_manager_->get_hardware_manager();
    return hardware ? hardware->get_weight_sensor() : nullptr;
}

void CalibrationFlow::enter_step(CalibrationStep step) {
    step_ = step;
    weight_detected_ = false;  // WEIGHT: no action until update() sees the weight

    // The noise check starts over whenever a step is entered
    noise_step_enter_ms_ = millis();
    noise_ok_since_ms_ = 0;
    noise_status_ = NoiseStatus::CHECKING;
    stable_seconds_left_ = 0;
    noise_std_dev_g_ = kNoStdDev;

    mark_changed();
}

void CalibrationFlow::begin_tare() {
    const uint32_t run = run_;
    UIOperations::execute_tare(ui_manager_->get_hardware_manager(), [this, run]() {
        if (!is_current_run(run)) {
            return;  // cancelled or started over meanwhile
        }
        // Baseline for the weight detection, right after taring
        if (WeightSensor* sensor = weight_sensor()) {
            baseline_adc_ = sensor->get_raw_adc_instant();
        }
        enter_step(CalibrationStep::WEIGHT);
        ui_manager_->refresh_auto_action_settings();
        ui_manager_->on_calibration_flow_changed();
    });
}

void CalibrationFlow::begin_calibration() {
    const uint32_t run = run_;
    if (WeightSensor* sensor = weight_sensor()) {
        snapshot_ = {true, run, sensor->get_calibration_factor(), sensor->get_saved_calibration_weight()};
    }
    UIOperations::execute_calibration(ui_manager_->get_hardware_manager(), known_weight_g_, [this, run]() {
        if (!is_current_run(run)) {
            // Cancelled or started over meanwhile, but calibrate() has stored its
            // factor by now: put the earlier calibration back.
            if (snapshot_.run == run) {
                restore_calibration_snapshot();
            }
            return;
        }
        enter_step(CalibrationStep::NOISE_CHECK);
        ui_manager_->refresh_auto_action_settings();
        ui_manager_->on_calibration_flow_changed();
    });
}

void CalibrationFlow::restore_calibration_snapshot() {
    if (!snapshot_.valid) {
        return;
    }
    snapshot_.valid = false;
    if (WeightSensor* sensor = weight_sensor()) {
        sensor->restore_calibration(snapshot_.factor, snapshot_.known_weight_g);
    }
}

void CalibrationFlow::complete() {
    snapshot_.valid = false;  // the new calibration is kept
    WeightSensor* sensor = weight_sensor();
    if (sensor) {
        sensor->set_calibrated(true);
    }

    baseline_adc_ = 0;
    enter_step(CalibrationStep::COMPLETE);
    if (sensor) {
        display_weight_g_ = sensor->get_display_weight();
    }

    ui_manager_->refresh_auto_action_settings();
}

void CalibrationFlow::end_run() {
    running_ = false;
    baseline_adc_ = 0;
    weight_detected_ = false;
    mark_changed();
}

// The sustained-noise warning would fire while weights are placed and removed:
// it is reset for as long as the calibration runs.
void CalibrationFlow::reset_sustained_noise_diagnostic() {
    DiagnosticsController* diagnostics = ui_manager_->diagnostics_controller_.get();
    if (!diagnostics) {
        return;
    }

    auto active_diagnostics = diagnostics->get_active_diagnostics();
    for (const auto& diagnostic : active_diagnostics) {
        if (diagnostic.code == DiagnosticCode::LOAD_CELL_NOISY_SUSTAINED) {
            diagnostics->reset_diagnostic(DiagnosticCode::LOAD_CELL_NOISY_SUSTAINED);
            diagnostics->reset_noise_tracking();
            break;
        }
    }
}

// WEIGHT: the action needs the reading to have moved by
// HW_LOADCELL_CAL_MIN_ADC_VALUE from the baseline taken after the tare.
void CalibrationFlow::update_weight_detection() {
#if DEBUG_ENABLE_LOADCELL_MOCK
    const bool detected = true;  // always enabled with the mock driver (no weight to place)
#else
    int32_t adc_delta = abs(live_reading_ - baseline_adc_);
    const bool detected = adc_delta >= HW_LOADCELL_CAL_MIN_ADC_VALUE;
#endif
    if (detected != weight_detected_) {
        weight_detected_ = detected;
        mark_changed();
    }
}

// NOISE_CHECK: at least kNoiseMinWaitMs of "checking", then passes once the
// scale was quiet (WeightSensor::noise_level_diagnostic) for kNoiseStableWaitMs
// in a row, or anyway after kNoiseForcePassMs. Once passed it stays passed.
void CalibrationFlow::update_noise_check(WeightSensor& sensor) {
    const unsigned long now = millis();
    set_noise_std_dev(sensor.get_standard_deviation_g(GRIND_SCALE_PRECISION_SETTLING_TIME_MS));

    // Called every cycle: it tracks how long the scale has been quiet.
    const bool noise_ok = sensor.noise_level_diagnostic();

    if (noise_check_passed()) {
        return;
    }

    if (now - noise_step_enter_ms_ >= kNoiseForcePassMs) {
        set_noise_status(NoiseStatus::TOO_NOISY_FORCED, 0);
        return;
    }

    if (now - noise_step_enter_ms_ < kNoiseMinWaitMs) {
        noise_ok_since_ms_ = 0;
        set_noise_status(NoiseStatus::CHECKING, 0);
        return;
    }

    if (!noise_ok) {
        noise_ok_since_ms_ = 0;
        set_noise_status(NoiseStatus::TOO_NOISY_WAITING, 0);
        return;
    }

    if (noise_ok_since_ms_ == 0) {
        noise_ok_since_ms_ = now;
    }
    const unsigned long stable_ms = now - noise_ok_since_ms_;
    if (stable_ms >= kNoiseStableWaitMs) {
        set_noise_status(NoiseStatus::OK, 0);
    } else {
        const unsigned long remaining_ms = kNoiseStableWaitMs - stable_ms;
        set_noise_status(NoiseStatus::STABLE_COUNTDOWN, static_cast<unsigned>((remaining_ms + 999) / 1000));
    }
}

bool CalibrationFlow::noise_check_passed() const {
    return noise_status_ == NoiseStatus::OK || noise_status_ == NoiseStatus::TOO_NOISY_FORCED;
}

void CalibrationFlow::set_live_reading(int32_t raw) {
    if (raw != live_reading_) {
        live_reading_ = raw;
        mark_changed();
    }
}

void CalibrationFlow::set_display_weight(float weight_g) {
    if (!same_value(weight_g, display_weight_g_)) {
        display_weight_g_ = weight_g;
        mark_changed();
    }
}

void CalibrationFlow::set_noise_std_dev(float std_dev_g) {
    if (!same_value(std_dev_g, noise_std_dev_g_)) {
        noise_std_dev_g_ = std_dev_g;
        mark_changed();
    }
}

void CalibrationFlow::set_noise_status(NoiseStatus status, unsigned seconds_left) {
    if (status != noise_status_ || seconds_left != stable_seconds_left_) {
        noise_status_ = status;
        stable_seconds_left_ = seconds_left;
        mark_changed();
    }
}
