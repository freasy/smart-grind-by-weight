#include "landscape_page.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include <cstring>

namespace landscape_page {
namespace {
constexpr int32_t kTitlePadLeftPx = 16;
constexpr int32_t kHintPadLeftPx = 20;
constexpr int32_t kButtonRadiusPx = 10;
constexpr int32_t kButtonBorderPx = 1;

constexpr int32_t kBackButtonPadHorPx = 8;
constexpr int32_t kBackButtonGapPx = 10;  // to the title

// Stepper: caption (Montserrat 16) above the value (Montserrat 56)
constexpr int32_t kStepperValueGapPx = 2;
constexpr int32_t kCaptionLineHeightPx = 18;
constexpr int32_t kValueLineHeightPx = 61;
constexpr int32_t kCaptionLetterSpacePx = 1;
static_assert(kStepButtonSizePx <= kStepperHeightPx, "the - and + buttons fit their box");
static_assert(kCaptionLineHeightPx + kStepperValueGapPx + kValueLineHeightPx + 2 * kButtonBorderPx <= kStepperHeightPx,
              "the value fits its box");

constexpr uint32_t kButtonColor = 0x262626;
constexpr uint32_t kButtonBorderColor = 0x444444;
constexpr uint32_t kTapValueBorderColor = 0x555555;
constexpr int32_t kTapValuePadHorPx = 18;

// After a pad or keyboard opened or closed, a second quick tap would hit what now lies
// under the finger (its OK covers "+ Add").
constexpr uint32_t kDoubleTapMs = 400;
constexpr int32_t kDoubleTapPx = 40;
uint32_t overlay_changed_ms = 0;
bool overlay_changed = false;  // less than kDoubleTapMs ago
lv_point_t overlay_tap{0, 0};  // the tap that changed it
bool overlay_tap_known = false;
bool drop_press = false;  // the current press is the second half of a double tap

// The input codes forward_input() passes on.
constexpr lv_event_code_t kInputEvents[] = {LV_EVENT_CLICKED,  LV_EVENT_SHORT_CLICKED, LV_EVENT_LONG_PRESSED,
                                            LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST,    LV_EVENT_VALUE_CHANGED};
}  // namespace

// ---- Generic styles ----------------------------------------------------------

// The theme draws every lv_obj as a card (white, border, radius, padding, gaps).
// The radius matters for separators: a rounded box bends their ends.
LANDSCAPE_STYLE(kPlain, LV_STYLE_CONST_RADIUS(0), LV_STYLE_CONST_BG_OPA(LV_OPA_TRANSP), LV_STYLE_CONST_BORDER_WIDTH(0),
                LANDSCAPE_PAD(0, 0, 0, 0), LV_STYLE_CONST_PAD_ROW(0), LV_STYLE_CONST_PAD_COLUMN(0),
                LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_TEXT_PRIMARY)));

LANDSCAPE_STYLE(kRoot, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(LV_PCT(100)),
                LANDSCAPE_FLEX_COLUMN(LV_FLEX_ALIGN_START),
                LV_STYLE_CONST_TEXT_FONT(UI_FONT(16)));  // the smallest size; text stays >= 15 px

LANDSCAPE_STYLE(kTopBar, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kTopBarHeightPx)),
                LANDSCAPE_FLEX_ROW(LV_FLEX_ALIGN_START), LV_STYLE_CONST_PAD_LEFT(UI_PX(kTitlePadLeftPx)),
                LV_STYLE_CONST_PAD_RIGHT(UI_PX(kStatusIconSpacePx)), LANDSCAPE_SEPARATOR(LV_BORDER_SIDE_BOTTOM));

LANDSCAPE_STYLE(kSpacer, LV_STYLE_CONST_WIDTH(0), LV_STYLE_CONST_HEIGHT(LV_PCT(100)), LV_STYLE_CONST_FLEX_GROW(1));

// Flat, dark, thin border (the theme's shadow costs drawing time); the label sits in the centre.
LANDSCAPE_STYLE(kPageButton, LV_STYLE_CONST_RADIUS(UI_PX(kButtonRadiusPx)), LV_STYLE_CONST_BG_COLOR(rgb(kButtonColor)),
                LV_STYLE_CONST_BORDER_WIDTH(UI_PX(kButtonBorderPx)),
                LV_STYLE_CONST_BORDER_COLOR(rgb(kButtonBorderColor)), LV_STYLE_CONST_SHADOW_WIDTH(0),
                LANDSCAPE_PAD(0, 0, 0, 0), LV_STYLE_CONST_TEXT_FONT(UI_FONT(16)),
                LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_TEXT_PRIMARY)),
                LV_STYLE_CONST_TEXT_ALIGN(LV_TEXT_ALIGN_CENTER),
                LANDSCAPE_FLEX(LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER));

