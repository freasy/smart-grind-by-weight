#pragma once
#include <lvgl.h>

// Smartphone-style profile name keyboard layouts (lv_buttonmatrix maps) and
// what their keys do (both name keyboards: portrait and landscape).
namespace name_keyboard {

// Last keyboard row: portrait has space + OK; the landscape page puts OK in
// its top bar, so the space key takes the whole row.
enum class LastRow { SPACE_AND_OK, SPACE_ONLY };

// Label of the space bar; the key handler inserts ' ' for it.
constexpr const char* kSpaceKeyLabel = "space";

// Characters a profile name may contain (enforced by the text field too).
extern const char kAcceptedChars[];

// Static maps (valid for the lifetime of the program, as LVGL requires).
const char* const* map(bool upper_case, LastRow row);
const lv_buttonmatrix_ctrl_t* ctrl_map(bool upper_case, LastRow row);

// What the key just pressed asks the caller to do.
enum class KeyAction {
    NONE,   // no key selected
    TYPED,  // the name changed (character, space or backspace)
    SHIFT,  // swap the maps (map/ctrl_map with the other `upper_case`)
    OK,     // save the name (the OK key of the SPACE_AND_OK maps)
};

// Call on the key matrix's LV_EVENT_VALUE_CHANGED: types the pressed key into
// `name_field` (space for kSpaceKeyLabel, backspace deletes) and returns what
// is left to the caller.
KeyAction handle_key(lv_obj_t* keys, lv_obj_t* name_field);

}  // namespace name_keyboard
