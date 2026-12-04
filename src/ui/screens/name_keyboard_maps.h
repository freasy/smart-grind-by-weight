#pragma once
#include <lvgl.h>

// Smartphone-style profile name keyboard layouts (lv_buttonmatrix maps).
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

}  // namespace name_keyboard
