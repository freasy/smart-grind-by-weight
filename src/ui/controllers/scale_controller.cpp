#include "scale_controller.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include <Arduino.h>
#include <cstdio>
#include "../../system/heap_log.h"
#include "../components/ui_operations.h"
#include "../ui_manager.h"
#include "jog_adjust_controller.h"

namespace {
// Live values change faster than they can be read; these rates keep the label
// redraws low (each setter also skips an unchanged text).
constexpr uint32_t kLiveIntervalMs = 100;     // weight and raw ADC: 10 Hz
constexpr uint32_t kHealthIntervalMs = 1000;  // std dev, noise, calibrated, factor: 1 Hz

int direction_of(ScaleControl control) {
    switch (control) {
        case ScaleControl::MINUS:
            return -1;
        case ScaleControl::PLUS:
            return 1;
        default:
            return 0;
    }
}
}  // namespace

ScaleUIController::ScaleUIController(UIManager* manager)
    : ui_manager_(manager) {}

CalibrationFlow& ScaleUIController::flow() const {
    return ui_manager_->calibration_flow();
}

WeightSensor* ScaleUIController::weight_sensor() const {
    HardwareManager* hardware = ui_manager_->get_hardware_manager();
    return hardware ? hardware->get_weight_sensor() : nullptr;
}

// The known weight starts from the one used last time (100 g by default).
float ScaleUIController::saved_calibration_weight() const {
    WeightSensor* sensor = weight_sensor();
    return sensor ? sensor->get_saved_calibration_weight() : USER_CALIBRATION_REFERENCE_WEIGHT_G;
}

void ScaleUIController::on_state_changed(UIState new_state) {
    if (new_state != UIState::SCALE) {
        close_page();
    } else if (!screen_.is_created()) {
        open_page();
    }
}

void ScaleUIController::update() {
    if (!screen_.is_created() || leave_pending_) {
        return;  // not shown, or the page is being left
    }
    if (flow().revision() != drawn_revision_) {
        draw_calibration();
    }
    if (ui_manager_->is_screensaver_visible()) {
        // Nobody sees the page: no live reads. One refresh when it wakes.
        refresh_live_ = true;
        refresh_health_ = true;
        return;
    }
    show_scale_values();
}

// ---- Page ---------------------------------------------------------------------

// A dialog (OTA, export, ...) that returns to SCALE builds the page again with
// the stored entrance, on purpose: the same as the portrait calibration, which
// starts over after such a dialog.
void ScaleUIController::open_page() {
    const ScaleEntrance entrance = ui_manager_->scale_entrance();
    HardwareManager* hardware = ui_manager_->get_hardware_manager();
    const bool has_load_cell = hardware && hardware->has_load_cell();
    boot_entrance_ = entrance == ScaleEntrance::BOOT;

    screen_.create(on_page_event, this);
    screen_.set_back_to_home(boot_entrance_);
    if (has_load_cell && entrance != ScaleEntrance::AT_REST) {
        // Calibrate, or the boot without calibration: step 1 (which tares itself).
        // The boot entrance gets a new run here: leaving CALIBRATION for this page
        // cancelled the one the boot state started.
        flow().start(saved_calibration_weight());
    }
    refresh_live_ = true;
    refresh_health_ = true;
    draw_calibration();
    show_scale_values();
    log_internal_heap("scale page opened");

    if (has_load_cell && entrance == ScaleEntrance::AT_REST) {
        tare();  // once, as the menu's Scale page does when it opens
    }
}

// Every way out of SCALE ends here (Back, Finish or Cancel of the boot
// entrance, the OTA / export screen, a dialog, ...): nothing of the page
// survives it, and a running calibration counts as cancelled.
void ScaleUIController::close_page() {
    if (!screen_.is_created()) {
        return;
    }
    stop_jog();
    if (leave_pending_) {
        lv_async_call_cancel(run_leave, this);
        leave_pending_ = false;
    }
    CalibrationFlow& flow = this->flow();
    if (flow.running()) {
        flow.cancel();  // UIManager::switch_to_state has usually done so already
    }
    number_pad_.close();
    screen_.destroy();
    log_internal_heap("scale page closed");
}

// ---- Right: the calibration ---------------------------------------------------

