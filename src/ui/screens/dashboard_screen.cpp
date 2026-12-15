#include "dashboard_screen.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include <cstdint>
#include <cstdio>
#include "../ui_metrics.h"
#include "landscape_page.h"

using landscape_page::set_label_text_if_changed;  // the live rows are refreshed several times a second

namespace {
constexpr int32_t kSideColumnWidthPx = 250;  // left and right column; the middle takes the rest
constexpr int32_t kColumnPadPx = 10;
constexpr int32_t kStatusIconSpacePx = 40;   // BLE / warning icons sit top right
constexpr int32_t kSwitchHeightPx = 56;
constexpr int32_t kModeButtonWidthPx = 110;
constexpr int32_t kTabButtonWidthPx = 132;
constexpr int32_t kProfileRowHeightPx = 56;
constexpr int32_t kSettingsButtonHeightPx = 70;
constexpr uint32_t kColumnBorderColor = 0x333333;

// The grinder setting under the target.
LANDSCAPE_STYLE(kGrinderSetting, LV_STYLE_CONST_TEXT_FONT(UI_FONT(24)),
                LV_STYLE_CONST_TEXT_COLOR(landscape_page::rgb(THEME_COLOR_SECONDARY)));

const char* kModeOptions[] = {"Weight", "Time"};
const char* kTabOptions[] = {"Profiles", "Graph"};

void make_plain_container(lv_obj_t* obj) {
    lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_radius(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
    lv_obj_set_style_pad_gap(obj, 0, 0);  // the theme's default flex gap would narrow the columns
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
}

// Radio groups size themselves for a full-width page; fit them to their column.
void fit_switch_to_column(lv_obj_t* group) {
    lv_obj_set_width(group, LV_PCT(100));
    lv_obj_set_style_margin_bottom(group, 0, 0);
}

void set_enabled(lv_obj_t* obj, bool enabled) {
    if (enabled) {
        lv_obj_clear_state(obj, LV_STATE_DISABLED);
    } else {
        lv_obj_add_state(obj, LV_STATE_DISABLED);
    }
    lv_obj_set_style_opa(obj, enabled ? LV_OPA_COVER : LV_OPA_40, 0);
}
}  // namespace

void DashboardScreen::create(const Handlers& handlers, bool show_graph) {
    handlers_ = handlers;
    show_graph_ = show_graph;

    screen_ = lv_obj_create(lv_scr_act());
    make_plain_container(screen_);
    lv_obj_set_size(screen_, LV_PCT(100), LV_PCT(100));
    lv_obj_set_layout(screen_, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(screen_, LV_FLEX_FLOW_ROW);

    create_left_column();
    create_middle_column();
    create_right_column();

    hide();
}

lv_obj_t* DashboardScreen::create_column(int32_t width) {
    lv_obj_t* column = lv_obj_create(screen_);
    make_plain_container(column);
    lv_obj_set_height(column, LV_PCT(100));
    if (width > 0) {
        lv_obj_set_width(column, width);
    } else {
        lv_obj_set_flex_grow(column, 1);
    }
    lv_obj_set_style_pad_all(column, UI_PX(kColumnPadPx), 0);
    lv_obj_set_layout(column, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(column, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(column, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    return column;
}

void DashboardScreen::create_left_column() {
    left_column_ = create_column(UI_PX(kSideColumnWidthPx));
    lv_obj_set_style_pad_top(left_column_, UI_PX(24), 0);
    lv_obj_set_style_pad_row(left_column_, UI_PX(16), 0);

    name_label_ = lv_label_create(left_column_);
    lv_obj_set_style_text_font(name_label_, UI_FONT(32), 0);
    style_profile_name_label(name_label_);

    // A long press on the target or the grinder setting opens the Profiles page.
    target_label_ = lv_label_create(left_column_);
    lv_obj_set_width(target_label_, LV_PCT(100));
    lv_obj_set_style_text_align(target_label_, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(target_label_, LV_LABEL_LONG_WRAP);
    lv_obj_add_flag(target_label_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(target_label_, handlers_.on_target_long_pressed, LV_EVENT_LONG_PRESSED,
                        handlers_.user_data);

    grinder_label_ = lv_label_create(left_column_);
    lv_obj_add_style(grinder_label_, &kGrinderSetting, 0);
    lv_obj_set_clickable(grinder_label_, true);
    lv_obj_add_event_cb(grinder_label_, handlers_.on_target_long_pressed, LV_EVENT_LONG_PRESSED,
                        handlers_.user_data);
    show_grinder_setting(0);

    mode_switch_ = create_radio_button_group(left_column_, kModeOptions, 2, LV_FLEX_FLOW_ROW, 0,
                                             UI_PX(kModeButtonWidthPx), UI_PX(kSwitchHeightPx),
                                             handlers_.on_mode_selected, handlers_.user_data);
    fit_switch_to_column(mode_switch_);
    // The grind and pulse buttons (GrindingUIController) cover the bottom of this column.
}

void DashboardScreen::create_middle_column() {
    lv_obj_t* column = create_column(0);
    lv_obj_set_style_pad_row(column, UI_PX(10), 0);
    lv_obj_set_style_border_side(column, static_cast<lv_border_side_t>(LV_BORDER_SIDE_LEFT | LV_BORDER_SIDE_RIGHT), 0);
    lv_obj_set_style_border_width(column, UI_PX(1), 0);
    lv_obj_set_style_border_color(column, lv_color_hex(kColumnBorderColor), 0);

    if (show_graph_) {
        tab_switch_ = create_radio_button_group(column, kTabOptions, 2, LV_FLEX_FLOW_ROW,
                                                static_cast<int>(MiddleTab::PROFILES), UI_PX(kTabButtonWidthPx),
                                                UI_PX(kSwitchHeightPx), handlers_.on_tab_selected, handlers_.user_data);
        fit_switch_to_column(tab_switch_);
    }

    profile_list_ = lv_obj_create(column);
    make_plain_container(profile_list_);
    lv_obj_set_width(profile_list_, LV_PCT(100));
    lv_obj_set_flex_grow(profile_list_, 1);
    lv_obj_set_layout(profile_list_, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(profile_list_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(profile_list_, UI_PX(8), 0);
    lv_obj_add_flag(profile_list_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(profile_list_, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(profile_list_, LV_SCROLLBAR_MODE_AUTO);

    if (show_graph_) {
        // GrindingScreen embeds its chart here (GrindingScreen::embed_chart).
        graph_container_ = lv_obj_create(column);
        make_plain_container(graph_container_);
        lv_obj_set_width(graph_container_, LV_PCT(100));
        lv_obj_set_flex_grow(graph_container_, 1);
    }

    set_middle_tab(MiddleTab::PROFILES);
}

void DashboardScreen::create_right_column() {
    lv_obj_t* column = create_column(UI_PX(kSideColumnWidthPx));
    lv_obj_set_style_pad_top(column, UI_PX(kStatusIconSpacePx + kColumnPadPx), 0);
    lv_obj_set_style_pad_row(column, UI_PX(6), 0);

    for (int row = 0; row < kDataRowCount; ++row) {
        lv_obj_t* container = lv_obj_create(column);
        make_plain_container(container);
        lv_obj_set_size(container, LV_PCT(100), LV_SIZE_CONTENT);
        lv_obj_set_style_pad_ver(container, UI_PX(4), 0);
        lv_obj_set_layout(container, LV_LAYOUT_FLEX);
        lv_obj_set_flex_flow(container, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(container, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);

        lv_obj_t* name = lv_label_create(container);
        lv_obj_set_style_text_font(name, UI_FONT(24), 0);
        lv_obj_set_style_text_color(name, lv_color_hex(THEME_COLOR_SECONDARY), 0);
        lv_label_set_text(name, "");

        // The first row carries the main number (weight), so it is larger.
        lv_obj_t* value = lv_label_create(container);
        lv_obj_set_style_text_font(value, row == 0 ? UI_FONT(36) : UI_FONT(28), 0);
        lv_obj_set_style_text_color(value, lv_color_hex(THEME_COLOR_TEXT_PRIMARY), 0);
        lv_obj_set_style_text_align(value, LV_TEXT_ALIGN_RIGHT, 0);
        lv_label_set_text(value, "");

        data_rows_[row] = container;
        data_names_[row] = name;
        data_values_[row] = value;
    }

    lv_obj_t* spacer = lv_obj_create(column);
    make_plain_container(spacer);
    lv_obj_set_width(spacer, LV_PCT(100));
    lv_obj_set_flex_grow(spacer, 1);
    lv_obj_clear_flag(spacer, LV_OBJ_FLAG_CLICKABLE);

    settings_button_ = create_button(column, LV_SYMBOL_SETTINGS "  Settings", lv_color_hex(THEME_COLOR_NEUTRAL),
                                     LV_PCT(100), UI_PX(kSettingsButtonHeightPx), UI_FONT(24));
    lv_obj_add_event_cb(settings_button_, handlers_.on_settings_clicked, LV_EVENT_CLICKED, handlers_.user_data);
}

void DashboardScreen::show() {
    lv_obj_clear_flag(screen_, LV_OBJ_FLAG_HIDDEN);
    visible_ = true;
}

void DashboardScreen::hide() {
    lv_obj_add_flag(screen_, LV_OBJ_FLAG_HIDDEN);
    visible_ = false;
}

void DashboardScreen::show_profile(const char* name, const char* target_text) {
    lv_obj_set_style_text_color(name_label_, lv_color_hex(THEME_COLOR_SECONDARY), 0);
    set_label_text_if_changed(name_label_, name);
    lv_obj_set_style_text_font(target_label_, UI_FONT(56), 0);
    set_label_text_if_changed(target_label_, target_text);
}

void DashboardScreen::show_grinder_setting(uint8_t setting) {
    lv_obj_set_hidden(grinder_label_, setting == 0);
    if (setting != 0) {
        char text[16];
        std::snprintf(text, sizeof(text), "Grinder %u", setting);
        set_label_text_if_changed(grinder_label_, text);
    }
}

void DashboardScreen::show_error(const char* message) {
    lv_obj_set_style_text_color(name_label_, lv_color_hex(THEME_COLOR_WARNING), 0);
    set_label_text_if_changed(name_label_, "ERROR");
    lv_obj_set_style_text_font(target_label_, UI_FONT(28), 0);
    set_label_text_if_changed(target_label_, message);
}

void DashboardScreen::set_mode(GrindMode mode) {
    radio_button_group_set_selection(mode_switch_, mode == GrindMode::TIME ? 1 : 0);
}

void DashboardScreen::set_idle_controls_enabled(bool enabled) {
    if (mode_switch_available_) {
        for (uint32_t i = 0; i < lv_obj_get_child_count(mode_switch_); ++i) {
            set_enabled(lv_obj_get_child(mode_switch_, i), enabled);
        }
    }
    set_enabled(settings_button_, enabled);
}

void DashboardScreen::set_mode_switch_available(bool available) {
    mode_switch_available_ = available;
    if (!available) {
        set_mode(GrindMode::TIME);
        style_as_unavailable(mode_switch_);  // greyed like the other load-cell features
    }
}

int32_t DashboardScreen::left_column_center_x() const {
    return UI_PX(kSideColumnWidthPx) / 2 - lv_obj_get_width(lv_scr_act()) / 2;
}

void DashboardScreen::set_middle_tab(MiddleTab tab) {
    if (!show_graph_) {
        return;  // the profile list is the whole middle column
    }
    middle_tab_ = tab;
    radio_button_group_set_selection(tab_switch_, static_cast<int>(tab));
    if (tab == MiddleTab::GRAPH) {
        lv_obj_add_flag(profile_list_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(graph_container_, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(graph_container_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(profile_list_, LV_OBJ_FLAG_HIDDEN);
    }
}

void DashboardScreen::rebuild_profile_rows(const char* const names[], const char* const values[], int count) {
    lv_obj_clean(profile_list_);
    for (int i = 0; i < USER_PROFILE_MAX_COUNT; ++i) {
        profile_rows_[i] = nullptr;
        profile_values_[i] = nullptr;
    }

    profile_row_count_ = count < USER_PROFILE_MAX_COUNT ? count : USER_PROFILE_MAX_COUNT;
    for (int i = 0; i < profile_row_count_; ++i) {
        lv_obj_t* row = lv_button_create(profile_list_);
        style_as_button(row, LV_PCT(100), UI_PX(kProfileRowHeightPx), UI_FONT(24));
        lv_obj_set_layout(row, LV_LAYOUT_FLEX);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(row, UI_PX(10), 0);
        lv_obj_set_user_data(row, reinterpret_cast<void*>(static_cast<intptr_t>(i)));
        lv_obj_add_event_cb(row, handlers_.on_profile_clicked, LV_EVENT_CLICKED, handlers_.user_data);

        lv_obj_t* name = lv_label_create(row);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
        lv_obj_set_flex_grow(name, 1);
        lv_label_set_text(name, names[i] ? names[i] : "");

        lv_obj_t* value = lv_label_create(row);
        lv_label_set_text(value, values[i] ? values[i] : "");

        profile_rows_[i] = row;
        profile_values_[i] = value;
    }
}

void DashboardScreen::update_profile_row(int index, const char* value, bool selected) {
    if (index < 0 || index >= profile_row_count_ || !profile_rows_[index]) {
        return;
    }
    set_label_text_if_changed(profile_values_[index], value);
    lv_obj_set_style_bg_color(profile_rows_[index],
                              lv_color_hex(selected ? THEME_COLOR_PRIMARY : THEME_COLOR_NEUTRAL), 0);
}

void DashboardScreen::set_data_row(int row, const char* name, const char* value) {
    if (row < 0 || row >= kDataRowCount) {
        return;
    }
    if (!name) {
        lv_obj_add_flag(data_rows_[row], LV_OBJ_FLAG_HIDDEN);  // no redraw if already hidden
        return;
    }
    lv_obj_clear_flag(data_rows_[row], LV_OBJ_FLAG_HIDDEN);
    set_label_text_if_changed(data_names_[row], name);
    set_label_text_if_changed(data_values_[row], value ? value : "");
}

void DashboardScreen::set_data_value(int row, const char* value) {
    if (row < 0 || row >= kDataRowCount) {
        return;
    }
    set_label_text_if_changed(data_values_[row], value ? value : "");
}

#endif  // HW_DISPLAY_NATIVE_LAYOUT
