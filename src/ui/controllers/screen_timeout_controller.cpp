#include "screen_timeout_controller.h"

#include "../../config/constants.h"
#include "../../hardware/display_manager.h"
#include "../../hardware/hardware_manager.h"
#include "../ui_manager.h"
#include "../components/blocking_overlay.h"

ScreenTimeoutController::ScreenTimeoutController(UIManager* manager)
    : ui_manager_(manager), screen_dimmed_(false) {}

void ScreenTimeoutController::register_events() {}

void ScreenTimeoutController::update() {
    if (!ui_manager_) {
        return;
    }

    auto* hardware = ui_manager_->hardware_manager;
    if (!hardware) {
        return;
    }

    auto* display = hardware->get_display();
    if (!display) {
        return;
    }

    auto* touch_driver = display->get_touch_driver();
    if (!touch_driver) {
        return;
    }

    if (ui_manager_->state_machine && ui_manager_->state_machine->is_state(UIState::GRINDING)) {
        screensaver_.hide();
        if (screen_dimmed_) {
            float normal = USER_SCREEN_BRIGHTNESS_NORMAL;
            if (ui_manager_->menu_controller_) {
                normal = ui_manager_->menu_controller_->get_normal_brightness();
            }
            display->set_brightness(normal);
            screen_dimmed_ = false;
        }
        return;
    }

    uint32_t ms_since_touch = touch_driver->get_ms_since_last_touch();
    auto* sensor = hardware->get_weight_sensor();
    update_screensaver(ms_since_touch, sensor);
    bool recent_weight_activity = sensor &&
                                  sensor->weight_range_exceeds(USER_SCREEN_AUTO_DIM_TIMEOUT_MS,
                                                               USER_WEIGHT_ACTIVITY_THRESHOLD_G);

    bool should_dim = (ms_since_touch >= USER_SCREEN_AUTO_DIM_TIMEOUT_MS) && !recent_weight_activity;

    if (should_dim && !screen_dimmed_) {
        float dimmed = USER_SCREEN_BRIGHTNESS_DIMMED;
        if (ui_manager_->menu_controller_) {
            dimmed = ui_manager_->menu_controller_->get_screensaver_brightness();
        }
        display->set_brightness(dimmed);
        screen_dimmed_ = true;
    } else if (!should_dim && screen_dimmed_) {
        float normal = USER_SCREEN_BRIGHTNESS_NORMAL;
        if (ui_manager_->menu_controller_) {
            normal = ui_manager_->menu_controller_->get_normal_brightness();
        }
        display->set_brightness(normal);
        screen_dimmed_ = false;
    }
}

bool ScreenTimeoutController::screensaver_allowed() const {
    const StateMachine* state = ui_manager_->state_machine;
    if (!state) {
        return false;
    }
    // Idle screens only: the ready screen (or dashboard), the menus and value editing
    const bool idle_screen = state->is_state(UIState::READY) || state->is_state(UIState::MENU) ||
                             state->is_state(UIState::SETTINGS) || state->is_state(UIState::PROFILES) ||
                             state->is_state(UIState::EDIT);
    // The scale page only while no calibration runs (it needs the scale undisturbed
    // and its prompts on screen)
    const bool scale_idle = state->is_state(UIState::SCALE) && !ui_manager_->calibration_flow().running();
    // Not over a profile name keyboard either (portrait name page or landscape
    // profiles page): it is the largest page, and internal RAM is tightest
    // while it is open.
    return (idle_screen || scale_idle) && !ui_manager_->motor_test_running_ &&
           !BlockingOperationOverlay::getInstance().is_operation_active() &&
           !ui_manager_->profiles_keyboard_open();
}

void ScreenTimeoutController::update_screensaver(uint32_t ms_since_touch, const WeightSensor* sensor) {
    if (screensaver_.is_visible()) {
        // A touch on the screensaver closes it itself (and is swallowed). A weight
        // change wakes it too, so Start on Cup / Return on Removal keep working.
        const bool weight_wake = sensor && sensor->weight_range_exceeds(USER_SCREENSAVER_WEIGHT_WAKE_WINDOW_MS,
                                                                        USER_WEIGHT_ACTIVITY_THRESHOLD_G);
        if (!screensaver_allowed() || ms_since_touch < USER_SCREENSAVER_TIMEOUT_MS || weight_wake) {
            screensaver_.hide();
        }
        return;
    }

    const bool recent_weight_activity = sensor && sensor->weight_range_exceeds(USER_SCREENSAVER_TIMEOUT_MS,
                                                                               USER_WEIGHT_ACTIVITY_THRESHOLD_G);
    if (ms_since_touch >= USER_SCREENSAVER_TIMEOUT_MS && !recent_weight_activity && screensaver_allowed()) {
        screensaver_.show();
    }
}
