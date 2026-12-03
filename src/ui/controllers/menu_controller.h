#pragma once
#include <lvgl.h>
#include "../../config/constants.h"
#include "../../hardware/display_orientation.h"
#include "../../system/state_machine.h"

class UIManager;

// Handles the interactive menu: BLE/logging toggles, brightness sliders, maintenance actions, and stats

class MenuUIController {
public:
    explicit MenuUIController(UIManager* manager);

    void register_events();
    void update();
    void handle_calibrate();
    void handle_reset();
    void handle_purge();
    void handle_motor_test();
    void handle_scale_open();
    void handle_scale_tare();
    void handle_autotune();
    void handle_back();
    void handle_refresh_stats();
    void handle_diagnostics_reset();
    void handle_ble_toggle();
    void handle_ble_startup_toggle();
    void handle_logging_toggle();
    void handle_grind_mode_swipe_toggle();
    void handle_grind_mode_radio_button();
    void handle_auto_start_toggle();
    void handle_load_cell_toggle();
    void handle_auto_return_toggle();
    void handle_grinder_purge_mode_radio_button();
    void handle_grinder_purge_amount_slider();
    void handle_grinder_purge_amount_slider_released();
    void handle_grind_freshness_hours_slider();
    void handle_grind_freshness_hours_slider_released();
    void handle_brightness_normal_slider();
    void handle_brightness_normal_slider_released();
    void handle_brightness_screensaver_slider();
    void handle_brightness_screensaver_slider_released();

    float get_normal_brightness() const;
    float get_screensaver_brightness() const;
#if HW_DISPLAY_SUPPORTS_ORIENTATION
    void handle_display_orientation_radio_button();
#endif

private:
    UIManager* ui_manager_;
    lv_timer_t* motor_timer_{};
    // Where the Motor Test was started (MENU, or SETTINGS on the landscape page);
    // its end returns there only while the UI is still on it.
    UIState motor_test_origin_ = UIState::MENU;

    void perform_factory_reset();
    void execute_purge_operation();
    void run_motor_test();
    void stop_motor_timer();
    void motor_timer_cb(lv_timer_t* timer);
    static void static_motor_timer_cb(lv_timer_t* timer);
    // Back to where the tools are opened from (Motor Test and Tune Pulses
    // cancels): the settings page in landscape, else the menu.
    void return_to_settings_home();
    // Back to the menu page a dialog was opened from (Logs & Data, Diagnostics,
    // Grind Settings): the menu keeps its page while the dialog shows.
    void return_to_menu_page();
    // Slider percent, raised to the minimum brightness (the slider follows).
    static int brightness_percent_from_slider(lv_obj_t* slider);
    void perform_diagnostics_reset();
};
