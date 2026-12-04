#pragma once
#include <lvgl.h>
#include "../../config/constants.h"

#if HW_DISPLAY_NATIVE_LAYOUT

// The look of the landscape settings page (SettingsScreen) as shared, constant
// LVGL styles (why constant: landscape_page.h). The generic ones (plain
// container, root, top bar, spacer, page button, title, hint) are in
// landscape_page.h; these are the page's own.
namespace settings_style {

// Sizes the page needs besides its styles (real pixels on the 800x480 panel).
constexpr int32_t kSwitchHeightPx = 30;
constexpr int32_t kSliderTrackHeightPx = 8;

// Containers: each gets landscape_page::kPlain and its own style.
extern const lv_style_t kColumns;
extern const lv_style_t kColumn;
extern const lv_style_t kGrindColumn;
extern const lv_style_t kPurgeColumn;
extern const lv_style_t kDisplayColumn;
extern const lv_style_t kBluetoothColumn;
extern const lv_style_t kColumnSeparator;
extern const lv_style_t kToggleRow;
extern const lv_style_t kStackedRow;  // caption above a segmented control or slider
extern const lv_style_t kCaption;     // slider name left, value right
extern const lv_style_t kSliderHolder;
extern const lv_style_t kSegmented;
extern const lv_style_t kSegmentedOneRow;
extern const lv_style_t kSegmentedTwoRows;
extern const lv_style_t kBottomBar;

// Buttons: each gets landscape_page::kPageButton and its role.
extern const lv_style_t kOptionSelected;  // LV_STATE_CHECKED of a segmented control's option
constexpr int kOptionCellCount = 4;       // two options per row, two rows at most
extern const lv_style_t* const kOptionCells[kOptionCellCount];
extern const lv_style_t kBarButton;
extern const lv_style_t kProfilesButton;
extern const lv_style_t kDoneButton;

// Switch parts (LV_PART_MAIN, LV_PART_INDICATOR | LV_STATE_CHECKED, LV_PART_KNOB).
extern const lv_style_t kSwitch;
extern const lv_style_t kSwitchOn;
extern const lv_style_t kSwitchKnob;

// Slider parts (LV_PART_MAIN, LV_PART_INDICATOR, LV_PART_KNOB).
extern const lv_style_t kSlider;
extern const lv_style_t kSliderIndicator;
extern const lv_style_t kSliderKnob;

// Labels with their own look.
extern const lv_style_t kHeader;
extern const lv_style_t kValue;
extern const lv_style_t kBleStatus;

}  // namespace settings_style

#endif  // HW_DISPLAY_NATIVE_LAYOUT
