#include "menu_controller.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <Preferences.h>
#include <esp_err.h>
#include <esp_system.h>
#include <nvs_flash.h>
#include <cstdint>
#include "../../config/constants.h"
#include "../../controllers/grind_controller.h"
#include "../../controllers/grind_mode_traits.h"
#include "../../logging/grind_logging.h"
#include "../../system/diagnostics_controller.h"
#include "../../system/statistics_manager.h"
#include "../components/blocking_overlay.h"
#include "../components/ui_operations.h"
#include "../event_bridge_lvgl.h"
#include "../ui_helpers.h"
#include "../ui_manager.h"
#include "../screens/menu_screen.h"
#include "settings_actions.h"

MenuUIController::MenuUIController(UIManager* manager)
    : ui_manager_(manager) {}

void MenuUIController::register_events() {
    if (!ui_manager_) {
        return;
    }

    using ET = EventBridgeLVGL::EventType;

    EventBridgeLVGL::register_handler(ET::MENU_CALIBRATE, [this](lv_event_t*) { handle_calibrate(); });
    EventBridgeLVGL::register_handler(ET::MENU_RESET, [this](lv_event_t*) { handle_reset(); });
    EventBridgeLVGL::register_handler(ET::MENU_PURGE, [this](lv_event_t*) { handle_purge(); });
    EventBridgeLVGL::register_handler(ET::MENU_MOTOR_TEST, [this](lv_event_t*) { handle_motor_test(); });
    EventBridgeLVGL::register_handler(ET::MENU_SCALE_OPEN, [this](lv_event_t*) { handle_scale_open(); });
    EventBridgeLVGL::register_handler(ET::MENU_SCALE_TARE, [this](lv_event_t*) { handle_scale_tare(); });
    EventBridgeLVGL::register_handler(ET::MENU_AUTOTUNE, [this](lv_event_t*) { handle_autotune(); });
    EventBridgeLVGL::register_handler(ET::MENU_DIAGNOSTIC_RESET, [this](lv_event_t*) { handle_diagnostics_reset(); });
    EventBridgeLVGL::register_handler(ET::MENU_BACK, [this](lv_event_t*) { handle_back(); });
    EventBridgeLVGL::register_handler(ET::MENU_REFRESH_STATS, [this](lv_event_t*) { handle_refresh_stats(); });

    EventBridgeLVGL::register_handler(ET::BLE_TOGGLE, [this](lv_event_t*) { handle_ble_toggle(); });
    EventBridgeLVGL::register_handler(ET::BLE_STARTUP_TOGGLE, [this](lv_event_t*) { handle_ble_startup_toggle(); });
    EventBridgeLVGL::register_handler(ET::LOGGING_TOGGLE, [this](lv_event_t*) { handle_logging_toggle(); });

    EventBridgeLVGL::register_handler(ET::LOAD_CELL_TOGGLE, [this](lv_event_t*) { handle_load_cell_toggle(); });
    EventBridgeLVGL::register_handler(ET::GRIND_MODE_SWIPE_TOGGLE, [this](lv_event_t*) { handle_grind_mode_swipe_toggle(); });
    EventBridgeLVGL::register_handler(ET::GRIND_MODE_RADIO_BUTTON, [this](lv_event_t*) { handle_grind_mode_radio_button(); });
    EventBridgeLVGL::register_handler(ET::AUTO_START_TOGGLE, [this](lv_event_t*) { handle_auto_start_toggle(); });
    EventBridgeLVGL::register_handler(ET::AUTO_RETURN_TOGGLE, [this](lv_event_t*) { handle_auto_return_toggle(); });
    EventBridgeLVGL::register_handler(ET::GRINDER_PURGE_MODE_RADIO_BUTTON, [this](lv_event_t*) { handle_grinder_purge_mode_radio_button(); });
    EventBridgeLVGL::register_handler(ET::GRINDER_PURGE_AMOUNT_SLIDER, [this](lv_event_t*) { handle_grinder_purge_amount_slider(); });
    EventBridgeLVGL::register_handler(ET::GRINDER_PURGE_AMOUNT_SLIDER_RELEASED, [this](lv_event_t*) { handle_grinder_purge_amount_slider_released(); });
    EventBridgeLVGL::register_handler(ET::GRIND_FRESHNESS_HOURS_SLIDER, [this](lv_event_t*) { handle_grind_freshness_hours_slider(); });
    EventBridgeLVGL::register_handler(ET::GRIND_FRESHNESS_HOURS_SLIDER_RELEASED, [this](lv_event_t*) { handle_grind_freshness_hours_slider_released(); });

    EventBridgeLVGL::register_handler(ET::BRIGHTNESS_NORMAL_SLIDER, [this](lv_event_t*) { handle_brightness_normal_slider(); });
    EventBridgeLVGL::register_handler(ET::BRIGHTNESS_NORMAL_SLIDER_RELEASED, [this](lv_event_t*) { handle_brightness_normal_slider_released(); });
    EventBridgeLVGL::register_handler(ET::BRIGHTNESS_SCREENSAVER_SLIDER, [this](lv_event_t*) { handle_brightness_screensaver_slider(); });
    EventBridgeLVGL::register_handler(ET::BRIGHTNESS_SCREENSAVER_SLIDER_RELEASED, [this](lv_event_t*) { handle_brightness_screensaver_slider_released(); });
#if HW_DISPLAY_SUPPORTS_ORIENTATION
    EventBridgeLVGL::register_handler(ET::DISPLAY_ORIENTATION_RADIO_BUTTON, [this](lv_event_t*) { handle_display_orientation_radio_button(); });
#endif

    // Note: Event registration for menu widgets is done in the page creation functions
    // (menu_screen.cpp) because the menu is created lazily and destroyed on hide.
    // Attempting to register events here would fail silently since widgets don't exist yet.
}

