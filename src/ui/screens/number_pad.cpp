#include "number_pad.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include <cstring>
#include "../../system/heap_log.h"
#include "landscape_page.h"
#include "profiles_screen_styles.h"

namespace page = landscape_page;
using landscape_page::create_container;
using landscape_page::create_label;
using landscape_page::create_page_button;
using landscape_page::rgb;
using landscape_page::set_label_text_if_changed;

namespace {
constexpr lv_state_t kErrorState = LV_STATE_USER_1;      // outside the limits: red frame
constexpr lv_state_t kUntouchedState = LV_STATE_USER_2;  // the old number, still to be replaced: grey

// Part | state as a plain selector (or-ing the two enum types is deprecated in C++20).
constexpr lv_style_selector_t kKeyPressed = static_cast<lv_style_selector_t>(LV_PART_ITEMS) | LV_STATE_PRESSED;

const char* const kKeyMap[] = {"1", "2", "3", "\n", "4", "5", "6", "\n", "7", "8", "9", "\n",
                               ".", "0", LV_SYMBOL_BACKSPACE, ""};
constexpr uint32_t kPointKey = 9;  // index of "." among the keys

constexpr int32_t kBodyPadPx = 14;
constexpr int32_t kColumnWidthPx = 300;
constexpr int32_t kColumnGapPx = 12;
constexpr int32_t kFieldHeightPx = 84;
constexpr int32_t kFieldBorderPx = 2;
constexpr int32_t kFieldLineHeightPx = 61;  // Montserrat 56
constexpr int32_t kFieldPadVerPx = (kFieldHeightPx - 2 * kFieldBorderPx - kFieldLineHeightPx) / 2;
constexpr int32_t kFieldRadiusPx = 12;
constexpr int32_t kKeyGapPx = 8;
constexpr uint32_t kNoteColor = 0x888888;

LANDSCAPE_STYLE(kBody, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_FLEX_GROW(1),
                LANDSCAPE_PAD(kBodyPadPx, kBodyPadPx, kBodyPadPx, kBodyPadPx),
                LV_STYLE_CONST_PAD_COLUMN(UI_PX(kBodyPadPx)), LANDSCAPE_FLEX_ROW(LV_FLEX_ALIGN_START));
LANDSCAPE_STYLE(kColumn, LV_STYLE_CONST_WIDTH(UI_PX(kColumnWidthPx)), LV_STYLE_CONST_HEIGHT(LV_PCT(100)),
                LV_STYLE_CONST_PAD_ROW(UI_PX(kColumnGapPx)),
                LANDSCAPE_FLEX(LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER));
LANDSCAPE_STYLE(kSubject, LV_STYLE_CONST_TEXT_FONT(UI_FONT(24)), LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_SECONDARY)));
LANDSCAPE_STYLE(kGreyText, LV_STYLE_CONST_TEXT_COLOR(rgb(kNoteColor)));

LANDSCAPE_STYLE(kField, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kFieldHeightPx)),
                LV_STYLE_CONST_RADIUS(UI_PX(kFieldRadiusPx)), LV_STYLE_CONST_BG_OPA(LV_OPA_TRANSP),
                LANDSCAPE_BORDER(LV_BORDER_SIDE_FULL, kFieldBorderPx, THEME_COLOR_ACCENT),
                LANDSCAPE_PAD(kFieldPadVerPx, kFieldPadVerPx, 0, 0), LV_STYLE_CONST_SHADOW_WIDTH(0),
                LV_STYLE_CONST_TEXT_FONT(UI_FONT(56)), LV_STYLE_CONST_TEXT_ALIGN(LV_TEXT_ALIGN_CENTER),
                LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_TEXT_PRIMARY)));

LANDSCAPE_STYLE(kKeys, LV_STYLE_CONST_FLEX_GROW(1), LV_STYLE_CONST_HEIGHT(LV_PCT(100)),
                LV_STYLE_CONST_PAD_ROW(UI_PX(kKeyGapPx)), LV_STYLE_CONST_PAD_COLUMN(UI_PX(kKeyGapPx)));
LANDSCAPE_STYLE(kKeyFont, LV_STYLE_CONST_TEXT_FONT(UI_FONT(32)));
}  // namespace

