#include "settings_screen.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include "../../hardware/display_orientation.h"
#include "../ui_helpers.h"
#include "../ui_metrics.h"
#include "settings_screen_styles.h"

namespace style = settings_style;

namespace {
constexpr int32_t kSwitchExtClickPx = 8;  // 30 + 2 x 8 = 46 px touch height, inside the 48 px row
constexpr int32_t kSliderExtClickPx = (style::kTouchSizePx - style::kSliderTrackHeightPx) / 2;  // the holder's height
constexpr int kBrightnessMaxPercent = 100;

// Part | state as a plain selector (or-ing the two enum types is deprecated in C++20).
constexpr lv_style_selector_t kCheckedIndicator = static_cast<lv_style_selector_t>(LV_PART_INDICATOR) | LV_STATE_CHECKED;

// Option order = stored value of the setting.
const char* const kModeOptions[] = {"Weight", "Time"};
static_assert(static_cast<int>(GrindMode::WEIGHT) == 0 && static_cast<int>(GrindMode::TIME) == 1,
              "kModeOptions follows GrindMode");
const char* const kPurgeOptions[] = {"Keep", "Remove"};
static_assert(static_cast<int>(GrinderPurgeMode::PRIME) == 0 && static_cast<int>(GrinderPurgeMode::PURGE) == 1,
              "kPurgeOptions follows GrinderPurgeMode");
const char* const kOrientationOptions[] = {"Landscape", "Portrait", "Land. 180°", "Port. 180°"};
static_assert(std::size(kOrientationOptions) == kDisplayOrientationCount &&
                  static_cast<int>(DisplayOrientation::PORTRAIT_FLIPPED) == 3,
              "kOrientationOptions follows DisplayOrientation");
static_assert(kDisplayOrientationCount <= style::kOptionCellCount, "a segmented control has at most four options");

struct BarButton {
    const char* text;
    lv_event_cb_t SettingsScreenHandlers::*handler;
    bool needs_load_cell;
    bool is_profiles;  // the settings entry among tools and info: a bit wider and lighter
};

// The child index of a bar button is its entry here.
const BarButton kBarButtons[] = {
    {"Scale", &SettingsScreenHandlers::on_scale_clicked, true, false},
    {"Calibrate", &SettingsScreenHandlers::on_calibrate_clicked, true, false},
    {"Tune\nPulses", &SettingsScreenHandlers::on_tune_pulses_clicked, true, false},
    {"Motor\nTest", &SettingsScreenHandlers::on_motor_test_clicked, false, false},
    {"Profiles", &SettingsScreenHandlers::on_profiles_clicked, false, true},
    {"Diag-\nnostics", &SettingsScreenHandlers::on_diagnostics_clicked, false, false},
    {"System\nInfo", &SettingsScreenHandlers::on_system_info_clicked, false, false},
    {"Logs &\nData", &SettingsScreenHandlers::on_logs_data_clicked, false, false},
    {"Stats", &SettingsScreenHandlers::on_stats_clicked, false, false},
};

// Every container below the root: the shared plain look plus its own style.
// Input passes up to the root's event callback (event bubbling).
lv_obj_t* create_container(lv_obj_t* parent, const lv_style_t& look) {
    lv_obj_t* obj = lv_obj_create(parent);
    lv_obj_add_style(obj, &style::kPlain, 0);
    lv_obj_add_style(obj, &look, 0);
    lv_obj_set_scrollable(obj, false);
    lv_obj_set_event_bubble(obj, true);
    return obj;
}

// `text` must outlive the label (string literals): it is not copied. Font and
// colour are inherited unless `look` sets them.
lv_obj_t* create_label(lv_obj_t* parent, const char* text, const lv_style_t* look = nullptr) {
    lv_obj_t* label = lv_label_create(parent);
    lv_label_set_text_static(label, text);
    if (look) {
        lv_obj_add_style(label, look, 0);
    }
    return label;
}

// lv_label_set_text() redraws the label even for the same text.
void set_label_text_if_changed(lv_obj_t* label, const char* text) {
    if (!label) {
        return;
    }
    const char* shown = lv_label_get_text(label);
    if (shown && std::strcmp(shown, text) == 0) {
        return;
    }
    lv_label_set_text(label, text);
}

void set_percent_label(lv_obj_t* label, int percent) {
    char text[8];
    std::snprintf(text, sizeof(text), "%d %%", percent);
    set_label_text_if_changed(label, text);
}

int brightness_percent(float brightness) {
    const int percent = static_cast<int>(brightness * 100.0f + 0.5f);
    return std::clamp(percent, static_cast<int>(HW_DISPLAY_MINIMAL_BRIGHTNESS_PERCENT), kBrightnessMaxPercent);
}

void set_switch(lv_obj_t* toggle, bool on) {
    if (!toggle) {
        return;
    }
    if (on) {
        lv_obj_add_state(toggle, LV_STATE_CHECKED);  // no redraw when the state is already set
    } else {
        lv_obj_remove_state(toggle, LV_STATE_CHECKED);
    }
}

// `text` is a string literal (not copied).
lv_obj_t* create_page_button(lv_obj_t* parent, const char* text, const lv_style_t& role) {
    lv_obj_t* button = lv_button_create(parent);
    lv_obj_add_style(button, &style::kPageButton, 0);
    lv_obj_add_style(button, &role, 0);
    lv_obj_set_event_bubble(button, true);
    create_label(button, text);
    return button;
}

// Column section title, e.g. "GRIND".
void create_header(lv_obj_t* column, const char* text) {
    create_label(column, text, &style::kHeader);
}

// Label left, switch right.
lv_obj_t* create_toggle_row(lv_obj_t* column, const char* text, lv_obj_t** out_switch) {
    lv_obj_t* row = create_container(column, style::kToggleRow);
    create_label(row, text);

    lv_obj_t* toggle = lv_switch_create(row);
    lv_obj_add_style(toggle, &style::kSwitch, LV_PART_MAIN);
    lv_obj_add_style(toggle, &style::kSwitchOn, kCheckedIndicator);
    lv_obj_add_style(toggle, &style::kSwitchKnob, LV_PART_KNOB);
    lv_obj_set_ext_click_area(toggle, UI_PX(kSwitchExtClickPx));  // stays inside the row, which is hit-tested first
    lv_obj_set_event_bubble(toggle, true);
    *out_switch = toggle;
    return row;
}

void select_segment(lv_obj_t* control, int index) {
    if (!control) {
        return;
    }
    const int count = static_cast<int>(lv_obj_get_child_count(control));
    if (index < 0 || index >= count) {
        return;  // unknown value: keep the shown choice
    }
    for (int i = 0; i < count; ++i) {
        lv_obj_t* button = lv_obj_get_child(control, i);
        if (i == index) {
            lv_obj_add_state(button, LV_STATE_CHECKED);  // only the two changed buttons redraw
        } else {
            lv_obj_remove_state(button, LV_STATE_CHECKED);
        }
    }
}

int selected_segment(const lv_obj_t* control) {
    if (!control) {
        return -1;
    }
    const int count = static_cast<int>(lv_obj_get_child_count(control));
    for (int i = 0; i < count; ++i) {
        if (lv_obj_has_state(lv_obj_get_child(control, i), LV_STATE_CHECKED)) {
            return i;
        }
    }
    return -1;
}

// Two buttons per row (2 or 4 options); the selected one is red. A button's
// child index is its option.
lv_obj_t* create_segmented(lv_obj_t* parent, const char* const options[], size_t count) {
    lv_obj_t* control = create_container(parent, style::kSegmented);
    lv_obj_add_style(control, count > 2 ? &style::kSegmentedTwoRows : &style::kSegmentedOneRow, 0);

    for (size_t i = 0; i < count && i < style::kOptionCellCount; ++i) {
        lv_obj_t* button = create_page_button(control, options[i], *style::kOptionCells[i]);
        lv_obj_add_style(button, &style::kOptionSelected, LV_STATE_CHECKED);
    }
    return control;
}

// Caption above a segmented control.
lv_obj_t* create_choice_row(lv_obj_t* column, const char* text, const char* const options[], size_t count,
                            lv_obj_t** out_control) {
    lv_obj_t* row = create_container(column, style::kStackedRow);
    create_label(row, text);
    *out_control = create_segmented(row, options, count);
    return row;
}

// Caption and value above a thin track. The track sits in a holder as tall
// as a touch target, inset by the knob radius so the knob is never clipped.
lv_obj_t* create_slider_row(lv_obj_t* column, const char* text, int32_t min, int32_t max, lv_obj_t** out_slider,
                            lv_obj_t** out_value) {
    lv_obj_t* row = create_container(column, style::kStackedRow);

    lv_obj_t* caption = create_container(row, style::kCaption);
    create_label(caption, text);
    *out_value = create_label(caption, "", &style::kValue);

    lv_obj_t* holder = create_container(row, style::kSliderHolder);
    lv_obj_t* slider = lv_slider_create(holder);
    lv_obj_add_style(slider, &style::kSlider, LV_PART_MAIN);
    lv_obj_add_style(slider, &style::kSliderIndicator, LV_PART_INDICATOR);
    lv_obj_add_style(slider, &style::kSliderKnob, LV_PART_KNOB);
    lv_obj_set_ext_click_area(slider, UI_PX(kSliderExtClickPx));
    lv_slider_set_range(slider, min, max);
    lv_obj_set_event_bubble(slider, true);
    *out_slider = slider;
    return row;
}

lv_obj_t* create_column(lv_obj_t* columns, const lv_style_t& width, bool separator_right) {
    lv_obj_t* column = create_container(columns, style::kColumn);
    lv_obj_add_style(column, &width, 0);
    if (separator_right) {
        lv_obj_add_style(column, &style::kColumnSeparator, 0);
    }
    return column;
}
}  // namespace

