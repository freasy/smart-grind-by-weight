#pragma once
#include <lvgl.h>
#include "../../config/constants.h"
#include "../../controllers/grind_mode.h"

// Swipeable ready screen: one tab per profile (in list order) followed by the
// MENU tab, with a row of page dots showing the active tab.
class ReadyScreen {
private:
    lv_obj_t* screen;
    lv_obj_t* tabview;
    lv_obj_t* menu_tab;
    lv_obj_t* name_labels[USER_PROFILE_MAX_COUNT];
    lv_obj_t* value_labels[USER_PROFILE_MAX_COUNT];
    lv_obj_t* page_dot_row;
    lv_obj_t* page_dots[USER_PROFILE_MAX_COUNT + 1];
    int profile_count;
    int active_tab;
    lv_event_cb_t long_press_handler;
    bool visible;

public:
    void create();
    void show();
    void hide();
    // Recreates the profile tabs; call whenever profiles are added, removed or renamed.
    void rebuild_profiles(const char* const names[], int count);
    void update_profile_values(const float values[], int count, GrindMode mode);
    void set_active_tab(int tab);
    void update_page_indicator(int tab);
    void set_profile_long_press_handler(lv_event_cb_t handler);

    bool is_visible() const { return visible; }
    int get_profile_count() const { return profile_count; }
    int get_menu_tab_index() const { return profile_count; }
    lv_obj_t* get_screen() const { return screen; }
    lv_obj_t* get_tabview() const { return tabview; }
    lv_obj_t* get_menu_tab() const { return menu_tab; }

private:
    void create_profile_page(lv_obj_t* parent, int profile_index, const char* profile_name);
    void create_menu_page(lv_obj_t* parent);
    void rebuild_page_dots();
    void attach_long_press_handler();
};
