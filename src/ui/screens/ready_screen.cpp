#include "ready_screen.h"
#include <Arduino.h>
#include "../../config/constants.h"
#include "../../controllers/grind_mode_traits.h"
#include "../ui_helpers.h"
#include "../ui_metrics.h"

namespace {
constexpr int32_t kPageDotSizePx = 8;
constexpr int32_t kPageDotGapPx = 8;
constexpr int32_t kPageDotBottomMarginPx = 4;
}  // namespace

void ReadyScreen::create() {
    profile_count = 0;
    active_tab = 0;
    long_press_handler = nullptr;
    menu_tab = nullptr;
    page_dot_row = nullptr;
    for (int i = 0; i < USER_PROFILE_MAX_COUNT; ++i) {
        name_labels[i] = nullptr;
        value_labels[i] = nullptr;
    }
    for (int i = 0; i < USER_PROFILE_MAX_COUNT + 1; ++i) {
        page_dots[i] = nullptr;
    }

    screen = lv_obj_create(lv_scr_act());
    lv_obj_set_size(screen, LV_PCT(100), LV_PCT(80));
    lv_obj_align(screen, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(screen, 0, 0);
    lv_obj_set_style_pad_all(screen, 0, 0);
    lv_obj_add_flag(screen, LV_OBJ_FLAG_GESTURE_BUBBLE);

    // Create tabview
    tabview = lv_tabview_create(screen);
    lv_obj_set_size(tabview, LV_PCT(100), LV_PCT(100));
    lv_obj_align(tabview, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(tabview, LV_OBJ_FLAG_SCROLL_CHAIN_VER);
    lv_obj_add_flag(tabview, LV_OBJ_FLAG_GESTURE_BUBBLE);
#if HW_DISPLAY_SLOW_FULL_REDRAW
    // Pages change in one step on a horizontal swipe (ReadyUIController::step_tab)
    // instead of scrolling with the finger.
    lv_obj_remove_flag(lv_tabview_get_content(tabview), LV_OBJ_FLAG_SCROLLABLE);
#endif

    // Hide tab buttons for swipe-only interface
    lv_obj_t* tab_btns = lv_tabview_get_tab_bar(tabview);
    lv_obj_add_flag(tab_btns, LV_OBJ_FLAG_HIDDEN);

    // Transparent background
    lv_obj_set_style_bg_opa(tabview, LV_OPA_TRANSP, 0);

    // Page indicator overlays the bottom of the tab area and never takes touches,
    // so swipes still reach the tabview underneath.
    page_dot_row = lv_obj_create(screen);
    lv_obj_set_size(page_dot_row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_align(page_dot_row, LV_ALIGN_BOTTOM_MID, 0, -UI_PX(kPageDotBottomMarginPx));
    lv_obj_set_style_bg_opa(page_dot_row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(page_dot_row, 0, 0);
    lv_obj_set_style_pad_all(page_dot_row, 0, 0);
    lv_obj_set_style_pad_gap(page_dot_row, UI_PX(kPageDotGapPx), 0);
    lv_obj_set_layout(page_dot_row, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(page_dot_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(page_dot_row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(page_dot_row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(page_dot_row, LV_OBJ_FLAG_SCROLLABLE);

    // Profile tabs are added by rebuild_profiles() once the profile list is known.
    rebuild_profiles(nullptr, 0);

    visible = false;
}

void ReadyScreen::rebuild_profiles(const char* const names[], int count) {
    if (count < 0) count = 0;
    if (count > USER_PROFILE_MAX_COUNT) count = USER_PROFILE_MAX_COUNT;

    // Tab count is derived from the children of the tab bar and the content
    // container, so clearing both and re-adding keeps the tabview (and the
    // events registered on it) intact.
    lv_obj_clean(lv_tabview_get_tab_bar(tabview));
    lv_obj_clean(lv_tabview_get_content(tabview));
    for (int i = 0; i < USER_PROFILE_MAX_COUNT; ++i) {
        name_labels[i] = nullptr;
        value_labels[i] = nullptr;
    }

    profile_count = count;
    for (int i = 0; i < count; ++i) {
        const char* name = (names && names[i]) ? names[i] : "";
        lv_obj_t* tab = lv_tabview_add_tab(tabview, name);
        create_profile_page(tab, i, name);
    }

    menu_tab = lv_tabview_add_tab(tabview, "MENU");
    create_menu_page(menu_tab);

    attach_long_press_handler();
    rebuild_page_dots();

    if (active_tab > profile_count) {
        active_tab = profile_count;
    }
    set_active_tab(active_tab);
}

void ReadyScreen::create_profile_page(lv_obj_t* parent, int profile_index, const char* profile_name) {
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);  // horizontal swipes belong to the tabview
    lv_obj_set_layout(parent, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(parent, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_gap(parent, 0, 0);

    (void)create_profile_label(parent, &name_labels[profile_index], &value_labels[profile_index]);
    lv_label_set_text(name_labels[profile_index], profile_name);
    lv_obj_add_flag(name_labels[profile_index], LV_OBJ_FLAG_CLICKABLE);

    lv_label_set_text(value_labels[profile_index], "");
    lv_obj_add_flag(value_labels[profile_index], LV_OBJ_FLAG_CLICKABLE);
}

void ReadyScreen::create_menu_page(lv_obj_t* parent) {
    lv_obj_set_layout(parent, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(parent, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_gap(parent, UI_PX(20), 0);

    // Info label
    lv_obj_t* info_label = lv_label_create(parent);
    lv_label_set_text(info_label, "MAIN\nMENU");
    lv_obj_set_style_text_font(info_label, UI_FONT(32), 0);
    lv_obj_set_style_text_color(info_label, lv_color_hex(THEME_COLOR_TEXT_PRIMARY), 0);
    lv_obj_set_style_text_align(info_label, LV_TEXT_ALIGN_CENTER, 0);
}

void ReadyScreen::rebuild_page_dots() {
    lv_obj_clean(page_dot_row);
    for (int i = 0; i < USER_PROFILE_MAX_COUNT + 1; ++i) {
        page_dots[i] = nullptr;
    }

    const int dot_count = profile_count + 1;  // profiles + MENU
    for (int i = 0; i < dot_count; ++i) {
        lv_obj_t* dot = lv_obj_create(page_dot_row);
        lv_obj_set_size(dot, UI_PX(kPageDotSizePx), UI_PX(kPageDotSizePx));
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_border_width(dot, 0, 0);
        lv_obj_set_style_pad_all(dot, 0, 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_clear_flag(dot, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_flag(dot, LV_OBJ_FLAG_SCROLLABLE);
        page_dots[i] = dot;
    }
    update_page_indicator(active_tab);
}

void ReadyScreen::update_page_indicator(int tab) {
    const int dot_count = profile_count + 1;
    for (int i = 0; i < dot_count; ++i) {
        if (!page_dots[i]) continue;
        const uint32_t color = (i == tab) ? THEME_COLOR_TEXT_PRIMARY : THEME_COLOR_NEUTRAL;
        lv_obj_set_style_bg_color(page_dots[i], lv_color_hex(color), 0);
    }
}

void ReadyScreen::show() {
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_HIDDEN);
    visible = true;
}

void ReadyScreen::hide() {
    lv_obj_add_flag(screen, LV_OBJ_FLAG_HIDDEN);
    visible = false;
}

void ReadyScreen::update_profile_values(const float values[], int count, GrindMode mode) {
    for (int i = 0; i < count && i < profile_count; i++) {
        if (value_labels[i]) {
            char text[24];
            format_ready_value(text, sizeof(text), mode, values[i]);
            lv_label_set_text(value_labels[i], text);
        }
    }
}

void ReadyScreen::set_active_tab(int tab) {
    if (tab >= 0 && tab <= profile_count) {
        active_tab = tab;
        lv_tabview_set_active(tabview, tab, LV_ANIM_OFF);
        update_page_indicator(tab);
    }
}

void ReadyScreen::set_profile_long_press_handler(lv_event_cb_t handler) {
    long_press_handler = handler;
    attach_long_press_handler();
}

void ReadyScreen::attach_long_press_handler() {
    if (!long_press_handler) {
        return;
    }
    for (int i = 0; i < profile_count; i++) {
        if (value_labels[i]) {
            lv_obj_add_event_cb(value_labels[i], long_press_handler, LV_EVENT_LONG_PRESSED, NULL);
        }
    }
}