void SettingsScreen::create(const SettingsScreenHandlers& handlers, bool time_only) {
    destroy();  // a second create() replaces the page
    handlers_ = handlers;
    time_only_ = time_only;

    // The root stops the input's way up (no event bubbling to the screen).
    lv_obj_t* root = lv_obj_create(lv_screen_active());
    lv_obj_add_style(root, &style::kPlain, 0);
    lv_obj_add_style(root, &style::kRoot, 0);
    lv_obj_set_scrollable(root, false);
    // Behind the screens created at boot (all hidden while the page shows), so
    // the status icons, the blocking overlay and the dialogs stay on top.
    lv_obj_move_to_index(root, 0);
    widgets_.root = root;

    create_top_bar(root);
    create_columns(root);
    create_bottom_bar(root);

    // One LVGL event registration for the whole page: each one costs a few
    // small blocks of internal RAM, so the controls do not get their own.
    lv_obj_set_user_data(root, this);
    lv_obj_add_event_cb(root, on_page_event, LV_EVENT_ALL, handlers_.user_data);
}

void SettingsScreen::destroy() {
    if (widgets_.root) {
        lv_obj_delete(widgets_.root);
    }
    widgets_ = Widgets{};
}

void SettingsScreen::create_top_bar(lv_obj_t* parent) {
    lv_obj_t* bar = create_container(parent, style::kTopBar);
    create_label(bar, "Settings", &style::kTitle);
    if (time_only_) {
        // One hint for every greyed control (the columns have no room for more).
        create_label(bar, "Needs a load cell", &style::kHint);
    }
    create_container(bar, style::kSpacer);  // pushes Done to the right
    widgets_.done_button = create_page_button(bar, "Done", style::kDoneButton);
}

