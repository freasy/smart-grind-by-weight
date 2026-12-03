#pragma once
#include <lvgl.h>
#include "../../config/constants.h"

#if HW_DISPLAY_NATIVE_LAYOUT

// The look of the landscape settings page (SettingsScreen) as shared, constant
// LVGL styles. The page's objects use these instead of local style properties:
// LVGL allocates a local style and its property list for every object, and on
// the Guition such small blocks stay in internal RAM (HW_MALLOC_INTERNAL_BELOW_BYTES),
// which Bluetooth needs. Constant styles live in flash and cost no heap.
//
// Text font and colour are inherited: the page sets Montserrat 16, every
// container sets white text, so only labels with their own look get a style.
namespace settings_style {

// Sizes the page needs besides its styles (real pixels on the 800x480 panel).
constexpr int32_t kTouchSizePx = 44;  // smallest touch target
constexpr int32_t kSwitchHeightPx = 30;
constexpr int32_t kSliderTrackHeightPx = 8;

// Containers: each gets kPlain (resets the theme's card look, white text) and its own style.
extern const lv_style_t kPlain;
extern const lv_style_t kRoot;
extern const lv_style_t kTopBar;
extern const lv_style_t kSpacer;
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

// Buttons: each gets kPageButton (flat, dark, centred label) and its role.
extern const lv_style_t kPageButton;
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
extern const lv_style_t kTitle;
extern const lv_style_t kHint;
extern const lv_style_t kHeader;
extern const lv_style_t kValue;
extern const lv_style_t kBleStatus;

}  // namespace settings_style

#endif  // HW_DISPLAY_NATIVE_LAYOUT
