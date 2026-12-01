#include "profile_editor_pages.h"
#include <stdio.h>
#include "../ui_helpers.h"

namespace {

constexpr int32_t kRowWidthPx = 260;
constexpr int32_t kRowMarginPx = 10;
constexpr int32_t kListNameWidthPx = 180;  // row content minus chevron; longer names end with "..."
constexpr int32_t kNameFieldHeightPx = 56;
constexpr int32_t kKeyboardHeightPx = 290;
constexpr lv_opa_t kOffHomeScreenRowOpa = LV_OPA_50;  // rows past the board's profile limit

// Characters a profile name may contain (enforced by the text field too).
constexpr char kNameAcceptedChars[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 ";

// Smartphone-style keyboard: number row, QWERTY rows (second row indented by
// half a key), shift + backspace around the last letter row, space + OK.
// Every row adds up to 20 width units.
constexpr lv_buttonmatrix_ctrl_t key_ctrl(uint32_t bits) {
    return static_cast<lv_buttonmatrix_ctrl_t>(bits);
}

constexpr lv_buttonmatrix_ctrl_t KEY_LETTER =
    key_ctrl(LV_BUTTONMATRIX_CTRL_POPOVER | LV_BUTTONMATRIX_CTRL_NO_REPEAT | LV_BUTTONMATRIX_CTRL_WIDTH_2);
constexpr lv_buttonmatrix_ctrl_t KEY_SPACER =
    key_ctrl(LV_BUTTONMATRIX_CTRL_HIDDEN | LV_BUTTONMATRIX_CTRL_DISABLED | LV_BUTTONMATRIX_CTRL_WIDTH_1);
// Letters (popover) and the function keys below act on release, like a phone;
// backspace acts on press and repeats while held.
constexpr lv_buttonmatrix_ctrl_t KEY_FUNCTION = key_ctrl(LV_BUTTONMATRIX_CTRL_NO_REPEAT | LV_BUTTONMATRIX_CTRL_CLICK_TRIG);
constexpr lv_buttonmatrix_ctrl_t KEY_SHIFT_OFF = key_ctrl(KEY_FUNCTION | LV_BUTTONMATRIX_CTRL_WIDTH_3);
constexpr lv_buttonmatrix_ctrl_t KEY_SHIFT_ON = key_ctrl(KEY_SHIFT_OFF | LV_BUTTONMATRIX_CTRL_CHECKED);
constexpr lv_buttonmatrix_ctrl_t KEY_BACKSPACE = key_ctrl(LV_BUTTONMATRIX_CTRL_WIDTH_3);
constexpr lv_buttonmatrix_ctrl_t KEY_SPACE = key_ctrl(KEY_FUNCTION | LV_BUTTONMATRIX_CTRL_WIDTH_14);
constexpr lv_buttonmatrix_ctrl_t KEY_OK = key_ctrl(KEY_FUNCTION | LV_BUTTONMATRIX_CTRL_WIDTH_6);

const char* const kKeyboardMapUpper[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\n",
    " ", "A", "S", "D", "F", "G", "H", "J", "K", "L", " ", "\n",
    LV_SYMBOL_UP, "Z", "X", "C", "V", "B", "N", "M", LV_SYMBOL_BACKSPACE, "\n",
    ProfileEditorPages::kSpaceKeyLabel, LV_SYMBOL_OK, ""};

const char* const kKeyboardMapLower[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "\n",
    " ", "a", "s", "d", "f", "g", "h", "j", "k", "l", " ", "\n",
    LV_SYMBOL_UP, "z", "x", "c", "v", "b", "n", "m", LV_SYMBOL_BACKSPACE, "\n",
    ProfileEditorPages::kSpaceKeyLabel, LV_SYMBOL_OK, ""};

#define KEYBOARD_CTRL_MAP(shift_ctrl)                                                            \
    {                                                                                            \
        KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER,                              \
        KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER,                              \
        KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER,                              \
        KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER,                              \
        KEY_SPACER, KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER,                  \
        KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_SPACER,                              \
        shift_ctrl, KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER,                  \
        KEY_LETTER, KEY_LETTER, KEY_BACKSPACE,                                                   \
        KEY_SPACE, KEY_OK                                                                        \
    }

const lv_buttonmatrix_ctrl_t kKeyboardCtrlUpper[] = KEYBOARD_CTRL_MAP(KEY_SHIFT_ON);
const lv_buttonmatrix_ctrl_t kKeyboardCtrlLower[] = KEYBOARD_CTRL_MAP(KEY_SHIFT_OFF);

// One control entry per key: map entries minus 4 row breaks and the terminator.
constexpr size_t kKeyboardKeyCount = sizeof(kKeyboardMapUpper) / sizeof(kKeyboardMapUpper[0]) - 5;
static_assert(sizeof(kKeyboardMapLower) == sizeof(kKeyboardMapUpper), "Keyboard maps must match");
static_assert(sizeof(kKeyboardCtrlUpper) / sizeof(kKeyboardCtrlUpper[0]) == kKeyboardKeyCount,
              "Keyboard control map must have one entry per key");

void setup_page(lv_obj_t* page) {
    lv_obj_set_layout(page, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(page, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_scroll_dir(page, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(page, LV_SCROLLBAR_MODE_AUTO);
}

lv_obj_t* create_description(lv_obj_t* parent, const char* text) {
    lv_obj_t* label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(THEME_COLOR_TEXT_SECONDARY), 0);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(label, UI_WIDTH(kRowWidthPx));
    lv_obj_set_style_margin_top(label, 6, 0);
    lv_obj_set_style_margin_bottom(label, 12, 0);
    return label;
}

lv_obj_t* create_chevron(lv_obj_t* parent) {
    lv_obj_t* chevron = lv_label_create(parent);
    lv_label_set_text(chevron, LV_SYMBOL_RIGHT);
    lv_obj_set_style_text_color(chevron, lv_color_hex(THEME_COLOR_SECONDARY), 0);
    return chevron;
}

// "Label ....... value >" row that opens an editor.
lv_obj_t* create_value_row(lv_obj_t* parent, const char* text, lv_obj_t** value_label) {
    lv_obj_t* row = lv_menu_cont_create(parent);
    style_as_button(row);
    lv_obj_set_style_margin_bottom(row, kRowMarginPx, 0);
    lv_obj_set_style_pad_gap(row, 10, 0);
    lv_obj_set_layout(row, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* label = lv_label_create(row);
    lv_label_set_text(label, text);

    *value_label = lv_label_create(row);
    lv_label_set_text(*value_label, "");
    lv_obj_set_flex_grow(*value_label, 1);
    lv_obj_set_style_text_align(*value_label, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_style_text_font(*value_label, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(*value_label, lv_color_hex(THEME_COLOR_TEXT_SECONDARY), 0);
    lv_label_set_long_mode(*value_label, LV_LABEL_LONG_DOT);

    create_chevron(row);
    return row;
}

void format_targets(char* buffer, size_t size, float weight, float time_seconds, bool time_only) {
    if (time_only) {
        snprintf(buffer, size, "%.1fs", time_seconds);  // only the time is used without a load cell
    } else {
        snprintf(buffer, size, "%.1fg / %.1fs", weight, time_seconds);
    }
}

}  // namespace

void ProfileEditorPages::create(lv_obj_t* menu) {
    menu_ = menu;
    create_list_page(menu);
}

void ProfileEditorPages::create_list_page(lv_obj_t* menu) {
    list_page_ = lv_menu_page_create(menu, "Profiles");
    setup_page(list_page_);
}

void ProfileEditorPages::clear_list() {
    lv_obj_clean(list_page_);
    for (int i = 0; i < USER_PROFILE_MAX_COUNT; ++i) {
        list_rows_[i] = nullptr;
    }
    add_button_ = nullptr;
    list_populated_ = false;
}

void ProfileEditorPages::populate_list(const ProfileEditorItem items[], int count, bool can_add,
                                       const char* limit_note) {
    clear_list();
    list_populated_ = true;

    create_description(list_page_, "Swipe on the main screen to pick one. Tap to edit.");

    for (int i = 0; i < count && i < USER_PROFILE_MAX_COUNT; ++i) {
        lv_obj_t* row = lv_menu_cont_create(list_page_);
        style_as_button(row, UI_WIDTH(kRowWidthPx), LV_SIZE_CONTENT);
        lv_obj_set_style_pad_ver(row, 12, 0);
        lv_obj_set_style_margin_bottom(row, kRowMarginPx, 0);
        lv_obj_set_layout(row, LV_LAYOUT_FLEX);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_user_data(row, reinterpret_cast<void*>(static_cast<intptr_t>(i)));
        if (!items[i].on_home_screen) {
            lv_obj_set_style_opa(row, kOffHomeScreenRowOpa, 0);  // no ready-screen tab: shown dimmed, still editable
        }

        // Text column must not take the click, so the whole row reacts.
        lv_obj_t* text_column = lv_obj_create(row);
        lv_obj_set_size(text_column, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_style_bg_opa(text_column, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(text_column, 0, 0);
        lv_obj_set_style_pad_all(text_column, 0, 0);
        lv_obj_set_style_pad_gap(text_column, 2, 0);
        lv_obj_set_layout(text_column, LV_LAYOUT_FLEX);
        lv_obj_set_flex_flow(text_column, LV_FLEX_FLOW_COLUMN);
        lv_obj_clear_flag(text_column, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_flag(text_column, LV_OBJ_FLAG_SCROLLABLE);

        lv_obj_t* name_label = lv_label_create(text_column);
        lv_label_set_text(name_label, items[i].name);
        lv_obj_set_width(name_label, UI_WIDTH(kListNameWidthPx));
        lv_label_set_long_mode(name_label, LV_LABEL_LONG_DOT);
        lv_obj_set_style_text_color(name_label,
                                    lv_color_hex(items[i].selected ? THEME_COLOR_ACCENT : THEME_COLOR_TEXT_PRIMARY), 0);

        char targets[32];
        format_targets(targets, sizeof(targets), items[i].weight, items[i].time_seconds, time_only_);
        lv_obj_t* targets_label = lv_label_create(text_column);
        lv_label_set_text(targets_label, targets);
        lv_obj_set_style_text_font(targets_label, &lv_font_montserrat_24, 0);
        lv_obj_set_style_text_color(targets_label, lv_color_hex(THEME_COLOR_TEXT_SECONDARY), 0);

        create_chevron(row);
        list_rows_[i] = row;
    }

    if (can_add) {
        add_button_ = create_button(list_page_, LV_SYMBOL_PLUS " Add profile", lv_color_hex(THEME_COLOR_ACCENT));
        lv_obj_set_style_margin_top(add_button_, 4, 0);
        lv_obj_set_style_margin_bottom(add_button_, kRowMarginPx, 0);
    } else {
        create_description(list_page_, limit_note);
    }
}

lv_obj_t* ProfileEditorPages::get_list_row(int index) const {
    if (index < 0 || index >= USER_PROFILE_MAX_COUNT) {
        return nullptr;
    }
    return list_rows_[index];
}

lv_obj_t* ProfileEditorPages::create_detail_page() {
    if (detail_page_) {
        return detail_page_;
    }
    detail_page_ = lv_menu_page_create(menu_, "Profile");
    setup_page(detail_page_);

    name_row_ = create_value_row(detail_page_, "Name", &name_value_label_);
    weight_row_ = create_value_row(detail_page_, "Weight", &weight_value_label_);
    time_row_ = create_value_row(detail_page_, "Time", &time_value_label_);
    if (time_only_) {
        style_as_unavailable(weight_row_);
        lv_obj_t* hint = create_description(detail_page_, "Weight needs a load cell.");
        lv_obj_set_style_text_color(hint, lv_color_hex(THEME_COLOR_WARNING), 0);
    }

    delete_button_ = create_button(detail_page_, LV_SYMBOL_TRASH " Delete", lv_color_hex(THEME_COLOR_ERROR));
    lv_obj_set_style_margin_top(delete_button_, 20, 0);

    last_profile_hint_ = create_description(detail_page_, "The last profile cannot be deleted.");
    lv_obj_set_style_margin_top(last_profile_hint_, 20, 0);
    return detail_page_;
}

void ProfileEditorPages::destroy_detail_page() {
    if (!detail_page_) {
        return;
    }
    lv_obj_delete(detail_page_);  // also deletes its rows and buttons
    detail_page_ = nullptr;
    name_row_ = nullptr;
    name_value_label_ = nullptr;
    weight_row_ = nullptr;
    weight_value_label_ = nullptr;
    time_row_ = nullptr;
    time_value_label_ = nullptr;
    delete_button_ = nullptr;
    last_profile_hint_ = nullptr;
}

void ProfileEditorPages::populate_detail(const ProfileEditorItem& item, bool can_delete) {
    if (!detail_page_) {
        return;
    }
    lv_menu_set_page_title(detail_page_, item.name);
    lv_label_set_text(name_value_label_, item.name);

    char value[16];
    snprintf(value, sizeof(value), "%.1fg", item.weight);
    lv_label_set_text(weight_value_label_, value);
    snprintf(value, sizeof(value), "%.1fs", item.time_seconds);
    lv_label_set_text(time_value_label_, value);

    if (can_delete) {
        lv_obj_clear_flag(delete_button_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(last_profile_hint_, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(delete_button_, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(last_profile_hint_, LV_OBJ_FLAG_HIDDEN);
    }
}

void ProfileEditorPages::destroy_name_page() {
    if (!name_page_) {
        return;
    }
    lv_obj_delete(name_page_);  // also deletes the text field and keyboard
    name_page_ = nullptr;
    name_textarea_ = nullptr;
    keyboard_ = nullptr;
}

lv_obj_t* ProfileEditorPages::create_name_page() {
    if (name_page_) {
        return name_page_;
    }
    name_page_ = lv_menu_page_create(menu_, "Name");
    lv_obj_set_layout(name_page_, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(name_page_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(name_page_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(name_page_, 4, 0);
    lv_obj_set_style_pad_gap(name_page_, 8, 0);
    lv_obj_clear_flag(name_page_, LV_OBJ_FLAG_SCROLLABLE);

    name_textarea_ = lv_textarea_create(name_page_);
    lv_textarea_set_one_line(name_textarea_, true);
    lv_textarea_set_max_length(name_textarea_, USER_PROFILE_NAME_MAX_CHARS);
    lv_textarea_set_accepted_chars_static(name_textarea_, kNameAcceptedChars);
    lv_textarea_set_placeholder_text(name_textarea_, "Name");
    lv_obj_set_size(name_textarea_, LV_PCT(100), kNameFieldHeightPx);
    lv_obj_set_style_text_font(name_textarea_, &lv_font_montserrat_28, 0);
    lv_obj_set_style_text_color(name_textarea_, lv_color_hex(THEME_COLOR_TEXT_PRIMARY), 0);
    lv_obj_set_style_bg_color(name_textarea_, lv_color_hex(THEME_COLOR_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(name_textarea_, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(name_textarea_, 12, 0);
    lv_obj_set_style_border_width(name_textarea_, 2, 0);
    lv_obj_set_style_border_color(name_textarea_, lv_color_hex(THEME_COLOR_ACCENT), 0);
    lv_obj_set_style_pad_hor(name_textarea_, 12, 0);
    // Thin always-visible cursor (no input-device focus on this touch UI)
    lv_obj_set_style_bg_opa(name_textarea_, LV_OPA_TRANSP, LV_PART_CURSOR);
    lv_obj_set_style_border_side(name_textarea_, LV_BORDER_SIDE_LEFT, LV_PART_CURSOR);
    lv_obj_set_style_border_width(name_textarea_, 2, LV_PART_CURSOR);
    lv_obj_set_style_border_color(name_textarea_, lv_color_hex(THEME_COLOR_TEXT_PRIMARY), LV_PART_CURSOR);
    lv_obj_set_style_border_opa(name_textarea_, LV_OPA_COVER, LV_PART_CURSOR);

    keyboard_ = lv_buttonmatrix_create(name_page_);
    lv_obj_set_size(keyboard_, LV_PCT(100), kKeyboardHeightPx);
    lv_obj_set_style_bg_opa(keyboard_, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(keyboard_, 0, 0);
    lv_obj_set_style_pad_all(keyboard_, 0, 0);
    lv_obj_set_style_pad_row(keyboard_, 6, 0);
    lv_obj_set_style_pad_column(keyboard_, 3, 0);
    lv_obj_set_style_text_font(keyboard_, &lv_font_montserrat_24, LV_PART_ITEMS);
    lv_obj_set_style_text_color(keyboard_, lv_color_hex(THEME_COLOR_TEXT_PRIMARY), LV_PART_ITEMS);
    lv_obj_set_style_bg_color(keyboard_, lv_color_hex(THEME_COLOR_NEUTRAL), LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(keyboard_, LV_OPA_COVER, LV_PART_ITEMS);
    lv_obj_set_style_radius(keyboard_, 8, LV_PART_ITEMS);
    lv_obj_set_style_border_width(keyboard_, 0, LV_PART_ITEMS);
    lv_obj_set_style_shadow_width(keyboard_, 0, LV_PART_ITEMS);
    lv_obj_set_style_pad_all(keyboard_, 0, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(keyboard_, lv_color_hex(THEME_COLOR_ACCENT), LV_PART_ITEMS | LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(keyboard_, lv_color_hex(THEME_COLOR_ACCENT), LV_PART_ITEMS | LV_STATE_CHECKED);
    set_keyboard_upper_case(true);
    return name_page_;
}

void ProfileEditorPages::prepare_name_editor(const char* name) {
    lv_textarea_set_text(name_textarea_, name ? name : "");
    lv_textarea_set_cursor_pos(name_textarea_, LV_TEXTAREA_CURSOR_LAST);
    set_name_error(false);
}

void ProfileEditorPages::set_keyboard_upper_case(bool upper_case) {
    lv_buttonmatrix_set_map(keyboard_, upper_case ? kKeyboardMapUpper : kKeyboardMapLower);
    lv_buttonmatrix_set_ctrl_map(keyboard_, upper_case ? kKeyboardCtrlUpper : kKeyboardCtrlLower);
}

void ProfileEditorPages::set_name_error(bool error) {
    lv_obj_set_style_border_color(name_textarea_, lv_color_hex(error ? THEME_COLOR_ERROR : THEME_COLOR_ACCENT), 0);
}

const char* ProfileEditorPages::get_name_text() const {
    return lv_textarea_get_text(name_textarea_);
}