void SettingsScreen::create_columns(lv_obj_t* parent) {
    lv_obj_t* columns = create_container(parent, style::kColumns);
    create_grind_column(columns);
    create_purge_column(columns);
    create_display_column(columns);
    create_bluetooth_column(columns);
}

void SettingsScreen::create_grind_column(lv_obj_t* columns) {
    lv_obj_t* column = create_column(columns, style::kGrindColumn, true);

    create_header(column, "GRIND");
    create_toggle_row(column, "Load cell", &widgets_.load_cell_switch);
    mark_needs_load_cell(
        create_choice_row(column, "Mode", kModeOptions, std::size(kModeOptions), &widgets_.grind_mode_control));
    mark_needs_load_cell(create_toggle_row(column, "Swipe", &widgets_.swipe_switch));

    create_header(column, "AUTOMATION");
    mark_needs_load_cell(create_toggle_row(column, "Start on cup", &widgets_.auto_start_switch));
    mark_needs_load_cell(create_toggle_row(column, "Return on\nremoval", &widgets_.auto_return_switch));
}

void SettingsScreen::create_purge_column(lv_obj_t* columns) {
    lv_obj_t* column = create_column(columns, style::kPurgeColumn, true);

    create_header(column, "PURGE");
    mark_needs_load_cell(
        create_choice_row(column, "Grounds", kPurgeOptions, std::size(kPurgeOptions), &widgets_.purge_mode_control));
    mark_needs_load_cell(create_slider_row(column, "Amount", SettingsActions::kPurgeSliderMin,
                                           SettingsActions::kPurgeSliderMax, &widgets_.purge_amount_slider,
                                           &widgets_.purge_amount_value));
    mark_needs_load_cell(create_slider_row(column, "Fresh for", 0, SettingsActions::kFreshnessStepCount - 1,
                                           &widgets_.freshness_slider, &widgets_.freshness_value));
}

