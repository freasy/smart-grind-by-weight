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
static_assert(kCaptionLineHeightPx + kStepperValueGapPx + kValueLineHeightPx <= kStepperHeightPx,
              "the value fits its box");

constexpr uint32_t kButtonColor = 0x262626;
constexpr uint32_t kButtonBorderColor = 0x444444;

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

void forward_input(lv_event_t* e, lv_event_cb_t on_input) {
    if (on_input && is_input_event(lv_event_get_code(e))) {
        on_input(e);  // its user data is the root registration's
    }
}

}  // namespace landscape_page

#endif  // HW_DISPLAY_NATIVE_LAYOUT
