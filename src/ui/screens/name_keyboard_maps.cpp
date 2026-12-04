#include "name_keyboard_maps.h"
#include <cstring>
#include "../../config/constants.h"

namespace name_keyboard {

const char kAcceptedChars[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 ";

namespace {

// Number row, QWERTY rows (second row indented by half a key), shift +
// backspace around the last letter row, then the space (+ OK) row.
// Every row adds up to 20 width units; a row with a single key fills the
// row whatever its width (LVGL allows at most 15 units per key).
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

const char* const kMapUpperSpaceAndOk[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\n",
    " ", "A", "S", "D", "F", "G", "H", "J", "K", "L", " ", "\n",
    LV_SYMBOL_UP, "Z", "X", "C", "V", "B", "N", "M", LV_SYMBOL_BACKSPACE, "\n",
    kSpaceKeyLabel, LV_SYMBOL_OK, ""};

const char* const kMapLowerSpaceAndOk[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "\n",
    " ", "a", "s", "d", "f", "g", "h", "j", "k", "l", " ", "\n",
    LV_SYMBOL_UP, "z", "x", "c", "v", "b", "n", "m", LV_SYMBOL_BACKSPACE, "\n",
    kSpaceKeyLabel, LV_SYMBOL_OK, ""};

#if HW_DISPLAY_NATIVE_LAYOUT  // landscape page only (OK sits in its top bar)
const char* const kMapUpperSpaceOnly[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\n",
    " ", "A", "S", "D", "F", "G", "H", "J", "K", "L", " ", "\n",
    LV_SYMBOL_UP, "Z", "X", "C", "V", "B", "N", "M", LV_SYMBOL_BACKSPACE, "\n",
    kSpaceKeyLabel, ""};

const char* const kMapLowerSpaceOnly[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "\n",
    " ", "a", "s", "d", "f", "g", "h", "j", "k", "l", " ", "\n",
    LV_SYMBOL_UP, "z", "x", "c", "v", "b", "n", "m", LV_SYMBOL_BACKSPACE, "\n",
    kSpaceKeyLabel, ""};
#endif

#define KEYBOARD_CTRL_MAP(shift_ctrl, ...)                                                       \
    {                                                                                            \
        KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER,                              \
        KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER,                              \
        KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER,                              \
        KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER,                              \
        KEY_SPACER, KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER,                  \
        KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_SPACER,                              \
        shift_ctrl, KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER, KEY_LETTER,                  \
        KEY_LETTER, KEY_LETTER, KEY_BACKSPACE,                                                   \
        __VA_ARGS__                                                                              \
    }

const lv_buttonmatrix_ctrl_t kCtrlUpperSpaceAndOk[] = KEYBOARD_CTRL_MAP(KEY_SHIFT_ON, KEY_SPACE, KEY_OK);
const lv_buttonmatrix_ctrl_t kCtrlLowerSpaceAndOk[] = KEYBOARD_CTRL_MAP(KEY_SHIFT_OFF, KEY_SPACE, KEY_OK);
#if HW_DISPLAY_NATIVE_LAYOUT
const lv_buttonmatrix_ctrl_t kCtrlUpperSpaceOnly[] = KEYBOARD_CTRL_MAP(KEY_SHIFT_ON, KEY_SPACE);
const lv_buttonmatrix_ctrl_t kCtrlLowerSpaceOnly[] = KEYBOARD_CTRL_MAP(KEY_SHIFT_OFF, KEY_SPACE);
#endif

// One control entry per key: map entries minus the row breaks and the terminator.
constexpr size_t kKeyCountSpaceAndOk = sizeof(kMapUpperSpaceAndOk) / sizeof(kMapUpperSpaceAndOk[0]) - 5;
#if HW_DISPLAY_NATIVE_LAYOUT
constexpr size_t kKeyCountSpaceOnly = sizeof(kMapUpperSpaceOnly) / sizeof(kMapUpperSpaceOnly[0]) - 5;
static_assert(sizeof(kMapLowerSpaceAndOk) == sizeof(kMapUpperSpaceAndOk), "Keyboard maps must match");
static_assert(sizeof(kMapLowerSpaceOnly) == sizeof(kMapUpperSpaceOnly), "Keyboard maps must match");
#endif
static_assert(sizeof(kCtrlUpperSpaceAndOk) / sizeof(kCtrlUpperSpaceAndOk[0]) == kKeyCountSpaceAndOk,
              "Keyboard control map must have one entry per key");
static_assert(sizeof(kCtrlLowerSpaceAndOk) == sizeof(kCtrlUpperSpaceAndOk), "Keyboard control maps must match");
#if HW_DISPLAY_NATIVE_LAYOUT
static_assert(sizeof(kCtrlUpperSpaceOnly) / sizeof(kCtrlUpperSpaceOnly[0]) == kKeyCountSpaceOnly,
              "Keyboard control map must have one entry per key");
static_assert(sizeof(kCtrlLowerSpaceOnly) == sizeof(kCtrlUpperSpaceOnly), "Keyboard control maps must match");
#endif

}  // namespace

const char* const* map(bool upper_case, LastRow row) {
    if (row == LastRow::SPACE_AND_OK) {
        return upper_case ? kMapUpperSpaceAndOk : kMapLowerSpaceAndOk;
    }
#if HW_DISPLAY_NATIVE_LAYOUT
    return upper_case ? kMapUpperSpaceOnly : kMapLowerSpaceOnly;
#else
    return upper_case ? kMapUpperSpaceAndOk : kMapLowerSpaceAndOk;  // SPACE_ONLY is landscape-only
#endif
}

const lv_buttonmatrix_ctrl_t* ctrl_map(bool upper_case, LastRow row) {
    if (row == LastRow::SPACE_AND_OK) {
        return upper_case ? kCtrlUpperSpaceAndOk : kCtrlLowerSpaceAndOk;
    }
#if HW_DISPLAY_NATIVE_LAYOUT
    return upper_case ? kCtrlUpperSpaceOnly : kCtrlLowerSpaceOnly;
#else
    return upper_case ? kCtrlUpperSpaceAndOk : kCtrlLowerSpaceAndOk;
#endif
}

KeyAction handle_key(lv_obj_t* keys, lv_obj_t* name_field) {
    if (!keys || !name_field) {
        return KeyAction::NONE;
    }
    const uint32_t button = lv_buttonmatrix_get_selected_button(keys);
    if (button == LV_BUTTONMATRIX_BUTTON_NONE) {
        return KeyAction::NONE;
    }
    const char* key = lv_buttonmatrix_get_button_text(keys, button);
    if (!key) {
        return KeyAction::NONE;
    }

    if (std::strcmp(key, LV_SYMBOL_OK) == 0) {
        return KeyAction::OK;
    }
    if (std::strcmp(key, LV_SYMBOL_UP) == 0) {
        return KeyAction::SHIFT;
    }
    if (std::strcmp(key, LV_SYMBOL_BACKSPACE) == 0) {
        lv_textarea_delete_char(name_field);
    } else if (std::strcmp(key, kSpaceKeyLabel) == 0) {
        lv_textarea_add_char(name_field, ' ');
    } else {
        lv_textarea_add_text(name_field, key);
    }
    return KeyAction::TYPED;
}

}  // namespace name_keyboard