void MenuUIController::update() {
    if (!ui_manager_) {
        return;
    }

    WeightSensor* sensor = ui_manager_->hardware_manager->get_weight_sensor();
    unsigned long uptime_ms = millis();
    size_t free_heap = ESP.getFreeHeap();

    ui_manager_->menu_screen.update_info(sensor, uptime_ms, free_heap);
    ui_manager_->menu_screen.update_diagnostics(sensor);
    ui_manager_->menu_screen.update_ble_status();

    if (ui_manager_->menu_screen.is_scale_page_active()) {
        float display_weight = sensor ? sensor->get_display_weight() : 0.0f;
        ui_manager_->menu_screen.update_scale_weight(display_weight);
    }
}

void MenuUIController::handle_calibrate() {
    if (ui_manager_) {
        ui_manager_->switch_to_state(UIState::CALIBRATION);
    }
}

void MenuUIController::handle_reset() {
    if (!ui_manager_) return;

    ui_manager_->show_confirmation(
        "FACTORY RESET",
        "This will reset all settings to factory defaults:\n\n"
        "• Profile weights\n"
        "• Calibration data\n"
        "• Grind history\n"
        "• Lifetime statistics\n\n"
        "This action cannot be undone.",
        "RESET",
        lv_color_hex(THEME_COLOR_ERROR),
        [this]() { perform_factory_reset(); },
        "CANCEL",
        [this]() { return_to_menu_page(); }
    );
}

void MenuUIController::handle_purge() {
    if (!ui_manager_) return;

    ui_manager_->show_confirmation(
        "PURGE LOGS",
        "This will remove all saved grind log files from flash.\n"
        "Lifetime statistics will be preserved."
        "\n\n"
        "This action cannot be undone.",
        "PURGE LOGS",
        lv_color_hex(THEME_COLOR_ERROR),
        [this]() { execute_purge_operation(); },
        "CANCEL",
        [this]() { return_to_menu_page(); }
    );
}

void MenuUIController::handle_motor_test() {
    if (!ui_manager_) return;

    motor_test_origin_ = ui_manager_->state_machine->get_current_state();
    ui_manager_->show_confirmation(
        "MOTOR TEST",
        "Motor will be engaged for 1 second."
        "\n\n"
        "Make sure grinder is safe to run.",
        "RUN",
        lv_color_hex(THEME_COLOR_SUCCESS),
        [this]() { run_motor_test(); },
        "CANCEL",
        [this]() { return_to_settings_home(); }
    );
}

