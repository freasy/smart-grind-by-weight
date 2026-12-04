#pragma once
#include <lvgl.h>
#include "../../config/constants.h"

#if HW_DISPLAY_NATIVE_LAYOUT

// The look of the landscape Profiles page (ProfilesScreen) as shared, constant
// LVGL styles (why constant: landscape_page.h). The generic ones (plain
// container, root, top bar, spacer, page button, title, hint, unavailable)
// are in landscape_page.h; these are the page's own.
namespace profiles_style {

// ---- Page containers (each on top of landscape_page::kPlain) ----
extern const lv_style_t kBody;         // below the top bar: list | editor
extern const lv_style_t kList;         // left column, one row per profile
extern const lv_style_t kRow;          // one profile; its look is also the targets text
extern const lv_style_t kRowPressed;   // LV_STATE_PRESSED
extern const lv_style_t kRowEditing;   // ProfilesScreen's editing state: the profile being edited (red left edge)
extern const lv_style_t kEditor;       // right column
extern const lv_style_t kNameRow;      // profile name + Rename
extern const lv_style_t kStepper;      // Weight or Time block: - value +
extern const lv_style_t kStepperValue; // caption above the value
extern const lv_style_t kFooter;       // note left, Delete right

// ---- Buttons (each on top of landscape_page::kPageButton) ----
extern const lv_style_t kBackButton;     // "< Settings", "< Cancel": flat text
extern const lv_style_t kPrimaryButton;  // "+ Add", the keyboard's OK: red
extern const lv_style_t kRenameButton;
extern const lv_style_t kStepButton;     // - and +
extern const lv_style_t kDeleteButton;   // red outline

// ---- Labels ----
extern const lv_style_t kRowName;
extern const lv_style_t kRowNameActive;  // the dashboard's active profile
extern const lv_style_t kEditorName;
extern const lv_style_t kValueCaption;   // "WEIGHT", "TIME"
extern const lv_style_t kValue;
extern const lv_style_t kNote;           // "Saved automatically.", last-profile note
extern const lv_style_t kLimitNote;      // "8 of 8" next to "+ Add"

// ---- Name keyboard ----
extern const lv_style_t kKeyboardPage;   // covers the whole page
extern const lv_style_t kKeyboardBody;   // text field above the keys
extern const lv_style_t kNameField;      // lv_textarea, LV_PART_MAIN
extern const lv_style_t kNameFieldError; // ProfilesScreen's name error state: red border
extern const lv_style_t kNameCursor;     // LV_PART_CURSOR: thin line, no blinking
extern const lv_style_t kKeys;           // button matrix, LV_PART_MAIN
extern const lv_style_t kKey;            // LV_PART_ITEMS
extern const lv_style_t kKeyActive;      // LV_PART_ITEMS | LV_STATE_PRESSED and | LV_STATE_CHECKED (shift)

}  // namespace profiles_style

#endif  // HW_DISPLAY_NATIVE_LAYOUT