void ScaleUIController::draw_calibration() {
    const CalibrationFlow& flow = this->flow();
    const bool running = flow.running();
    const CalibrationStep step = flow.step();

    if (running) {
        screen_.show_step(step, flow.action_enabled());
        draw_step_values(flow);
    } else {
        screen_.show_rest();
    }
    screen_.set_tare_enabled(!running);

    if (running != drawn_running_ || step != drawn_step_) {
        // Calibrate stored a new factor, Next set the calibrated flag: the
        // health rows show them with the next live values.
        refresh_health_ = true;
        drawn_running_ = running;
        drawn_step_ = step;
    }
    drawn_revision_ = flow.revision();
}

void ScaleUIController::draw_step_values(const CalibrationFlow& flow) {
    switch (flow.step()) {
        case CalibrationStep::EMPTY:
            break;  // instruction and action only
        case CalibrationStep::WEIGHT:
            screen_.set_known_weight(flow.known_weight());
            screen_.set_reading(flow.live_reading());
            break;
        case CalibrationStep::NOISE_CHECK:
            screen_.set_noise(flow.noise_status(), flow.stable_seconds_left(), flow.noise_std_dev());
            break;
        case CalibrationStep::COMPLETE:
            screen_.set_done_weight(flow.display_weight());
            break;
    }
}

// ---- Left: the scale ----------------------------------------------------------

void ScaleUIController::show_scale_values() {
    WeightSensor* sensor = weight_sensor();
    if (!sensor) {
        return;
    }
    const uint32_t now = millis();
    if (!refresh_live_ && now - live_shown_ms_ < kLiveIntervalMs) {
        return;
    }
    live_shown_ms_ = now;
    refresh_live_ = false;

    if (refresh_health_ || now - health_read_ms_ >= kHealthIntervalMs) {
        read_health(*sensor);
        health_read_ms_ = now;
        refresh_health_ = false;
    }

    screen_.set_weight(live_weight(*sensor));
    screen_.set_health(health_.calibrated, health_.std_dev_g, health_.noise_ok, sensor->get_raw_adc_instant(),
                       health_.factor);
}

void ScaleUIController::read_health(WeightSensor& sensor) {
    health_.calibrated = sensor.is_calibrated();
    health_.std_dev_g = sensor.get_standard_deviation_g(GRIND_SCALE_PRECISION_SETTLING_TIME_MS);
    health_.noise_ok = sensor.noise_level_diagnostic();
    health_.factor = sensor.get_calibration_factor();
}

// WeightSensor::get_display_weight() moves its display filter on every call.
// In step COMPLETE the flow reads it each cycle, so the page shows the flow's
// value there instead of reading it a second time.
float ScaleUIController::live_weight(WeightSensor& sensor) const {
    const CalibrationFlow& flow = this->flow();
    if (flow.running() && flow.step() == CalibrationStep::COMPLETE) {
        return flow.display_weight();
    }
    return sensor.get_display_weight();
}

// ---- Input --------------------------------------------------------------------

void ScaleUIController::on_page_event(lv_event_t* e) {
    if (auto* controller = static_cast<ScaleUIController*>(lv_event_get_user_data(e))) {
        controller->handle_event(e);
    }
}

void ScaleUIController::handle_event(lv_event_t* e) {
    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        stop_jog();  // a hold of - / + ends (any other control: nothing running)
        return;
    }
    if (leave_pending_) {
        return;  // leaving on the next cycle
    }
    if (number_pad_.is_open()) {
        if (number_pad_.handle_event(e) == NumberPad::Result::OK && known_weight_editable()) {
            flow().set_known_weight(number_pad_.value());
            draw_calibration();
        }
        return;
    }

    const ScaleControl control = screen_.control_of(lv_event_get_target_obj(e));
    switch (code) {
        case LV_EVENT_SHORT_CLICKED:  // - / +: one step (a hold sends LONG_PRESSED instead)
            if (const int direction = direction_of(control)) {
                adjust_known_weight(direction);
            }
            break;
        case LV_EVENT_LONG_PRESSED:
            if (const int direction = direction_of(control)) {
                start_jog(direction);
            }
            break;
        case LV_EVENT_CLICKED:
            handle_click(control);
            break;
        default:
            break;
    }
}

void ScaleUIController::handle_click(ScaleControl control) {
    switch (control) {
        case ScaleControl::BACK:
            stop_jog();
            leave_after_event();
            break;
        case ScaleControl::TARE:
            if (!flow().running()) {
                tare();  // greyed while a calibration runs
            }
            break;
        case ScaleControl::START:
            start_calibration();
            break;
        case ScaleControl::ACTION:
            confirm_step();
            break;
        case ScaleControl::CANCEL:
            cancel_calibration();
            break;
        case ScaleControl::KNOWN_WEIGHT:
            open_number_pad();
            break;
        default:
            break;  // - / + step on SHORT_CLICKED
    }
}