void MenuUIController::handle_scale_open() {
    if (!ui_manager_) return;
    auto* hardware = ui_manager_->get_hardware_manager();
    if (!hardware) return;

    ui_manager_->menu_screen.reset_scale_display();

    UIOperations::execute_tare(hardware, [this]() {
        if (!ui_manager_) return;
        ui_manager_->refresh_auto_action_settings();

        auto* sensor = ui_manager_->hardware_manager->get_weight_sensor();
        float weight = sensor ? sensor->get_display_weight() : 0.0f;
        if (ui_manager_->menu_screen.is_scale_page_active()) {
            ui_manager_->menu_screen.update_scale_weight(weight);
        }
    });
}

void MenuUIController::handle_scale_tare() {
    if (!ui_manager_) return;
    auto* hardware = ui_manager_->get_hardware_manager();
    if (!hardware) return;

    UIOperations::execute_tare(hardware, [this]() {
        if (!ui_manager_) return;
        ui_manager_->refresh_auto_action_settings();

        auto* sensor = ui_manager_->hardware_manager->get_weight_sensor();
        float weight = sensor ? sensor->get_display_weight() : 0.0f;
        if (ui_manager_->menu_screen.is_scale_page_active()) {
            ui_manager_->menu_screen.update_scale_weight(weight);
        }
    });
}

void MenuUIController::handle_autotune() {
    if (!ui_manager_) return;

    // Show confirmation screen with setup instructions
    auto autotune_controller = ui_manager_->autotune_controller_.get();
    if (autotune_controller) {
        ui_manager_->show_confirmation(
            "Auto-Tune Setup",
            "Before starting:\n\n"
            "- Beans loaded\n"
            "- Cup on scale\n\n"
            "Process takes ~1 min.",
            "START",
            lv_color_hex(THEME_COLOR_ACCENT),
            [autotune_controller]() { autotune_controller->confirm_and_begin(); },
            "CANCEL",
            [this]() { return_to_settings_home(); }
        );
    }
}

void MenuUIController::handle_back() {
    if (!ui_manager_) return;
    ui_manager_->set_current_tab(ui_manager_->menu_tab_index());
    // Landscape: a menu page opened from the settings page goes back to it; the
    // settings page itself (and the portrait menu) leave to the ready screen.
    const UIState home = ui_manager_->settings_home_state();
    const bool opened_from_settings = ui_manager_->is_dashboard_active() && !ui_manager_->state_machine->is_state(home);
    ui_manager_->switch_to_state(opened_from_settings ? home : UIState::READY);
}

void MenuUIController::handle_refresh_stats() {
    if (!ui_manager_) return;
    ui_manager_->menu_screen.refresh_statistics();
}

void MenuUIController::handle_diagnostics_reset() {
    if (!ui_manager_) return;

    ui_manager_->show_confirmation(
        "Reset Diagnostics",
        "This will clear all active diagnostic warnings.\n\nContinue?",
        "RESET",
        lv_color_hex(THEME_COLOR_WARNING),
        [this]() { perform_diagnostics_reset(); },
        "CANCEL",
        [this]() { return_to_menu_page(); }
    );
}

void MenuUIController::perform_diagnostics_reset() {
    if (!ui_manager_) return;

    auto* diagnostics = ui_manager_->diagnostics_controller_.get();
    if (diagnostics) {
        diagnostics->reset_diagnostic(DiagnosticCode::LOAD_CELL_NOISY_SUSTAINED);
        diagnostics->reset_diagnostic(DiagnosticCode::MECHANICAL_INSTABILITY);
        diagnostics->reset_noise_tracking();
    }

    auto* grind_controller = ui_manager_->get_grind_controller();
    if (grind_controller) {
        grind_controller->reset_mechanical_anomaly_count();
    }

    auto* hardware = ui_manager_->get_hardware_manager();
    auto* sensor = hardware ? hardware->get_weight_sensor() : nullptr;
    if (sensor) {
        ui_manager_->menu_screen.update_diagnostics(sensor);
    }
}