LANDSCAPE_STYLE(kBackButton, LV_STYLE_CONST_WIDTH(LV_SIZE_CONTENT), LV_STYLE_CONST_HEIGHT(UI_PX(kTouchSizePx)),
                LV_STYLE_CONST_BG_OPA(LV_OPA_TRANSP), LV_STYLE_CONST_BORDER_WIDTH(0),
                LV_STYLE_CONST_PAD_LEFT(UI_PX(kBackButtonPadHorPx)),
                LV_STYLE_CONST_PAD_RIGHT(UI_PX(kBackButtonPadHorPx)),
                LV_STYLE_CONST_MARGIN_RIGHT(UI_PX(kBackButtonGapPx)),
                LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_SECONDARY)));

LANDSCAPE_STYLE(kTitle, LV_STYLE_CONST_TEXT_FONT(UI_FONT(28)));
LANDSCAPE_STYLE(kHint, LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_WARNING)),
                LV_STYLE_CONST_PAD_LEFT(UI_PX(kHintPadLeftPx)));

// The opacity of style_as_unavailable() (ui_helpers), as a shared style.
LANDSCAPE_STYLE(kUnavailable, LV_STYLE_CONST_OPA(LV_OPA_50));

// ---- Stepper -----------------------------------------------------------------

LANDSCAPE_STYLE(kStepper, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kStepperHeightPx)),
                LANDSCAPE_FLEX_ROW(LV_FLEX_ALIGN_SPACE_BETWEEN),
                LANDSCAPE_PAD(0, 0, kStepperPadHorPx, kStepperPadHorPx), LANDSCAPE_CARD);

LANDSCAPE_STYLE(kStepperValue, LV_STYLE_CONST_FLEX_GROW(1), LV_STYLE_CONST_HEIGHT(LV_SIZE_CONTENT),
                LANDSCAPE_FLEX_COLUMN(LV_FLEX_ALIGN_CENTER), LV_STYLE_CONST_PAD_ROW(UI_PX(kStepperValueGapPx)));

LANDSCAPE_STYLE(kStepButton, LV_STYLE_CONST_WIDTH(UI_PX(kStepButtonSizePx)),
                LV_STYLE_CONST_HEIGHT(UI_PX(kStepButtonSizePx)), LV_STYLE_CONST_RADIUS(UI_PX(kCardRadiusPx)),
                LV_STYLE_CONST_BG_COLOR(rgb(THEME_COLOR_PRIMARY)),
                LV_STYLE_CONST_BORDER_COLOR(rgb(THEME_COLOR_PRIMARY)), LV_STYLE_CONST_TEXT_FONT(UI_FONT(32)));

LANDSCAPE_STYLE(kValueCaption, LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_SECONDARY)),
                LV_STYLE_CONST_TEXT_LETTER_SPACE(UI_PX(kCaptionLetterSpacePx)));
// The large-value font of the other screens (EDIT, dashboard, calibration):
// already in flash, where Montserrat 48 would add ~100 KB for this label alone.
LANDSCAPE_STYLE(kValue, LV_STYLE_CONST_TEXT_FONT(UI_FONT(56)));
LANDSCAPE_STYLE(kTapValue, LANDSCAPE_BORDER(LV_BORDER_SIDE_FULL, kButtonBorderPx, kTapValueBorderColor),
                LV_STYLE_CONST_RADIUS(UI_PX(kButtonRadiusPx)), LV_STYLE_CONST_PAD_LEFT(UI_PX(kTapValuePadHorPx)),
                LV_STYLE_CONST_PAD_RIGHT(UI_PX(kTapValuePadHorPx)));

// ---- Widgets -----------------------------------------------------------------

