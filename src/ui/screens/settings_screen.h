#pragma once
#include <lvgl.h>
#include "../../config/constants.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include "../../controllers/grind_mode.h"
#include "../controllers/settings_actions.h"

// Input callbacks of the settings page. Each gets `user_data` as event user
// data; a null callback is never called.
//   switches, segmented controls: LV_EVENT_VALUE_CHANGED
//   sliders: LV_EVENT_VALUE_CHANGED while dragging and LV_EVENT_RELEASED at the
//            end (tell them apart with lv_event_get_code)
//   bar buttons and Done: LV_EVENT_CLICKED
// The page passes all its input up to one event callback on its root (event
// bubbling, no LVGL event registration per control), so the control is
// lv_event_get_target_obj(e), not the current target. For a segmented control
// (grind mode, purge mode, orientation) the target is the control; read the
// choice with SettingsScreen::selected_*(). It only reports a change: tapping
// the selected option sends nothing.
struct SettingsScreenHandlers {
    lv_event_cb_t on_load_cell_changed = nullptr;
    lv_event_cb_t on_grind_mode_changed = nullptr;
    lv_event_cb_t on_swipe_changed = nullptr;
    lv_event_cb_t on_auto_start_changed = nullptr;
    lv_event_cb_t on_auto_return_changed = nullptr;
    lv_event_cb_t on_purge_mode_changed = nullptr;
    lv_event_cb_t on_purge_amount_changed = nullptr;
    lv_event_cb_t on_freshness_changed = nullptr;
    lv_event_cb_t on_brightness_changed = nullptr;
    lv_event_cb_t on_dimmed_changed = nullptr;
    lv_event_cb_t on_orientation_changed = nullptr;
    lv_event_cb_t on_ble_changed = nullptr;
    lv_event_cb_t on_ble_startup_changed = nullptr;

    lv_event_cb_t on_scale_clicked = nullptr;
    lv_event_cb_t on_calibrate_clicked = nullptr;
    lv_event_cb_t on_tune_pulses_clicked = nullptr;
    lv_event_cb_t on_motor_test_clicked = nullptr;
    lv_event_cb_t on_profiles_clicked = nullptr;
    lv_event_cb_t on_diagnostics_clicked = nullptr;
    lv_event_cb_t on_system_info_clicked = nullptr;
    lv_event_cb_t on_logs_data_clicked = nullptr;
    lv_event_cb_t on_stats_clicked = nullptr;
    lv_event_cb_t on_done_clicked = nullptr;

    void* user_data = nullptr;
};

// Landscape settings page of the big display: every setting on one 800x480
// page without scrolling. A title bar with Done, four columns
//   GRIND + AUTOMATION | PURGE | DISPLAY | BLUETOOTH
// and a bar with the menu's tools and info pages at the bottom.
// The page exists only while it is shown (create / destroy). It only builds
// and shows widgets; SettingsUIController fills it and reacts to input.
// It is built from the landscape page blocks (landscape_page.h: constant
// styles, fixed texts not copied, one event registration): the page costs as
// little internal RAM as possible.
class SettingsScreen {
public:
    // Builds the page on the active screen, behind the boot-time screens (all
    // hidden while it shows), so the status icons and dialogs stay on top.
    // `time_only` (no load cell) greys what needs the scale, as the menu does,
    // and adds a "Needs a load cell" hint to the title bar.
    void create(const SettingsScreenHandlers& handlers, bool time_only);
    // Deletes the page. Safe before create() and when called twice.
    void destroy();
    bool is_created() const { return widgets_.root != nullptr; }

    // Sets every control; unchanged controls are not redrawn.
    void show_values(const SettingsSnapshot& values);
    // Bluetooth status under the switches; may hold a line break.
    void set_ble_status(const char* text);
    // Bluetooth "On" switch, e.g. after the 30-minute timer turned Bluetooth off.
    void set_ble_enabled(bool enabled);

    // Value labels next to the sliders, for live updates while dragging.
    void update_purge_amount_label(float amount_g);
    void update_freshness_label(float hours);
    void update_brightness_label(int percent);
    void update_dimmed_label(int percent);