void SettingsScreen::create_display_column(lv_obj_t* columns) {
    lv_obj_t* column = create_column(columns, style::kDisplayColumn, true);

    create_header(column, "DISPLAY");
    create_slider_row(column, "Brightness", HW_DISPLAY_MINIMAL_BRIGHTNESS_PERCENT, kBrightnessMaxPercent,
                      &widgets_.brightness_slider, &widgets_.brightness_value);
    create_slider_row(column, "Dimmed", HW_DISPLAY_MINIMAL_BRIGHTNESS_PERCENT, kBrightnessMaxPercent,
                      &widgets_.dimmed_slider, &widgets_.dimmed_value);

#if HW_DISPLAY_SUPPORTS_ORIENTATION
    create_header(column, "ORIENTATION");
    widgets_.orientation_control = create_segmented(column, kOrientationOptions, std::size(kOrientationOptions));
#endif
}

void SettingsScreen::create_bluetooth_column(lv_obj_t* columns) {
    lv_obj_t* column = create_column(columns, style::kBluetoothColumn, false);

    create_header(column, "BLUETOOTH");
    create_toggle_row(column, "On", &widgets_.ble_switch);
    create_toggle_row(column, "At startup", &widgets_.ble_startup_switch);
    widgets_.ble_status = create_label(column, "", &style::kBleStatus);  // wraps (the label default)
}

void SettingsScreen::create_bottom_bar(lv_obj_t* parent) {
    lv_obj_t* bar = create_container(parent, style::kBottomBar);
    widgets_.bottom_bar = bar;

    for (const BarButton& entry : kBarButtons) {
        lv_obj_t* button =
            create_page_button(bar, entry.text, entry.is_profiles ? style::kProfilesButton : style::kBarButton);
        if (entry.needs_load_cell) {
            mark_needs_load_cell(button);
        }
    }
}

void SettingsScreen::mark_needs_load_cell(lv_obj_t* object) {
    if (time_only_) {
        style_as_unavailable_shared(object);  // the menu's greying, without a local style per object
    }
}

void SettingsScreen::on_page_event(lv_event_t* e) {
    const lv_event_code_t code = lv_event_get_code(e);
    if (code != LV_EVENT_CLICKED && code != LV_EVENT_VALUE_CHANGED && code != LV_EVENT_RELEASED) {
        return;
    }

    auto* screen = static_cast<SettingsScreen*>(lv_obj_get_user_data(lv_event_get_current_target_obj(e)));
    lv_obj_t* target = lv_event_get_target_obj(e);
    lv_event_cb_t handler = nullptr;
    if (code == LV_EVENT_CLICKED) {
        if (!screen->select_tapped_option(target)) {
            handler = screen->button_handler(target);
        }
    } else if (code == LV_EVENT_VALUE_CHANGED) {
        handler = screen->control_handler(target);
    } else if (lv_obj_check_type(target, &lv_slider_class)) {
        handler = screen->control_handler(target);  // released: the end of a slider drag
    }

    if (handler) {
        handler(e);  // its user data is the handlers' (the root's registration)
    }
}

bool SettingsScreen::select_tapped_option(lv_obj_t* target) {
    lv_obj_t* control = lv_obj_get_parent(target);
    if (!control || (control != widgets_.grind_mode_control && control != widgets_.purge_mode_control &&
                     control != widgets_.orientation_control)) {
        return false;
    }
    if (!lv_obj_has_state(target, LV_STATE_CHECKED)) {
        select_segment(control, lv_obj_get_index(target));
        lv_obj_send_event(control, LV_EVENT_VALUE_CHANGED, nullptr);  // comes back as the control's change
    }
    return true;
}

lv_event_cb_t SettingsScreen::button_handler(const lv_obj_t* button) const {
    if (button == widgets_.done_button) {
        return handlers_.on_done_clicked;
    }
    if (lv_obj_get_parent(button) != widgets_.bottom_bar) {
        return nullptr;
    }
    const int32_t index = lv_obj_get_index(button);
    if (index < 0 || index >= static_cast<int32_t>(std::size(kBarButtons))) {
        return nullptr;
    }
    return handlers_.*kBarButtons[index].handler;
}

