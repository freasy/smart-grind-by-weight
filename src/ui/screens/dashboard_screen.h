#pragma once
#include <lvgl.h>
#include "../../config/constants.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include "../../controllers/grind_mode.h"
#include "../ui_helpers.h"

// Landscape home screen of the big display, in three columns:
//   left   - selected profile, its target (long press edits it) and the
//            Weight | Time switch; GrindingUIController's grind and pulse
//            buttons sit at the bottom of this column
//   middle - Profiles | Graph switch over the profile list or the grind chart
//   right  - live data rows and the Settings button
// It replaces the ready and grinding screens in landscape. The screen only
// builds and shows widgets; DashboardUIController fills it and reacts to input.
class DashboardScreen {
public:
    enum class MiddleTab { PROFILES = 0, GRAPH = 1 };
    static constexpr int kDataRowCount = 5;

    // Input callbacks, wired once at creation. Radio callbacks get the selected
    // index (mode: 0 = weight, 1 = time; tab: MiddleTab), LVGL callbacks get
    // `user_data` as event user data; a profile row carries its list index as
    // object user data.
    struct Handlers {
        radio_button_callback_t on_mode_selected;
        radio_button_callback_t on_tab_selected;
        lv_event_cb_t on_profile_clicked;
        lv_event_cb_t on_target_long_pressed;
        lv_event_cb_t on_settings_clicked;
        void* user_data;
    };

    // `show_graph` false leaves out the Profiles | Graph switch and the graph:
    // the middle column is the profile list (no scale, no weight curve).
    void create(const Handlers& handlers, bool show_graph);
    void show();
    void hide();
    bool is_visible() const { return visible_; }

    // Left column
    void show_profile(const char* name, const char* target_text);
    void show_grinder_setting(uint8_t setting);  // "Grinder 30" under the target; 0 (not set) hides it
    void show_error(const char* message);
    void set_mode(GrindMode mode);
    // Dims the controls that only work on the idle dashboard (mode switch, Settings).
    void set_idle_controls_enabled(bool enabled);
    // false: the mode switch stays greyed on Time for good (time-only mode, no load cell).
    void set_mode_switch_available(bool available);
    // Horizontal centre of the left column relative to the screen centre.
    int32_t left_column_center_x() const;

    // Middle column
    void set_middle_tab(MiddleTab tab);
    MiddleTab get_middle_tab() const { return middle_tab_; }
    lv_obj_t* get_graph_container() const { return graph_container_; }  // null without graph
    // Recreates the profile rows; names and values hold `count` entries.
    void rebuild_profile_rows(const char* const names[], const char* const values[], int count);
    void update_profile_row(int index, const char* value, bool selected);
    int get_profile_row_count() const { return profile_row_count_; }

    // Right column: a row with a null name is hidden.
    void set_data_row(int row, const char* name, const char* value);
    void set_data_value(int row, const char* value);

private:
    lv_obj_t* create_column(int32_t width);
    void create_left_column();
    void create_middle_column();
    void create_right_column();

    Handlers handlers_{};
    lv_obj_t* screen_ = nullptr;
    lv_obj_t* left_column_ = nullptr;
    lv_obj_t* name_label_ = nullptr;
    lv_obj_t* target_label_ = nullptr;
    lv_obj_t* grinder_label_ = nullptr;
    lv_obj_t* mode_switch_ = nullptr;
    lv_obj_t* tab_switch_ = nullptr;
    lv_obj_t* profile_list_ = nullptr;
    lv_obj_t* graph_container_ = nullptr;
    lv_obj_t* profile_rows_[USER_PROFILE_MAX_COUNT] = {};
    lv_obj_t* profile_values_[USER_PROFILE_MAX_COUNT] = {};
    int profile_row_count_ = 0;
    lv_obj_t* data_rows_[kDataRowCount] = {};
    lv_obj_t* data_names_[kDataRowCount] = {};
    lv_obj_t* data_values_[kDataRowCount] = {};
    lv_obj_t* settings_button_ = nullptr;
    MiddleTab middle_tab_ = MiddleTab::PROFILES;
    bool show_graph_ = true;
    bool mode_switch_available_ = true;
    bool visible_ = false;
};

#endif  // HW_DISPLAY_NATIVE_LAYOUT