void MenuUIController::handle_ble_toggle() {
    if (!ui_manager_ || !ui_manager_->bluetooth_manager) return;

    const bool enable = !ui_manager_->bluetooth_manager->is_enabled();
    ui_manager_->settings_actions().set_ble_enabled(enable, [this]() {
        ui_manager_->menu_screen.update_ble_status();
    });
}

void MenuUIController::handle_ble_startup_toggle() {
    if (!ui_manager_) return;

    auto* toggle = ui_manager_->menu_screen.get_ble_startup_toggle();
    if (!toggle) return;

    ui_manager_->settings_actions().set_ble_startup(lv_obj_has_state(toggle, LV_STATE_CHECKED));
}

void MenuUIController::handle_logging_toggle() {
    if (!ui_manager_) return;

    auto* toggle = ui_manager_->menu_screen.get_logging_toggle();
    if (!toggle) return;

    bool logging_enabled = lv_obj_has_state(toggle, LV_STATE_CHECKED);

    Preferences prefs;
    prefs.begin("logging", false);
    prefs.putBool("enabled", logging_enabled);
    prefs.end();

    LOG_DEBUG_PRINTLN(logging_enabled ? "Logging enabled" : "Logging disabled");
}

void MenuUIController::handle_grind_mode_swipe_toggle() {
    if (!ui_manager_) return;

    auto* toggle = ui_manager_->menu_screen.get_grind_mode_swipe_toggle();
    if (!toggle) return;

    ui_manager_->settings_actions().set_swipe(lv_obj_has_state(toggle, LV_STATE_CHECKED));
}

void MenuUIController::handle_grind_mode_radio_button() {
    if (!ui_manager_) return;

    lv_obj_t* radio_group = ui_manager_->menu_screen.get_grind_mode_radio_group();
    if (!radio_group) return;

    int selected_index = radio_button_group_get_selection(radio_group);
    if (selected_index < 0) return;

    ui_manager_->settings_actions().set_grind_mode(selected_index == 0 ? GrindMode::WEIGHT : GrindMode::TIME);
}

void MenuUIController::handle_load_cell_toggle() {
    if (!ui_manager_) return;

    auto* toggle = ui_manager_->menu_screen.get_load_cell_toggle();
    if (!toggle) return;

    const bool installed = lv_obj_has_state(toggle, LV_STATE_CHECKED);
    // The menu re-syncs the toggle when shown.
    ui_manager_->settings_actions().request_load_cell_installed(installed, [this]() { return_to_menu_page(); });
}

void MenuUIController::handle_auto_start_toggle() {
    if (!ui_manager_) return;

    auto* toggle = ui_manager_->menu_screen.get_auto_start_toggle();
    if (!toggle) return;

    ui_manager_->settings_actions().set_auto_start(lv_obj_has_state(toggle, LV_STATE_CHECKED));
}

void MenuUIController::handle_auto_return_toggle() {
    if (!ui_manager_) return;

    auto* toggle = ui_manager_->menu_screen.get_auto_return_toggle();
    if (!toggle) return;

    ui_manager_->settings_actions().set_auto_return(lv_obj_has_state(toggle, LV_STATE_CHECKED));
}

void MenuUIController::handle_grinder_purge_mode_radio_button() {
    if (!ui_manager_) return;

    auto* radio_group = ui_manager_->menu_screen.get_grinder_purge_mode_radio_group();
    if (!radio_group) return;

    ui_manager_->settings_actions().set_purge_mode(radio_button_group_get_selection(radio_group));
}

void MenuUIController::handle_grinder_purge_amount_slider() {
    if (!ui_manager_) return;

    auto* slider = ui_manager_->menu_screen.get_grinder_purge_amount_slider();
    if (!slider) return;

    const float amount_g = SettingsActions::purge_amount_from_slider(lv_slider_get_value(slider));

    // Update the label via MenuScreen method
    ui_manager_->menu_screen.update_grinder_purge_amount_label(amount_g);
}