lv_obj_t* create_root(lv_event_cb_t on_event, void* page, void* user_data) {
    lv_obj_t* root = lv_obj_create(lv_screen_active());
    lv_obj_add_style(root, &kPlain, 0);
    lv_obj_add_style(root, &kRoot, 0);
    lv_obj_set_scrollable(root, false);
    lv_obj_move_to_index(root, 0);
    // One LVGL event registration for the whole page: each one costs a few
    // small blocks of internal RAM, so the controls do not get their own.
    lv_obj_set_user_data(root, page);
    lv_obj_add_event_cb(root, on_event, LV_EVENT_ALL, user_data);
    return root;
}

lv_obj_t* create_container(lv_obj_t* parent, const lv_style_t& look) {
    lv_obj_t* obj = lv_obj_create(parent);
    lv_obj_add_style(obj, &kPlain, 0);
    lv_obj_add_style(obj, &look, 0);
    lv_obj_set_scrollable(obj, false);
    lv_obj_set_event_bubble(obj, true);
    return obj;
}

lv_obj_t* create_label(lv_obj_t* parent, const char* text, const lv_style_t* look) {
    lv_obj_t* label = lv_label_create(parent);
    lv_label_set_text_static(label, text);
    if (look) {
        lv_obj_add_style(label, look, 0);
    }
    return label;
}

lv_obj_t* create_page_button(lv_obj_t* parent, const char* text, const lv_style_t& role) {
    lv_obj_t* button = lv_button_create(parent);
    lv_obj_add_style(button, &kPageButton, 0);
    lv_obj_add_style(button, &role, 0);
    lv_obj_set_event_bubble(button, true);
    create_label(button, text);
    return button;
}

lv_obj_t* create_stepper(lv_obj_t* parent, const char* caption, lv_obj_t** minus, lv_obj_t** value,
                         lv_obj_t** plus) {
    lv_obj_t* box = create_container(parent, kStepper);
    *minus = create_page_button(box, LV_SYMBOL_MINUS, kStepButton);

    lv_obj_t* value_column = create_container(box, kStepperValue);
    create_label(value_column, caption, &kValueCaption);
    *value = create_label(value_column, "", &kValue);

    *plus = create_page_button(box, LV_SYMBOL_PLUS, kStepButton);
    return box;
}

lv_obj_t* stepper_value_area(lv_obj_t* value) {
    return value ? lv_obj_get_parent(value) : nullptr;
}

void set_back_to_home(lv_obj_t* back_button, bool home) {
    set_static_text_if_changed(lv_obj_get_child(back_button, 0), home ? LV_SYMBOL_LEFT " Home" : LV_SYMBOL_LEFT " Settings");
}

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

void set_static_text_if_changed(lv_obj_t* label, const char* text) {
    if (label && lv_label_get_text(label) != text) {
        lv_label_set_text_static(label, text);
    }
}

// ---- Input -------------------------------------------------------------------

bool is_input_event(lv_event_code_t code) {
    for (lv_event_code_t input : kInputEvents) {
        if (code == input) {
            return true;
        }
    }
    return false;
}

void drop_double_tap() {
    overlay_changed = true;
    overlay_changed_ms = lv_tick_get();
    lv_indev_t* indev = lv_indev_active();
    overlay_tap_known = indev != nullptr;  // the name keyboard closes on the next cycle: no place to compare
    if (indev) {
        lv_indev_get_point(indev, &overlay_tap);
    }
}

// The touch now is the second half of a double tap: soon after the first and in the same place.
static bool is_second_tap() {
    if (!overlay_changed || lv_tick_elaps(overlay_changed_ms) >= kDoubleTapMs) {
        overlay_changed = false;
        return false;
    }
    lv_indev_t* indev = lv_indev_active();
    if (!overlay_tap_known || !indev) {
        return true;
    }
    lv_point_t now;
    lv_indev_get_point(indev, &now);
    return LV_ABS(now.x - overlay_tap.x) <= kDoubleTapPx && LV_ABS(now.y - overlay_tap.y) <= kDoubleTapPx;
}

void forward_input(lv_event_t* e, lv_event_cb_t on_input) {
    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED) {
        drop_press = is_second_tap();
    }
    if (!on_input || !is_input_event(code)) {
        return;
    }
    // A key types on the press, and its VALUE_CHANGED arrives here before that PRESSED.
    const bool drop = code == LV_EVENT_VALUE_CHANGED ? is_second_tap() : drop_press;
    const bool ends_hold = code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST;
    if (drop && !ends_hold) {
        return;
    }
    on_input(e);  // its user data is the root registration's
}

}  // namespace landscape_page

#endif  // HW_DISPLAY_NATIVE_LAYOUT
