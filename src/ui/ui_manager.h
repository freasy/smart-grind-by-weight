#pragma once
#include <lvgl.h>
#include <functional>
#include <cstdint>
#include <memory>
#include "components/blocking_overlay.h"
#include "components/ui_operations.h"
#include "screens/ready_screen.h"
#include "screens/edit_screen.h"
#include "screens/grinding_screen.h"
#include "screens/menu_screen.h"
#include "screens/calibration_screen.h"
#include "screens/confirm_screen.h"
#include "screens/purge_confirm_screen.h"
#include "screens/ota_screen.h"
#include "screens/ota_update_failed_screen.h"
#include "screens/autotune_screen.h"
#include "event_bridge_lvgl.h"
#include "controllers/calibration_controller.h"
#include "controllers/calibration_flow.h"
#include "controllers/autotune_controller.h"
#include "controllers/confirm_controller.h"
#include "controllers/edit_controller.h"
#include "controllers/grinding_controller.h"
#include "controllers/jog_adjust_controller.h"
#include "controllers/ota_data_export_controller.h"
#include "controllers/ready_controller.h"
#include "controllers/screen_timeout_controller.h"
#include "controllers/menu_controller.h"
#include "controllers/settings_actions.h"
#include "controllers/profile_editor_controller.h"
#include "controllers/status_indicator_controller.h"
#include "../system/state_machine.h"
#include "../system/diagnostics_controller.h"
#include "../controllers/profile_controller.h"
#include "../controllers/grind_controller.h"
#include "../controllers/grind_events.h"
#include "../controllers/grind_mode.h"
#include "../hardware/hardware_manager.h"
#include "../bluetooth/manager.h"
#if HW_DISPLAY_NATIVE_LAYOUT
#include "screens/dashboard_screen.h"
#include "controllers/dashboard_controller.h"
#include "controllers/settings_controller.h"
#include "controllers/profiles_controller.h"
#include "controllers/scale_controller.h"
#endif

/*
 * AVAILABLE FONTS AND THEIR USAGE:
 * - lv_font_montserrat_24: Standard text and button labels
 * - lv_font_montserrat_32: Button symbols (OK, CLOSE, PLUS, MINUS)
 * - lv_font_montserrat_36: Screen titles
 * - lv_font_montserrat_56: Large weight displays
 * 
 * JOG ACCELERATION STAGES:
 * - Stage 1 (0-2s): 1.0g/s (100ms intervals, 1x multiplier)
 * - Stage 2 (2-4s): 4.7g/s (64ms intervals, 3x multiplier) 
 * - Stage 3 (4-6s): 9.4g/s (64ms intervals, 6x multiplier)
 * - Stage 4 (6s+): 20.3g/s (64ms intervals, 13x multiplier)
 */

// How the landscape Scale page was opened: from the settings bar's Scale
// (AT_REST) or Calibrate (CALIBRATE) button, or as the boot screen of an
// uncalibrated device (BOOT).
enum class ScaleEntrance { AT_REST, CALIBRATE, BOOT };

class UIManager {
    friend class ReadyUIController;
    friend class EditUIController;
    friend class MenuUIController;
    friend class CalibrationUIController;
    friend class CalibrationFlow;
    friend class GrindingUIController;
    friend class ConfirmUIController;
    friend class StatusIndicatorController;
    friend class OtaDataExportController;
    friend class ScreenTimeoutController;
    friend class JogAdjustController;
    friend class ProfileEditorController;
    friend class SettingsActions;
    
private:
    HardwareManager* hardware_manager;
    StateMachine* state_machine;
    ProfileController* profile_controller;
    GrindController* grind_controller;
    BluetoothManager* bluetooth_manager;
    
    lv_timer_t* jog_timer;