void NumberPad::open(lv_obj_t* page_root, const char* title, const char* subject, const char* limits_text, float value,
                     const NumberEntry::Limits& limits) {
    if (!page_root || is_open()) {
        return;
    }
    // Outside the page's layout and drawn over it, like the name keyboard.
    root_ = create_container(page_root, profiles_style::kKeyboardPage);
    lv_obj_set_floating(root_, true);

    lv_obj_t* bar = create_container(root_, page::kTopBar);
    cancel_button_ = create_page_button(bar, LV_SYMBOL_LEFT " Cancel", page::kBackButton);
    create_label(bar, title, &page::kTitle);
    create_container(bar, page::kSpacer);  // pushes OK to the right, left of the status icons
    ok_button_ = create_page_button(bar, LV_SYMBOL_OK " OK", profiles_style::kPrimaryButton);

    lv_obj_t* body = create_container(root_, kBody);
    lv_obj_t* column = create_container(body, kColumn);
    set_label_text_if_changed(create_label(column, "", &kSubject), subject);

    // Takes no touch: it never gets focus, the keys type at the end.
    field_ = lv_textarea_create(column);
    lv_obj_add_style(field_, &kField, 0);
    lv_obj_add_style(field_, &kGreyText, kUntouchedState);
    lv_obj_add_style(field_, &profiles_style::kNameFieldError, kErrorState);
    lv_obj_add_style(field_, &profiles_style::kNameCursor, LV_PART_CURSOR);
    lv_obj_set_clickable(field_, false);
    lv_obj_set_scrollable(field_, false);

    set_label_text_if_changed(create_label(column, "", &kGreyText), limits_text);

    keys_ = lv_buttonmatrix_create(body);
    lv_obj_add_style(keys_, &page::kPlain, 0);
    lv_obj_add_style(keys_, &kKeys, 0);
    lv_obj_add_style(keys_, &profiles_style::kKey, LV_PART_ITEMS);
    lv_obj_add_style(keys_, &kKeyFont, LV_PART_ITEMS);
    lv_obj_add_style(keys_, &profiles_style::kKeyActive, kKeyPressed);
    lv_buttonmatrix_set_map(keys_, kKeyMap);
    lv_buttonmatrix_set_button_ctrl_all(keys_, LV_BUTTONMATRIX_CTRL_NO_REPEAT);  // a long touch types one digit
    if (!limits.decimals) {
        lv_buttonmatrix_set_button_ctrl(keys_, kPointKey, LV_BUTTONMATRIX_CTRL_HIDDEN);
    }
    lv_obj_set_event_bubble(keys_, true);

    entry_.begin(value, limits);
    show_entry();
    page::drop_double_tap();
    log_internal_heap("number pad opened");
}

void NumberPad::close() {
    if (!is_open()) {
        return;
    }
    // Deleted on the next LVGL cycle: the event that closes the pad runs on one of
    // its objects. LVGL drops the request if the page is deleted first.
    lv_obj_set_hidden(root_, true);
    lv_obj_delete_async(root_);
    page::drop_double_tap();
    root_ = nullptr;
    cancel_button_ = nullptr;
    ok_button_ = nullptr;
    field_ = nullptr;
    keys_ = nullptr;
}

NumberPad::Result NumberPad::handle_event(lv_event_t* e) {
    const lv_event_code_t code = lv_event_get_code(e);
    const lv_obj_t* target = lv_event_get_target_obj(e);
    if (code == LV_EVENT_VALUE_CHANGED && target == keys_) {
        type_selected_key();
    } else if (code == LV_EVENT_CLICKED && target == cancel_button_) {
        close();
        return Result::CANCEL;
    } else if (code == LV_EVENT_CLICKED && target == ok_button_) {
        if (entry_.value(&value_)) {
            close();
            return Result::OK;
        }
        lv_obj_set_state(field_, kErrorState, true);
    }
    return Result::NONE;
}

void NumberPad::type_selected_key() {
    const uint32_t button = lv_buttonmatrix_get_selected_button(keys_);
    const char* key = button == LV_BUTTONMATRIX_BUTTON_NONE ? nullptr : lv_buttonmatrix_get_button_text(keys_, button);
    if (!key) {
        return;
    }
    if (std::strcmp(key, LV_SYMBOL_BACKSPACE) == 0) {
        entry_.erase();
    } else {
        entry_.type(key[0]);
    }
    lv_obj_set_state(field_, kErrorState, false);
    show_entry();
}

void NumberPad::show_entry() {
    lv_obj_set_state(field_, kUntouchedState, entry_.untouched());
    lv_textarea_set_text(field_, entry_.text());
    lv_textarea_set_cursor_pos(field_, LV_TEXTAREA_CURSOR_LAST);
}

#endif  // HW_DISPLAY_NATIVE_LAYOUT