lv_event_cb_t SettingsScreen::control_handler(const lv_obj_t* control) const {
    const struct {
        const lv_obj_t* control;
        lv_event_cb_t handler;
    } controls[] = {
        {widgets_.load_cell_switch, handlers_.on_load_cell_changed},
        {widgets_.grind_mode_control, handlers_.on_grind_mode_changed},
        {widgets_.swipe_switch, handlers_.on_swipe_changed},
        {widgets_.auto_start_switch, handlers_.on_auto_start_changed},
        {widgets_.auto_return_switch, handlers_.on_auto_return_changed},
        {widgets_.purge_mode_control, handlers_.on_purge_mode_changed},
        {widgets_.purge_amount_slider, handlers_.on_purge_amount_changed},
        {widgets_.freshness_slider, handlers_.on_freshness_changed},
        {widgets_.brightness_slider, handlers_.on_brightness_changed},
        {widgets_.dimmed_slider, handlers_.on_dimmed_changed},
        {widgets_.orientation_control, handlers_.on_orientation_changed},
        {widgets_.ble_switch, handlers_.on_ble_changed},
        {widgets_.ble_startup_switch, handlers_.on_ble_startup_changed},
    };
    for (const auto& entry : controls) {
        if (entry.control && entry.control == control) {
            return entry.handler;
        }
    }
    return nullptr;
}

void SettingsScreen::show_values(const SettingsSnapshot& values) {
    if (!is_created()) {
        return;
    }

    set_switch(widgets_.load_cell_switch, values.load_cell_installed);
    set_grind_mode(values.grind_mode);
    set_switch(widgets_.swipe_switch, values.swipe);
    set_switch(widgets_.auto_start_switch, values.auto_start);
    set_switch(widgets_.auto_return_switch, values.auto_return);

    set_purge_mode(values.purge_mode);
    lv_slider_set_value(widgets_.purge_amount_slider, SettingsActions::purge_amount_to_slider(values.purge_amount_g),
                        LV_ANIM_OFF);
    update_purge_amount_label(values.purge_amount_g);
    lv_slider_set_value(widgets_.freshness_slider, SettingsActions::freshness_step_for_hours(values.freshness_hours),
                        LV_ANIM_OFF);
    update_freshness_label(values.freshness_hours);  // the saved hours, as the menu shows them

    const int brightness = brightness_percent(values.brightness_normal);
    lv_slider_set_value(widgets_.brightness_slider, brightness, LV_ANIM_OFF);
    update_brightness_label(brightness);
    const int dimmed = brightness_percent(values.brightness_dimmed);
    lv_slider_set_value(widgets_.dimmed_slider, dimmed, LV_ANIM_OFF);
    update_dimmed_label(dimmed);
    set_orientation(values.orientation);

    set_switch(widgets_.ble_switch, values.ble_enabled);
    set_switch(widgets_.ble_startup_switch, values.ble_startup);
}

void SettingsScreen::set_ble_status(const char* text) {
    set_label_text_if_changed(widgets_.ble_status, text ? text : "");
}

void SettingsScreen::set_ble_enabled(bool enabled) {
    set_switch(widgets_.ble_switch, enabled);
}

void SettingsScreen::update_purge_amount_label(float amount_g) {
    char text[16];
    std::snprintf(text, sizeof(text), "%.1f g", amount_g);
    set_label_text_if_changed(widgets_.purge_amount_value, text);
}

void SettingsScreen::update_freshness_label(float hours) {
    char text[16];
    std::snprintf(text, sizeof(text), hours < 1.0f ? "%.1f h" : "%.0f h", hours);
    set_label_text_if_changed(widgets_.freshness_value, text);
}

void SettingsScreen::update_brightness_label(int percent) {
    set_percent_label(widgets_.brightness_value, percent);
}

void SettingsScreen::update_dimmed_label(int percent) {
    set_percent_label(widgets_.dimmed_value, percent);
}

GrindMode SettingsScreen::selected_grind_mode() const {
    return selected_segment(widgets_.grind_mode_control) == static_cast<int>(GrindMode::TIME) ? GrindMode::TIME
                                                                                              : GrindMode::WEIGHT;
}

void SettingsScreen::set_grind_mode(GrindMode mode) {
    select_segment(widgets_.grind_mode_control, static_cast<int>(mode));
}

int SettingsScreen::selected_purge_mode() const {
    return selected_segment(widgets_.purge_mode_control);
}

void SettingsScreen::set_purge_mode(int mode) {
    select_segment(widgets_.purge_mode_control, mode);
}

int SettingsScreen::selected_orientation() const {
    return selected_segment(widgets_.orientation_control);
}

void SettingsScreen::set_orientation(int orientation) {
    select_segment(widgets_.orientation_control, orientation);
}

#endif  // HW_DISPLAY_NATIVE_LAYOUT
