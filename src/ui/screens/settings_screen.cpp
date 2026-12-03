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

namespace {
// Layout of the 800x480 page in real pixels (UI_PX marks them as design sizes).
// The columns get 480 - 52 - 86 = 342 px; the grind column needs 328.
constexpr int32_t kTopBarHeightPx = 52;
constexpr int32_t kBottomBarHeightPx = 86;
constexpr int32_t kGrindColumnWidthPx = 190;
constexpr int32_t kPurgeColumnWidthPx = 210;
constexpr int32_t kDisplayColumnWidthPx = 220;  // Bluetooth takes the rest (180 px)
constexpr int32_t kColumnPadHorPx = 10;
constexpr int32_t kColumnPadVerPx = 6;
constexpr int32_t kTitlePadLeftPx = 16;
constexpr int32_t kStatusIconSpacePx = 80;  // the BLE and warning icons sit top right
constexpr int32_t kHintPadLeftPx = 20;
constexpr int32_t kDoneButtonWidthPx = 104;
constexpr int32_t kTouchSizePx = 44;  // smallest touch target
constexpr int32_t kHeaderPadTopPx = 8;
constexpr int32_t kHeaderPadBottomPx = 4;
constexpr int32_t kHeaderLetterSpacePx = 1;
constexpr int32_t kToggleRowHeightPx = 48;
constexpr int32_t kToggleRowGapPx = 8;
constexpr int32_t kSwitchWidthPx = 56;
constexpr int32_t kSwitchHeightPx = 30;
constexpr int32_t kSwitchExtClickPx = 8;  // 30 + 2 x 8 = 46 px touch height
constexpr int32_t kStackedRowPadTopPx = 4;
constexpr int32_t kStackedRowGapPx = 4;  // caption above a segmented control or slider
constexpr int32_t kSegmentGapPx = 6;
constexpr int32_t kSliderTrackHeightPx = 8;
constexpr int32_t kSliderKnobPadPx = 8;  // knob = track + 2 x 8 = 24 px
constexpr int32_t kSliderKnobRadiusPx = kSliderTrackHeightPx / 2 + kSliderKnobPadPx;
constexpr int32_t kSliderExtClickPx = (kTouchSizePx - kSliderTrackHeightPx) / 2;
constexpr int32_t kBleStatusPadTopPx = 6;
constexpr int32_t kBarPadPx = 8;
constexpr int32_t kBarGapPx = 6;
constexpr int32_t kButtonRadiusPx = 10;
constexpr int kBrightnessMaxPercent = 100;

constexpr uint32_t kSeparatorColor = 0x333333;
constexpr uint32_t kButtonColor = 0x262626;
constexpr uint32_t kButtonBorderColor = 0x444444;
constexpr uint32_t kProfilesButtonColor = 0x333333;
constexpr uint32_t kSwitchOffColor = 0x444444;
constexpr uint32_t kSliderTrackColor = 0x333333;

// Part | state as a plain selector (or-ing the two enum types is deprecated in C++20).
constexpr lv_style_selector_t kCheckedIndicator = static_cast<lv_style_selector_t>(LV_PART_INDICATOR) | LV_STATE_CHECKED;

const lv_font_t* const kTextFont = UI_FONT(16);  // the smallest size; text stays >= 15 px
const lv_font_t* const kDoneFont = UI_FONT(24);
const lv_font_t* const kTitleFont = UI_FONT(28);

// Segmented controls: two equal buttons per row; a button's child index is its option.
const int32_t kSegmentColumns[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
const int32_t kSegmentOneRow[] = {UI_PX(kTouchSizePx), LV_GRID_TEMPLATE_LAST};
const int32_t kSegmentTwoRows[] = {UI_PX(kTouchSizePx), UI_PX(kTouchSizePx), LV_GRID_TEMPLATE_LAST};

// Option order = stored value of the setting.
const char* const kModeOptions[] = {"Weight", "Time"};
static_assert(static_cast<int>(GrindMode::WEIGHT) == 0 && static_cast<int>(GrindMode::TIME) == 1,
              "kModeOptions follows GrindMode");
const char* const kPurgeOptions[] = {"Keep", "Remove"};
static_assert(static_cast<int>(GrinderPurgeMode::PRIME) == 0 && static_cast<int>(GrinderPurgeMode::PURGE) == 1,
              "kPurgeOptions follows GrinderPurgeMode");
const char* const kOrientationOptions[] = {"Landscape", "Portrait", "Land. 180\u00B0", "Port. 180\u00B0"};
static_assert(std::size(kOrientationOptions) == kDisplayOrientationCount &&
                  static_cast<int>(DisplayOrientation::PORTRAIT_FLIPPED) == 3,
              "kOrientationOptions follows DisplayOrientation");

struct BarButton {
    const char* text;
    lv_event_cb_t SettingsScreenHandlers::*handler;
    bool needs_load_cell;
    bool is_profiles;  // the settings entry among tools and info: a bit wider and lighter
};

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
constexpr uint8_t kBarButtonGrow = 5;
constexpr uint8_t kProfilesButtonGrow = 6;  // 1.2 x the others

void make_plain_container(lv_obj_t* obj) {
    lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_radius(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_set_style_pad_gap(obj, 0, 0);  // the theme's default flex gap would eat the column space
    lv_obj_set_scrollable(obj, false);
}

lv_obj_t* create_container(lv_obj_t* parent) {
    lv_obj_t* obj = lv_obj_create(parent);
    make_plain_container(obj);
    return obj;
}

// Rows centre their items vertically; columns align them left.
void set_flex(lv_obj_t* obj, lv_flex_flow_t flow, lv_flex_align_t main_place) {
    const lv_flex_align_t cross_place = flow == LV_FLEX_FLOW_ROW ? LV_FLEX_ALIGN_CENTER : LV_FLEX_ALIGN_START;
    lv_obj_set_layout(obj, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(obj, flow);
    lv_obj_set_flex_align(obj, main_place, cross_place, LV_FLEX_ALIGN_START);
}

void add_separator(lv_obj_t* obj, lv_border_side_t side) {
    lv_obj_set_style_border_side(obj, side, 0);
    lv_obj_set_style_border_width(obj, UI_PX(1), 0);
    lv_obj_set_style_border_color(obj, lv_color_hex(kSeparatorColor), 0);
}

lv_obj_t* create_text(lv_obj_t* parent, const char* text, uint32_t color) {
    lv_obj_t* label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, kTextFont, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_label_set_text(label, text);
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

// Flat, dark button with a thin border (the theme's shadow costs drawing time).
lv_obj_t* create_page_button(lv_obj_t* parent, const char* text, uint32_t color, const lv_font_t* font) {
    lv_obj_t* button = lv_button_create(parent);
    lv_obj_set_style_radius(button, UI_PX(kButtonRadiusPx), 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(color), 0);
    lv_obj_set_style_border_width(button, UI_PX(1), 0);
    lv_obj_set_style_border_color(button, lv_color_hex(kButtonBorderColor), 0);
    lv_obj_set_style_shadow_width(button, 0, 0);
    lv_obj_set_style_pad_all(button, 0, 0);
    lv_obj_set_style_text_font(button, font, 0);
    lv_obj_set_style_text_color(button, lv_color_hex(THEME_COLOR_TEXT_PRIMARY), 0);
    lv_obj_set_style_text_align(button, LV_TEXT_ALIGN_CENTER, 0);

    lv_obj_t* label = lv_label_create(button);
    lv_label_set_text(label, text);
    lv_obj_center(label);
    return button;
}

// Column section title, e.g. "GRIND".
void create_header(lv_obj_t* column, const char* text) {
    lv_obj_t* header = create_text(column, text, THEME_COLOR_SECONDARY);
    lv_obj_set_style_text_letter_space(header, UI_PX(kHeaderLetterSpacePx), 0);
    lv_obj_set_style_pad_top(header, UI_PX(kHeaderPadTopPx), 0);
    lv_obj_set_style_pad_bottom(header, UI_PX(kHeaderPadBottomPx), 0);
}

// Label left, switch right. A long label wraps ("Return on removal").
lv_obj_t* create_toggle_row(lv_obj_t* column, const char* text, lv_obj_t** out_switch) {
    lv_obj_t* row = create_container(column);
    lv_obj_set_size(row, LV_PCT(100), UI_PX(kToggleRowHeightPx));
    set_flex(row, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_column(row, UI_PX(kToggleRowGapPx), 0);

    lv_obj_t* label = create_text(row, text, THEME_COLOR_TEXT_PRIMARY);
    lv_obj_set_flex_grow(label, 1);
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);

    lv_obj_t* toggle = lv_switch_create(row);
    lv_obj_set_size(toggle, UI_PX(kSwitchWidthPx), UI_PX(kSwitchHeightPx));
    lv_obj_set_ext_click_area(toggle, UI_PX(kSwitchExtClickPx));  // stays inside the row, which is hit-tested first
    lv_obj_set_style_bg_color(toggle, lv_color_hex(kSwitchOffColor), LV_PART_MAIN);
    lv_obj_set_style_bg_color(toggle, lv_color_hex(THEME_COLOR_PRIMARY), kCheckedIndicator);
    lv_obj_set_style_bg_color(toggle, lv_color_white(), LV_PART_KNOB);
    lv_obj_set_style_anim_duration(toggle, 0, LV_PART_MAIN);  // the knob jumps: no animation frames
    *out_switch = toggle;
    return row;
}

// Caption above a control (segmented control or slider).
lv_obj_t* create_stacked_row(lv_obj_t* column) {
    lv_obj_t* row = create_container(column);
    lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
    set_flex(row, LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_top(row, UI_PX(kStackedRowPadTopPx), 0);
    lv_obj_set_style_pad_row(row, UI_PX(kStackedRowGapPx), 0);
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

// Selects the tapped option and reports the change on the control.
void on_segment_clicked(lv_event_t* e) {
    lv_obj_t* button = lv_event_get_current_target_obj(e);
    if (lv_obj_has_state(button, LV_STATE_CHECKED)) {
        return;  // already selected
    }
    lv_obj_t* control = lv_obj_get_parent(button);
    select_segment(control, lv_obj_get_index(button));
    lv_obj_send_event(control, LV_EVENT_VALUE_CHANGED, nullptr);  // its handler may delete the page
}

// Two buttons per row (2 or 4 options); the selected one is red.
lv_obj_t* create_segmented(lv_obj_t* parent, const char* const options[], size_t count) {
    lv_obj_t* control = create_container(parent);
    lv_obj_set_size(control, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_grid_dsc_array(control, kSegmentColumns, count > 2 ? kSegmentTwoRows : kSegmentOneRow);
    lv_obj_set_style_pad_column(control, UI_PX(kSegmentGapPx), 0);
    lv_obj_set_style_pad_row(control, UI_PX(kSegmentGapPx), 0);

    for (size_t i = 0; i < count; ++i) {
        lv_obj_t* button = create_page_button(control, options[i], kButtonColor, kTextFont);
        lv_obj_set_style_bg_color(button, lv_color_hex(THEME_COLOR_PRIMARY), LV_STATE_CHECKED);
        lv_obj_set_style_border_color(button, lv_color_hex(THEME_COLOR_PRIMARY), LV_STATE_CHECKED);
        lv_obj_set_grid_cell(button, LV_GRID_ALIGN_STRETCH, i % 2, 1, LV_GRID_ALIGN_STRETCH, i / 2, 1);
        lv_obj_add_event_cb(button, on_segment_clicked, LV_EVENT_CLICKED, nullptr);
    }
    return control;
}

lv_obj_t* create_choice_row(lv_obj_t* column, const char* text, const char* const options[], size_t count,
                            lv_obj_t** out_control) {
    lv_obj_t* row = create_stacked_row(column);
    create_text(row, text, THEME_COLOR_TEXT_PRIMARY);
    *out_control = create_segmented(row, options, count);
    return row;
}

// Caption and value above a thin track. The track sits in a holder as tall
// as a touch target, inset by the knob radius so the knob is never clipped.
lv_obj_t* create_slider_row(lv_obj_t* column, const char* text, int32_t min, int32_t max, lv_obj_t** out_slider,
                            lv_obj_t** out_value) {
    lv_obj_t* row = create_stacked_row(column);

    lv_obj_t* caption = create_container(row);
    lv_obj_set_size(caption, LV_PCT(100), LV_SIZE_CONTENT);
    set_flex(caption, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_SPACE_BETWEEN);
    create_text(caption, text, THEME_COLOR_TEXT_PRIMARY);
    *out_value = create_text(caption, "", THEME_COLOR_ACCENT);

    lv_obj_t* holder = create_container(row);
    lv_obj_set_size(holder, LV_PCT(100), UI_PX(kTouchSizePx));
    lv_obj_set_style_pad_hor(holder, UI_PX(kSliderKnobRadiusPx), 0);

    lv_obj_t* slider = lv_slider_create(holder);
    lv_obj_set_size(slider, LV_PCT(100), UI_PX(kSliderTrackHeightPx));
    lv_obj_center(slider);
    lv_obj_set_ext_click_area(slider, UI_PX(kSliderExtClickPx));  // the holder's full height
    lv_slider_set_range(slider, min, max);
    lv_obj_set_style_bg_color(slider, lv_color_hex(kSliderTrackColor), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_MAIN);  // the theme draws the track at 20 %
    lv_obj_set_style_bg_color(slider, lv_color_hex(THEME_COLOR_PRIMARY), LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(slider, lv_color_white(), LV_PART_KNOB);
    lv_obj_set_style_pad_all(slider, UI_PX(kSliderKnobPadPx), LV_PART_KNOB);
    *out_slider = slider;
    return row;
}

lv_obj_t* create_column(lv_obj_t* columns, int32_t width, bool separator_right) {
    lv_obj_t* column = create_container(columns);
    lv_obj_set_height(column, LV_PCT(100));
    if (width > 0) {
        lv_obj_set_width(column, width);
    } else {
        lv_obj_set_flex_grow(column, 1);
    }
    lv_obj_set_style_pad_hor(column, UI_PX(kColumnPadHorPx), 0);
    lv_obj_set_style_pad_ver(column, UI_PX(kColumnPadVerPx), 0);
    set_flex(column, LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_START);
    if (separator_right) {
        add_separator(column, LV_BORDER_SIDE_RIGHT);
    }
    return column;
}
}  // namespace

void SettingsScreen::create(const SettingsScreenHandlers& handlers, bool time_only) {
    destroy();  // a second create() replaces the page
    handlers_ = handlers;
    time_only_ = time_only;

    lv_obj_t* root = create_container(lv_screen_active());
    lv_obj_set_size(root, LV_PCT(100), LV_PCT(100));
    set_flex(root, LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_START);
    // Behind the screens created at boot (all hidden while the page shows), so
    // the status icons, the blocking overlay and the dialogs stay on top.
    lv_obj_move_to_index(root, 0);
    widgets_.root = root;

    create_top_bar(root);
    create_columns(root);
    create_bottom_bar(root);
}

void SettingsScreen::destroy() {
    if (widgets_.root) {
        lv_obj_delete(widgets_.root);
    }
    widgets_ = Widgets{};
}

void SettingsScreen::create_top_bar(lv_obj_t* parent) {
    lv_obj_t* bar = create_container(parent);
    lv_obj_set_size(bar, LV_PCT(100), UI_PX(kTopBarHeightPx));
    set_flex(bar, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_left(bar, UI_PX(kTitlePadLeftPx), 0);
    lv_obj_set_style_pad_right(bar, UI_PX(kStatusIconSpacePx), 0);
    add_separator(bar, LV_BORDER_SIDE_BOTTOM);

    lv_obj_t* title = lv_label_create(bar);
    lv_obj_set_style_text_font(title, kTitleFont, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(THEME_COLOR_TEXT_PRIMARY), 0);
    lv_label_set_text(title, "Settings");

    if (time_only_) {
        // One hint for every greyed control (the columns have no room for more).
        lv_obj_t* hint = create_text(bar, "Needs a load cell", THEME_COLOR_WARNING);
        lv_obj_set_style_pad_left(hint, UI_PX(kHintPadLeftPx), 0);
    }

    lv_obj_t* spacer = create_container(bar);
    lv_obj_set_size(spacer, 0, LV_PCT(100));
    lv_obj_set_flex_grow(spacer, 1);
    lv_obj_set_clickable(spacer, false);

    lv_obj_t* done = create_page_button(bar, "Done", THEME_COLOR_PRIMARY, kDoneFont);
    lv_obj_set_size(done, UI_PX(kDoneButtonWidthPx), UI_PX(kTouchSizePx));
    lv_obj_set_style_border_color(done, lv_color_hex(THEME_COLOR_PRIMARY), 0);
    register_handler(done, handlers_.on_done_clicked, LV_EVENT_CLICKED);
}

void SettingsScreen::create_columns(lv_obj_t* parent) {
    lv_obj_t* columns = create_container(parent);
    lv_obj_set_width(columns, LV_PCT(100));
    lv_obj_set_flex_grow(columns, 1);
    set_flex(columns, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START);

    create_grind_column(columns);
    create_purge_column(columns);
    create_display_column(columns);
    create_bluetooth_column(columns);
}

void SettingsScreen::create_grind_column(lv_obj_t* columns) {
    lv_obj_t* column = create_column(columns, UI_PX(kGrindColumnWidthPx), true);

    create_header(column, "GRIND");
    create_toggle_row(column, "Load cell", &widgets_.load_cell_switch);
    mark_needs_load_cell(
        create_choice_row(column, "Mode", kModeOptions, std::size(kModeOptions), &widgets_.grind_mode_control));
    mark_needs_load_cell(create_toggle_row(column, "Swipe", &widgets_.swipe_switch));

    create_header(column, "AUTOMATION");
    mark_needs_load_cell(create_toggle_row(column, "Start on cup", &widgets_.auto_start_switch));
    mark_needs_load_cell(create_toggle_row(column, "Return on removal", &widgets_.auto_return_switch));

    register_handler(widgets_.load_cell_switch, handlers_.on_load_cell_changed, LV_EVENT_VALUE_CHANGED);
    register_handler(widgets_.grind_mode_control, handlers_.on_grind_mode_changed, LV_EVENT_VALUE_CHANGED);
    register_handler(widgets_.swipe_switch, handlers_.on_swipe_changed, LV_EVENT_VALUE_CHANGED);
    register_handler(widgets_.auto_start_switch, handlers_.on_auto_start_changed, LV_EVENT_VALUE_CHANGED);
    register_handler(widgets_.auto_return_switch, handlers_.on_auto_return_changed, LV_EVENT_VALUE_CHANGED);
}

void SettingsScreen::create_purge_column(lv_obj_t* columns) {
    lv_obj_t* column = create_column(columns, UI_PX(kPurgeColumnWidthPx), true);

    create_header(column, "PURGE");
    mark_needs_load_cell(
        create_choice_row(column, "Grounds", kPurgeOptions, std::size(kPurgeOptions), &widgets_.purge_mode_control));
    mark_needs_load_cell(create_slider_row(column, "Amount", SettingsActions::kPurgeSliderMin,
                                           SettingsActions::kPurgeSliderMax, &widgets_.purge_amount_slider,
                                           &widgets_.purge_amount_value));
    mark_needs_load_cell(create_slider_row(column, "Fresh for", 0, SettingsActions::kFreshnessStepCount - 1,
                                           &widgets_.freshness_slider, &widgets_.freshness_value));

    register_handler(widgets_.purge_mode_control, handlers_.on_purge_mode_changed, LV_EVENT_VALUE_CHANGED);
    register_slider_handler(widgets_.purge_amount_slider, handlers_.on_purge_amount_changed);
    register_slider_handler(widgets_.freshness_slider, handlers_.on_freshness_changed);
}

void SettingsScreen::create_display_column(lv_obj_t* columns) {
    lv_obj_t* column = create_column(columns, UI_PX(kDisplayColumnWidthPx), true);

    create_header(column, "DISPLAY");
    create_slider_row(column, "Brightness", HW_DISPLAY_MINIMAL_BRIGHTNESS_PERCENT, kBrightnessMaxPercent,
                      &widgets_.brightness_slider, &widgets_.brightness_value);
    create_slider_row(column, "Dimmed", HW_DISPLAY_MINIMAL_BRIGHTNESS_PERCENT, kBrightnessMaxPercent,
                      &widgets_.dimmed_slider, &widgets_.dimmed_value);
    register_slider_handler(widgets_.brightness_slider, handlers_.on_brightness_changed);
    register_slider_handler(widgets_.dimmed_slider, handlers_.on_dimmed_changed);

#if HW_DISPLAY_SUPPORTS_ORIENTATION
    create_header(column, "ORIENTATION");
    widgets_.orientation_control = create_segmented(column, kOrientationOptions, std::size(kOrientationOptions));
    register_handler(widgets_.orientation_control, handlers_.on_orientation_changed, LV_EVENT_VALUE_CHANGED);
#endif
}

void SettingsScreen::create_bluetooth_column(lv_obj_t* columns) {
    lv_obj_t* column = create_column(columns, 0, false);

    create_header(column, "BLUETOOTH");
    create_toggle_row(column, "On", &widgets_.ble_switch);
    create_toggle_row(column, "At startup", &widgets_.ble_startup_switch);

    widgets_.ble_status = create_text(column, "", THEME_COLOR_SECONDARY);
    lv_obj_set_width(widgets_.ble_status, LV_PCT(100));
    lv_label_set_long_mode(widgets_.ble_status, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_pad_top(widgets_.ble_status, UI_PX(kBleStatusPadTopPx), 0);

    register_handler(widgets_.ble_switch, handlers_.on_ble_changed, LV_EVENT_VALUE_CHANGED);
    register_handler(widgets_.ble_startup_switch, handlers_.on_ble_startup_changed, LV_EVENT_VALUE_CHANGED);
}

void SettingsScreen::create_bottom_bar(lv_obj_t* parent) {
    lv_obj_t* bar = create_container(parent);
    lv_obj_set_size(bar, LV_PCT(100), UI_PX(kBottomBarHeightPx));
    set_flex(bar, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_all(bar, UI_PX(kBarPadPx), 0);
    lv_obj_set_style_pad_column(bar, UI_PX(kBarGapPx), 0);
    add_separator(bar, LV_BORDER_SIDE_TOP);

    for (const BarButton& entry : kBarButtons) {
        lv_obj_t* button = create_page_button(bar, entry.text, entry.is_profiles ? kProfilesButtonColor : kButtonColor,
                                               kTextFont);
        lv_obj_set_height(button, LV_PCT(100));
        lv_obj_set_flex_grow(button, entry.is_profiles ? kProfilesButtonGrow : kBarButtonGrow);
        register_handler(button, handlers_.*entry.handler, LV_EVENT_CLICKED);
        if (entry.needs_load_cell) {
            mark_needs_load_cell(button);
        }
    }
}

void SettingsScreen::mark_needs_load_cell(lv_obj_t* object) {
    if (time_only_) {
        style_as_unavailable(object);  // as the menu greys it
    }
}

void SettingsScreen::register_handler(lv_obj_t* object, lv_event_cb_t callback, lv_event_code_t code) {
    if (object && callback) {
        lv_obj_add_event_cb(object, callback, code, handlers_.user_data);
    }
}

void SettingsScreen::register_slider_handler(lv_obj_t* slider, lv_event_cb_t callback) {
    register_handler(slider, callback, LV_EVENT_VALUE_CHANGED);
    register_handler(slider, callback, LV_EVENT_RELEASED);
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