    float edit_target;
    float original_target;
    // What the EDIT screen is editing and where it returns to
    int edit_profile_index;
    GrindMode edit_mode;
    UIState edit_return_state;
    float calibration_weight;
    int current_tab;
    GrindMode current_mode;
    bool initialized;
    unsigned long jog_start_time;
    int jog_stage;
    int jog_direction;

    // Static instance pointer for grind event callback
    static UIManager* instance;

    // Controller instances (feature-focused)
    std::unique_ptr<ReadyUIController> ready_controller_;
    std::unique_ptr<EditUIController> edit_controller_;
    std::unique_ptr<GrindingUIController> grinding_controller_;
    std::unique_ptr<MenuUIController> menu_controller_;
    std::unique_ptr<SettingsActions> settings_actions_;
    std::unique_ptr<ProfileEditorController> profile_editor_controller_;
    std::unique_ptr<StatusIndicatorController> status_indicator_controller_;
    std::unique_ptr<CalibrationFlow> calibration_flow_;
    std::unique_ptr<CalibrationUIController> calibration_controller_;
    std::unique_ptr<AutoTuneUIController> autotune_controller_;
    std::unique_ptr<ConfirmUIController> confirm_controller_;
    std::unique_ptr<OtaDataExportController> ota_data_export_controller_;
    std::unique_ptr<ScreenTimeoutController> screen_timeout_controller_;
    std::unique_ptr<JogAdjustController> jog_adjust_controller_;
    std::unique_ptr<DiagnosticsController> diagnostics_controller_;

public:
    ReadyScreen ready_screen;
    EditScreen edit_screen;
    GrindingScreen grinding_screen;
    MenuScreen menu_screen;
    CalibrationScreen calibration_screen;
    ConfirmScreen confirm_screen;
    PurgeConfirmScreen purge_confirm_screen;
    AutoTuneScreen autotune_screen;
    OTAScreen ota_screen;
    OtaUpdateFailedScreen ota_update_failed_screen;

    ~UIManager();
    void init(HardwareManager* hw_mgr, StateMachine* sm, 
              ProfileController* pc, GrindController* gc, BluetoothManager* bluetooth);
    void update();
    void switch_to_state(UIState new_state);
    // Helper method to show confirmation dialog
    void show_confirmation(const char* title, const char* message,
                           const char* confirm_text, lv_color_t confirm_color,
                           std::function<void()> on_confirm,
                           const char* cancel_text = "CANCEL",
                           std::function<void()> on_cancel = nullptr);
    
    // Static instance getter
    static UIManager* get_instance() { return instance; }
    
    // Public accessors for static callbacks
    ProfileController* get_profile_controller() { return profile_controller; }
    HardwareManager* get_hardware_manager() { return hardware_manager; }
    GrindController* get_grind_controller() { return grind_controller; }
    // Preference writes and side effects shared by the menu and the settings page
    SettingsActions& settings_actions() { return *settings_actions_; }
    OtaDataExportController* get_ota_data_export_controller() { return ota_data_export_controller_.get(); }
    void set_current_tab(int tab) { current_tab = tab; }
    // The MENU tab follows the profile tabs, so its index equals the number of
    // profiles shown on the ready screen.
    int menu_tab_index() const { return profile_controller ? profile_controller->get_home_profile_count() : 0; }
    bool is_menu_tab_active() const { return current_tab >= menu_tab_index(); }
    
    // Opens the EDIT screen for one profile's weight or time target.
    void begin_profile_edit(int profile_index, GrindMode mode, UIState return_state);

    // The load-cell calibration shown by the calibration screen (portrait) or
    // the landscape Scale page. Leaving UIState::CALIBRATION or UIState::SCALE
    // by any path cancels a running calibration.
    CalibrationFlow& calibration_flow() { return *calibration_flow_; }
    const CalibrationFlow& calibration_flow() const { return *calibration_flow_; }

