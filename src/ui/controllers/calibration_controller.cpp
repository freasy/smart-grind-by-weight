#include "calibration_controller.h"

#include <Arduino.h>
#include "../../config/constants.h"
#include "../ui_manager.h"

CalibrationUIController::CalibrationUIController(UIManager* manager)
    : ui_manager_(manager) {}

void CalibrationUIController::register_events() {
    if (!ui_manager_) {
        return;
    }

    auto ok_btn = ui_manager_->calibration_screen.get_ok_button();
    if (ok_btn) {
        lv_obj_add_event_cb(ok_btn, [](lv_event_t* e) {
            if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
            static_cast<CalibrationUIController*>(lv_event_get_user_data(e))->handle_ok();
        }, LV_EVENT_CLICKED, this);
    }

    auto cancel_btn = ui_manager_->calibration_screen.get_cancel_button();
    if (cancel_btn) {
        lv_obj_add_event_cb(cancel_btn, [](lv_event_t* e) {
            if (lv_event_get_code(e) != LV_EVENT_CLICKED) return;
            static_cast<CalibrationUIController*>(lv_event_get_user_data(e))->handle_cancel();
        }, LV_EVENT_CLICKED, this);
    }

    auto plus_btn = ui_manager_->calibration_screen.get_plus_btn();
    if (plus_btn) {
        lv_obj_add_event_cb(plus_btn, [](lv_event_t* e) {
            static_cast<CalibrationUIController*>(lv_event_get_user_data(e))->handle_plus(lv_event_get_code(e));
        }, LV_EVENT_ALL, this);
    }

    auto minus_btn = ui_manager_->calibration_screen.get_minus_btn();
    if (minus_btn) {
        lv_obj_add_event_cb(minus_btn, [](lv_event_t* e) {
            static_cast<CalibrationUIController*>(lv_event_get_user_data(e))->handle_minus(lv_event_get_code(e));
        }, LV_EVENT_ALL, this);
    }
}

void CalibrationUIController::redraw() {
    draw(true);
}

void CalibrationUIController::update() {
    if (ui_manager_ && ui_manager_->calibration_flow().revision() != drawn_revision_) {
        draw(false);
    }
}

void CalibrationUIController::handle_ok() {
    if (!ui_manager_) return;

    CalibrationFlow& flow = ui_manager_->calibration_flow();
    flow.confirm();
    if (!flow.running()) {
        return_to_settings();  // Finish
        return;
    }
    update();
}

void CalibrationUIController::handle_cancel() {
    if (!ui_manager_) return;

    ui_manager_->calibration_flow().cancel();
    return_to_settings();
}

void CalibrationUIController::handle_plus(lv_event_code_t code) {
    handle_weight_button(code, 1);
}

void CalibrationUIController::handle_minus(lv_event_code_t code) {
    handle_weight_button(code, -1);
}

// A tap is one step, a hold jogs (JogAdjustController changes the flow's
// known weight while the state is CALIBRATION).
void CalibrationUIController::handle_weight_button(lv_event_code_t code, int direction) {
    if (!ui_manager_) return;

    if (code == LV_EVENT_CLICKED) {
        ui_manager_->calibration_flow().adjust_weight(direction);
        update();
    } else if (code == LV_EVENT_LONG_PRESSED) {
        if (ui_manager_->jog_adjust_controller_) {
            ui_manager_->jog_adjust_controller_->start(direction);
        }
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        if (ui_manager_->jog_adjust_controller_) {
            ui_manager_->jog_adjust_controller_->stop();
        }
    }
}

void CalibrationUIController::return_to_settings() {
    ui_manager_->set_current_tab(ui_manager_->menu_tab_index());
    ui_manager_->switch_to_state(ui_manager_->settings_home_state());
}

// The step's layout is set when the step changes; the values every time the
// flow moved (each screen setter leaves an unchanged text alone).
void CalibrationUIController::draw(bool whole_screen) {
    if (!ui_manager_) {
        return;
    }

    const CalibrationFlow& flow = ui_manager_->calibration_flow();
    CalibrationScreen& screen = ui_manager_->calibration_screen;
    const CalibrationStep step = flow.step();

    if (whole_screen || step != drawn_step_) {
        screen.set_step(step);
        drawn_step_ = step;
    }

    switch (step) {
        case CalibrationStep::EMPTY:
            screen.show_raw_reading(flow.live_reading());
            break;
        case CalibrationStep::WEIGHT:
            screen.show_known_weight(flow.known_weight());
            break;
        case CalibrationStep::NOISE_CHECK:
            screen.update_noise_metric(flow.noise_std_dev());
            draw_noise_status(screen, flow);
            break;
        case CalibrationStep::COMPLETE:
            screen.show_weight(flow.display_weight());
            break;
    }
    screen.set_ok_button_enabled(flow.action_enabled());

    drawn_revision_ = flow.revision();
}

void CalibrationUIController::draw_noise_status(CalibrationScreen& screen, const CalibrationFlow& flow) {
    switch (flow.noise_status()) {
        case NoiseStatus::CHECKING:
            screen.update_noise_status("Status: Checking...", lv_color_hex(THEME_COLOR_TEXT_SECONDARY));
            break;
        case NoiseStatus::STABLE_COUNTDOWN: {
            char status_text[48];
            snprintf(status_text, sizeof(status_text), "Status: Stable (%us)", flow.stable_seconds_left());
            screen.update_noise_status(status_text, lv_color_hex(THEME_COLOR_TEXT_PRIMARY));
            break;
        }
        case NoiseStatus::OK:
            screen.update_noise_status("Status: OK", lv_color_hex(THEME_COLOR_SUCCESS));
            break;
        case NoiseStatus::TOO_NOISY_WAITING:
            screen.update_noise_status("Status: Too noisy", lv_color_hex(THEME_COLOR_ERROR));
            break;
        case NoiseStatus::TOO_NOISY_FORCED:
            screen.update_noise_status("Status: Too noisy", lv_color_hex(THEME_COLOR_WARNING));
            break;
    }
}
