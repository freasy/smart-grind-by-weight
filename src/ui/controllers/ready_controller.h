#pragma once
#include <lvgl.h>
#include "../event_bridge_lvgl.h"

class UIManager;

// Handles profile tab navigation, long-press editing, and swipe mode switching

class ReadyUIController {
public:
    explicit ReadyUIController(UIManager* manager);

    void register_events();
    void update();
    // Recreates the profile tabs from the profile list (names, count, values).
    void rebuild_profiles();
    // Updates the displayed targets only.
    void refresh_profiles();
    void handle_tab_change(int tab);
#if HW_DISPLAY_SLOW_FULL_REDRAW
    // Moves one tab left (-1) or right (+1); used where tabs do not scroll with the finger.
    void step_tab(int direction);
#endif
    void handle_profile_long_press();
    void toggle_mode();

private:
    UIManager* ui_manager_;
};