void MenuUIController::handle_grinder_purge_amount_slider_released() {
    if (!ui_manager_) return;

    auto* slider = ui_manager_->menu_screen.get_grinder_purge_amount_slider();
    if (!slider) return;

    const int slider_value = lv_slider_get_value(slider);
    const float amount_g = SettingsActions::purge_amount_from_slider(slider_value);
    const int clamped_value = SettingsActions::purge_amount_to_slider(amount_g);
    if (clamped_value != slider_value) {
        lv_slider_set_value(slider, clamped_value, LV_ANIM_OFF);  // out of range: show the clamped amount
    }

    ui_manager_->settings_actions().set_purge_amount(amount_g, true);
    ui_manager_->menu_screen.update_grinder_purge_amount_label(amount_g);
}

void MenuUIController::handle_grind_freshness_hours_slider() {
    if (!ui_manager_) return;

    auto* slider = ui_manager_->menu_screen.get_grind_freshness_hours_slider();
    if (!slider) return;

    // Update the label via MenuScreen method
    ui_manager_->menu_screen.update_grind_freshness_hours_label(
        SettingsActions::freshness_hours_at_step(lv_slider_get_value(slider)));
}

void MenuUIController::handle_grind_freshness_hours_slider_released() {
    if (!ui_manager_) return;

    auto* slider = ui_manager_->menu_screen.get_grind_freshness_hours_slider();
    if (!slider) return;

    const float hours = SettingsActions::freshness_hours_at_step(lv_slider_get_value(slider));
    ui_manager_->settings_actions().set_freshness_hours(hours, true);
    ui_manager_->menu_screen.update_grind_freshness_hours_label(hours);
}

int MenuUIController::brightness_percent_from_slider(lv_obj_t* slider) {
    int brightness_percent = lv_slider_get_value(slider);
    if (brightness_percent < HW_DISPLAY_MINIMAL_BRIGHTNESS_PERCENT) {
        brightness_percent = HW_DISPLAY_MINIMAL_BRIGHTNESS_PERCENT;
        lv_slider_set_value(slider, brightness_percent, LV_ANIM_OFF);
    }
    return brightness_percent;
}

void MenuUIController::handle_brightness_normal_slider() {
    if (!ui_manager_) return;

    auto* slider = ui_manager_->menu_screen.get_brightness_normal_slider();
    if (!slider) return;

    const int brightness_percent = brightness_percent_from_slider(slider);
    ui_manager_->settings_actions().set_brightness_normal(brightness_percent / 100.0f, false);
    ui_manager_->menu_screen.update_brightness_labels(brightness_percent, -1);
}

void MenuUIController::handle_brightness_normal_slider_released() {
    auto* slider = ui_manager_->menu_screen.get_brightness_normal_slider();
    if (!slider) return;

    ui_manager_->settings_actions().set_brightness_normal(brightness_percent_from_slider(slider) / 100.0f, true);
}

void MenuUIController::handle_brightness_screensaver_slider() {
    if (!ui_manager_) return;

    auto* slider = ui_manager_->menu_screen.get_brightness_screensaver_slider();
    if (!slider) return;

    const int brightness_percent = brightness_percent_from_slider(slider);
    ui_manager_->settings_actions().set_brightness_dimmed(brightness_percent / 100.0f, false);
    ui_manager_->menu_screen.update_brightness_labels(-1, brightness_percent);
}

void MenuUIController::handle_brightness_screensaver_slider_released() {
    auto* slider = ui_manager_->menu_screen.get_brightness_screensaver_slider();
    if (!slider) return;

    ui_manager_->settings_actions().set_brightness_dimmed(brightness_percent_from_slider(slider) / 100.0f, true);
}

void MenuUIController::perform_factory_reset() {
    if (!ui_manager_) return;

    LOG_DEBUG_PRINTLN("Factory reset: clearing NVS preferences and rebooting...");

    nvs_flash_deinit();
    esp_err_t erase_result = nvs_flash_erase();

    if (erase_result == ESP_OK) {
        LOG_DEBUG_PRINTLN("Factory reset: NVS erase successful. Restarting device...");
    } else {
        LOG_DEBUG_PRINTF("Factory reset: NVS erase failed (code %d). Forcing restart...\n",
                         static_cast<int>(erase_result));
    }

    delay(100);
    esp_restart();
}

