#pragma once
#include <lvgl.h>
#include "../../config/constants.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include <cstdint>
#include <functional>
#include "../screens/menu_screen.h"
#include "../screens/settings_screen.h"

class UIManager;
class MenuUIController;
class SettingsActions;
enum class UIState;

// Drives the landscape settings page (SettingsScreen) of the big display. The
// page exists only while UIState::SETTINGS shows: it is built from the saved
// settings on entry and deleted when the state is left. Every change goes
// through SettingsActions, as in the menu; the bottom bar opens the menu's
// pages and tools and the landscape profiles and scale pages
// (ProfilesUIController, ScaleUIController), which come back here
// (UIManager::settings_home_state()).
// Only created together with the landscape dashboard.
class SettingsUIController {
public:
    explicit SettingsUIController(UIManager* manager);

    // Builds the page on SETTINGS (refreshes it when it is already shown) and
    // deletes it on every other state.
    void on_state_changed(UIState new_state);
    // While the page shows: keeps the Bluetooth switch and status line current.
    void update();

private:
    void open_page();
    void close_page();
    void show_values();
    void show_bluetooth_status();
    SettingsScreenHandlers make_handlers();
    SettingsActions& actions();

    // Sliders: the value label and the preview follow the finger; the value is
    // saved when the finger lifts (`save`).
    void change_purge_amount(int32_t position, bool save);
    void change_freshness(int32_t step, bool save);
    void change_brightness(int32_t percent, bool save);
    void change_dimmed(int32_t percent, bool save);

    // These leave the page (a restart dialog, a menu page, a tool, the
    // dashboard), so they run after the event that asked for them.
    void request_load_cell(bool installed);
    void request_orientation(int orientation);
    void open_menu_page(MenuPage page);
    void open_scale();
    void open_calibrate();
    void start_tool(void (MenuUIController::*menu_entry)());
    // The landscape profiles page (UIState::PROFILES).
    void open_profiles();
    void return_to_dashboard();

    // Runs `action` on the next LVGL cycle, if the page still shows. Leaving
    // SETTINGS deletes the page, which must not happen inside one of its own
    // event callbacks. One action at a time: a second tap meanwhile is ignored.
    void run_after_event(std::function<void()> action);
    static void run_pending_action(void* user_data);
    static SettingsUIController* from(lv_event_t* e);

    UIManager* ui_manager_;
    SettingsScreen screen_;
    std::function<void()> pending_action_;
};

#endif  // HW_DISPLAY_NATIVE_LAYOUT