    // Switches to UIState::SCALE, the landscape Scale + Calibrate page (only
    // with the dashboard); the page reads scale_entrance().
    void open_scale_page(ScaleEntrance entrance);
    ScaleEntrance scale_entrance() const { return scale_entrance_; }
    // The landscape Profiles page (UIState::PROFILES, only with the dashboard). Its
    // back button leads to where it was opened: the dashboard or the settings page.
    void open_profiles_page(bool from_dashboard);
    bool profiles_opened_from_dashboard() const { return profiles_from_dashboard_; }

    // The screen background turns dark green while the Motor Test runs, as during a grind.
    void set_motor_test_running(bool running);
    // Debug option (DEBUG_ENABLE_GRINDER_BACKGROUND_INDICATOR): motor on/off from the grinder.
    void set_motor_indicator(bool motor_on);
    void refresh_auto_action_settings();
    void decline_auto_start();
    

private:
    void create_ui();
    void update_auto_actions();
    void update_screen_background();
    // Once per boot: if the load cell is set to installed but no HX711 answers,
    // offer to switch to time-only mode (never switches on its own).
    void check_missing_load_cell();
    // Once per boot: tell the user when the grinder restarted during the last grind
    // (e.g. the power supply cut out at motor start).
    void check_interrupted_grind();
    // A tare or calibration of the flow completed (overlay timer): the screen
    // showing the flow redraws now, in the frame the overlay closes.
    void on_calibration_flow_changed();
    ScaleEntrance scale_entrance_ = ScaleEntrance::AT_REST;
    bool profiles_from_dashboard_ = false;
    bool interrupted_grind_check_done_ = false;
    bool load_cell_check_done_ = false;
    
    // State-specific update methods

    // Controller wiring helpers
    void init_controllers();
    void register_controller_events();
    struct AutoActionState {
        bool auto_start_enabled = false;
        bool auto_return_enabled = false;
        uint32_t last_auto_start_ms = 0;
        bool auto_start_declined = false;  // a grind was declined or ended: the same cup must not trigger again
        uint32_t last_auto_return_ms = 0;
    } auto_actions_;

    bool motor_test_running_ = false;
    bool motor_indicator_on_ = false;
    uint32_t screen_background_color_ = THEME_COLOR_BACKGROUND;

#if HW_DISPLAY_NATIVE_LAYOUT
    // Landscape dashboard on the big display (replaces the ready and grinding
    // screens), its one-page settings (UIState::SETTINGS, replaces the menu's
    // settings), profiles (UIState::PROFILES, replaces the menu's profile
    // pages) and scale (UIState::SCALE, replaces the menu's Scale page and the
    // calibration screen); only created when the display is landscape at boot.
    friend class DashboardUIController;
    friend class SettingsUIController;
    friend class ProfilesUIController;
    friend class ScaleUIController;
    std::unique_ptr<DashboardUIController> dashboard_controller_;
    std::unique_ptr<SettingsUIController> settings_controller_;
    std::unique_ptr<ProfilesUIController> profiles_controller_;
    std::unique_ptr<ScaleUIController> scale_controller_;
    // Builds the landscape page of new_state (if it has one) after deleting the others.
    void update_landscape_pages(UIState new_state);

public:
    DashboardScreen dashboard_screen;
    bool is_dashboard_active() const { return dashboard_controller_ != nullptr; }
#else
public:
    bool is_dashboard_active() const { return false; }
#endif

    // True while a profile name keyboard is open: the menu's name page
    // (portrait) or the keyboard or number pad of the landscape profiles page. The
    // screensaver stays off then.
    bool profiles_keyboard_open() const;

    // True while the screensaver covers the screen.
    bool is_screensaver_visible() const {
        return screen_timeout_controller_ && screen_timeout_controller_->screensaver_visible();
    }

    // Where "back to the settings" leads: the settings page in landscape, else the menu.
    UIState settings_home_state() const {
        return is_dashboard_active() ? UIState::SETTINGS : UIState::MENU;
    }
};