    // Segmented controls. The setters restore a choice (e.g. after a cancelled
    // restart dialog) without sending an event.
    GrindMode selected_grind_mode() const;
    void set_grind_mode(GrindMode mode);
    int selected_purge_mode() const;  // GrinderPurgeMode value, -1 without a selection
    void set_purge_mode(int mode);
    int selected_orientation() const;  // DisplayOrientation value, -1 without a selection
    void set_orientation(int orientation);

    // Controls (null before create(); orientation also without HW_DISPLAY_SUPPORTS_ORIENTATION).
    lv_obj_t* get_load_cell_switch() const { return widgets_.load_cell_switch; }
    lv_obj_t* get_grind_mode_control() const { return widgets_.grind_mode_control; }
    lv_obj_t* get_swipe_switch() const { return widgets_.swipe_switch; }
    lv_obj_t* get_auto_start_switch() const { return widgets_.auto_start_switch; }
    lv_obj_t* get_auto_return_switch() const { return widgets_.auto_return_switch; }
    lv_obj_t* get_purge_mode_control() const { return widgets_.purge_mode_control; }
    lv_obj_t* get_purge_amount_slider() const { return widgets_.purge_amount_slider; }
    lv_obj_t* get_freshness_slider() const { return widgets_.freshness_slider; }
    lv_obj_t* get_brightness_slider() const { return widgets_.brightness_slider; }
    lv_obj_t* get_dimmed_slider() const { return widgets_.dimmed_slider; }
    lv_obj_t* get_orientation_control() const { return widgets_.orientation_control; }
    lv_obj_t* get_ble_switch() const { return widgets_.ble_switch; }
    lv_obj_t* get_ble_startup_switch() const { return widgets_.ble_startup_switch; }

private:
    // Every object of the page; destroy() resets them all at once.
    struct Widgets {
        lv_obj_t* root = nullptr;
        lv_obj_t* load_cell_switch = nullptr;
        lv_obj_t* grind_mode_control = nullptr;
        lv_obj_t* swipe_switch = nullptr;
        lv_obj_t* auto_start_switch = nullptr;
        lv_obj_t* auto_return_switch = nullptr;
        lv_obj_t* purge_mode_control = nullptr;
        lv_obj_t* purge_amount_slider = nullptr;
        lv_obj_t* purge_amount_value = nullptr;
        lv_obj_t* freshness_slider = nullptr;
        lv_obj_t* freshness_value = nullptr;
        lv_obj_t* brightness_slider = nullptr;
        lv_obj_t* brightness_value = nullptr;
        lv_obj_t* dimmed_slider = nullptr;
        lv_obj_t* dimmed_value = nullptr;
        lv_obj_t* orientation_control = nullptr;
        lv_obj_t* ble_switch = nullptr;
        lv_obj_t* ble_startup_switch = nullptr;
        lv_obj_t* ble_status = nullptr;
        lv_obj_t* done_button = nullptr;
        lv_obj_t* bottom_bar = nullptr;
    };

    void create_top_bar(lv_obj_t* parent);
    void create_columns(lv_obj_t* parent);
    void create_grind_column(lv_obj_t* columns);
    void create_purge_column(lv_obj_t* columns);
    void create_display_column(lv_obj_t* columns);
    void create_bluetooth_column(lv_obj_t* columns);
    void create_bottom_bar(lv_obj_t* parent);
    // Greys a control that needs the load cell (time-only mode).
    void mark_needs_load_cell(lv_obj_t* object);

    // The page's one event callback (on the root): forwards input to the handlers.
    static void on_page_event(lv_event_t* e);
    // A tap on an option of a segmented control selects it and reports
    // LV_EVENT_VALUE_CHANGED on the control. False for any other object.
    bool select_tapped_option(lv_obj_t* target);
    lv_event_cb_t button_handler(const lv_obj_t* button) const;    // bar buttons and Done
    lv_event_cb_t control_handler(const lv_obj_t* control) const;  // switches, sliders, segmented controls

    SettingsScreenHandlers handlers_{};
    Widgets widgets_{};
    bool time_only_ = false;
};

#endif  // HW_DISPLAY_NATIVE_LAYOUT