// The tare operation of the menu's Scale page; the overlay blocks input until
// it completes. The page may be gone by then (OTA / export took over).
void ScaleUIController::tare() {
    UIOperations::execute_tare(ui_manager_->get_hardware_manager(), [this]() {
        ui_manager_->refresh_auto_action_settings();
        if (screen_.is_created()) {
            refresh_live_ = true;  // the tared weight at once
            show_scale_values();
        }
    });
}

void ScaleUIController::start_calibration() {
    flow().start(saved_calibration_weight());
    draw_calibration();
}

// The step's action. Tare & next and Calibrate complete later (overlay), then
// the flow asks UIManager to redraw (update()); Next and Finish act at once.
void ScaleUIController::confirm_step() {
    CalibrationFlow& flow = this->flow();
    if (!flow.running()) {
        return;
    }
    flow.confirm();
    if (flow.running()) {
        draw_calibration();
    } else {
        end_calibration();  // Finish
    }
}

// Every step: no further steps; once Calibrate stored a new factor, the flow
// restores the previous calibration (CalibrationFlow::cancel).
void ScaleUIController::cancel_calibration() {
    CalibrationFlow& flow = this->flow();
    if (!flow.running()) {
        return;
    }
    stop_jog();
    flow.cancel();
    end_calibration();
}

void ScaleUIController::end_calibration() {
    if (boot_entrance_ && leave_after_event()) {
        return;  // to the dashboard; the page stays as it is until then
    }
    draw_calibration();  // the right side at rest
}

// ---- Known weight -------------------------------------------------------------

bool ScaleUIController::known_weight_editable() const {
    const CalibrationFlow& flow = this->flow();
    return flow.running() && flow.step() == CalibrationStep::WEIGHT;
}

// USER_FINE_WEIGHT_ADJUSTMENT_G per step, clamped by the flow.
void ScaleUIController::adjust_known_weight(int signed_steps) {
    if (!known_weight_editable()) {
        stop_jog();  // - / + only exist in step WEIGHT
        return;
    }
    flow().adjust_weight(signed_steps);
    draw_calibration();
}

void ScaleUIController::open_number_pad() {
    if (!known_weight_editable()) {
        return;
    }
    char limits_text[32];
    std::snprintf(limits_text, sizeof(limits_text), "%g to %g g", USER_MIN_TARGET_WEIGHT_G, USER_MAX_TARGET_WEIGHT_G);
    number_pad_.open(screen_.root(), "Known weight", "Calibration", limits_text, flow().known_weight(),
                     {USER_MIN_TARGET_WEIGHT_G, USER_MAX_TARGET_WEIGHT_G, true});
}

void ScaleUIController::start_jog(int direction) {
    JogAdjustController* jog = ui_manager_->jog_adjust_controller_.get();
    if (!jog || !known_weight_editable()) {
        return;
    }
    jog_active_ = true;
    jog->start(direction, on_jog_steps, this);
}

void ScaleUIController::stop_jog() {
    if (!jog_active_) {
        return;
    }
    jog_active_ = false;
    if (JogAdjustController* jog = ui_manager_->jog_adjust_controller_.get()) {
        jog->stop();
    }
}

void ScaleUIController::on_jog_steps(void* context, int signed_steps) {
    auto* controller = static_cast<ScaleUIController*>(context);
    if (controller && controller->jog_active_) {
        controller->adjust_known_weight(signed_steps);
    }
}

// ---- Leaving ------------------------------------------------------------------

UIState ScaleUIController::exit_state() const {
    return boot_entrance_ ? UIState::READY : ui_manager_->settings_home_state();
}

bool ScaleUIController::leave_after_event() {
    if (leave_pending_) {
        return true;
    }
    leave_pending_ = lv_async_call(run_leave, this) == LV_RESULT_OK;
    return leave_pending_;
}

void ScaleUIController::run_leave(void* user_data) {
    auto* controller = static_cast<ScaleUIController*>(user_data);
    controller->leave_pending_ = false;
    if (!controller->screen_.is_created()) {
        return;  // something else left the page meanwhile
    }
    controller->ui_manager_->switch_to_state(controller->exit_state());
}

#endif  // HW_DISPLAY_NATIVE_LAYOUT