void MenuUIController::execute_purge_operation() {
    if (!ui_manager_) return;

    auto completion = [this]() {
        return_to_menu_page();
        ui_manager_->menu_screen.refresh_statistics(false);
    };

    auto purge_task = []() {
        LOG_DEBUG_PRINTLN("\n=== PURGE GRIND LOGS INITIATED ===");
        extern GrindLogger grind_logger;
        bool success = grind_logger.clear_all_sessions_from_flash();
        if (success) {
            LOG_DEBUG_PRINTLN("Grind logs purged successfully - reinitializing logger...");
        } else {
            LOG_DEBUG_PRINTLN("ERROR: Failed to purge all grind log data!");
        }
    };

    auto& overlay = BlockingOperationOverlay::getInstance();
    overlay.show_and_execute(BlockingOperation::CUSTOM, purge_task, completion,
                             "PURGING LOGS...\nPlease wait");
}

void MenuUIController::run_motor_test() {
    if (!ui_manager_) return;

    auto* grinder = ui_manager_->get_hardware_manager()->get_grinder();
    if (!grinder) return;

    ui_manager_->set_motor_test_running(true);
    grinder->start_pulse(1000);

    // Update statistics for motor test (1000ms = 1 second)
    statistics_manager.update_motor_test(1000);

    stop_motor_timer();
    motor_timer_ = lv_timer_create(static_motor_timer_cb, 2000, this);
    if (motor_timer_) {
        lv_timer_set_user_data(motor_timer_, this);
    }
}

void MenuUIController::return_to_settings_home() {
    if (!ui_manager_) return;
    ui_manager_->set_current_tab(ui_manager_->menu_tab_index());
    ui_manager_->switch_to_state(ui_manager_->settings_home_state());
}

void MenuUIController::return_to_menu_page() {
    if (!ui_manager_) return;
    ui_manager_->set_current_tab(ui_manager_->menu_tab_index());
    ui_manager_->switch_to_state(UIState::MENU);  // the menu still shows the page
}

float MenuUIController::get_normal_brightness() const {
    return ui_manager_ ? ui_manager_->settings_actions().normal_brightness() : USER_SCREEN_BRIGHTNESS_NORMAL;
}

float MenuUIController::get_screensaver_brightness() const {
    return ui_manager_ ? ui_manager_->settings_actions().dimmed_brightness() : USER_SCREEN_BRIGHTNESS_DIMMED;
}

#if HW_DISPLAY_SUPPORTS_ORIENTATION
void MenuUIController::handle_display_orientation_radio_button() {
    if (!ui_manager_) return;

    auto* radio_group = ui_manager_->menu_screen.get_display_orientation_radio_group();
    if (!radio_group) return;

    const int selected = radio_button_group_get_selection(radio_group);
    // On cancel keep the current orientation selected.
    ui_manager_->settings_actions().request_orientation(selected, [this]() {
        ui_manager_->menu_screen.update_display_orientation();
    });
}
#endif

void MenuUIController::stop_motor_timer() {
    if (motor_timer_) {
        lv_timer_del(motor_timer_);
        motor_timer_ = nullptr;
    }
}

void MenuUIController::motor_timer_cb(lv_timer_t* timer) {
    if (!ui_manager_) {
        return;
    }

    // The 1 s test pulse has ended on its own timer by now. This also clears the
    // pulse's flags, which a grind started meanwhile waits for before it starts
    // the motor (it checks Grinder::is_grinding()), so it runs in every state.
    auto* grinder = ui_manager_->get_hardware_manager()->get_grinder();
    if (grinder && !grinder->is_pulse_complete()) {
        grinder->stop();
    }

    stop_motor_timer();
    ui_manager_->set_motor_test_running(false);

    // Shown again where the test ran; a user who has moved on stays where they are.
    if (ui_manager_->state_machine->is_state(motor_test_origin_)) {
        ui_manager_->set_current_tab(ui_manager_->menu_tab_index());
        ui_manager_->switch_to_state(motor_test_origin_);
    }
}

void MenuUIController::static_motor_timer_cb(lv_timer_t* timer) {
    if (!timer) {
        return;
    }
    auto* controller = static_cast<MenuUIController*>(lv_timer_get_user_data(timer));
    if (controller) {
        controller->motor_timer_cb(timer);
    }
}
