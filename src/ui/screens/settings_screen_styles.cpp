#include "settings_screen_styles.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include <cstdint>
#include "landscape_page.h"

namespace settings_style {
using landscape_page::kTouchSizePx;
using landscape_page::rgb;

namespace {
// Layout of the 800x480 page in real pixels (UI_PX marks them as design sizes).
// The columns get 480 - 52 (top bar) - 86 = 342 px; the grind column needs 328.
constexpr int32_t kBottomBarHeightPx = 86;
constexpr int32_t kGrindColumnWidthPx = 190;
constexpr int32_t kPurgeColumnWidthPx = 210;
constexpr int32_t kDisplayColumnWidthPx = 220;  // Bluetooth takes the rest (180 px)
constexpr int32_t kColumnPadHorPx = 10;
constexpr int32_t kColumnPadVerPx = 6;
constexpr int32_t kDoneButtonWidthPx = 104;
constexpr int32_t kHeaderPadTopPx = 8;
constexpr int32_t kHeaderPadBottomPx = 4;
constexpr int32_t kHeaderLetterSpacePx = 1;
constexpr int32_t kToggleRowHeightPx = 48;
constexpr int32_t kToggleRowGapPx = 8;
constexpr int32_t kSwitchWidthPx = 56;
constexpr int32_t kStackedRowPadTopPx = 4;
constexpr int32_t kStackedRowGapPx = 4;
constexpr int32_t kSegmentGapPx = 6;
constexpr int32_t kSliderKnobPadPx = 8;  // knob = track + 2 x 8 = 24 px
constexpr int32_t kSliderKnobRadiusPx = kSliderTrackHeightPx / 2 + kSliderKnobPadPx;
constexpr int32_t kBleStatusPadTopPx = 6;
constexpr int32_t kBarPadPx = 8;
constexpr int32_t kBarGapPx = 6;
constexpr int32_t kBarButtonGrow = 5;
constexpr int32_t kProfilesButtonGrow = 6;  // 1.2 x the other bar buttons: the settings entry among tools and info

constexpr uint32_t kProfilesButtonColor = 0x333333;
constexpr uint32_t kSwitchOffColor = 0x444444;
constexpr uint32_t kSliderTrackColor = 0x333333;
constexpr uint32_t kKnobColor = 0xFFFFFF;

// Segmented controls: two equal columns, one or two rows of touch-sized buttons.
constexpr int32_t kOptionColumns[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
constexpr int32_t kOptionOneRow[] = {UI_PX(kTouchSizePx), LV_GRID_TEMPLATE_LAST};
constexpr int32_t kOptionTwoRows[] = {UI_PX(kTouchSizePx), UI_PX(kTouchSizePx), LV_GRID_TEMPLATE_LAST};
}  // namespace

// ---- Containers -------------------------------------------------------------

LANDSCAPE_STYLE(kColumns, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_FLEX_GROW(1),
                LANDSCAPE_FLEX_ROW(LV_FLEX_ALIGN_START));

LANDSCAPE_STYLE(kColumn, LV_STYLE_CONST_HEIGHT(LV_PCT(100)),
                LANDSCAPE_PAD(kColumnPadVerPx, kColumnPadVerPx, kColumnPadHorPx, kColumnPadHorPx),
                LANDSCAPE_FLEX_COLUMN(LV_FLEX_ALIGN_START));
LANDSCAPE_STYLE(kGrindColumn, LV_STYLE_CONST_WIDTH(UI_PX(kGrindColumnWidthPx)));
LANDSCAPE_STYLE(kPurgeColumn, LV_STYLE_CONST_WIDTH(UI_PX(kPurgeColumnWidthPx)));
LANDSCAPE_STYLE(kDisplayColumn, LV_STYLE_CONST_WIDTH(UI_PX(kDisplayColumnWidthPx)));
LANDSCAPE_STYLE(kBluetoothColumn, LV_STYLE_CONST_FLEX_GROW(1));
LANDSCAPE_STYLE(kColumnSeparator, LANDSCAPE_SEPARATOR(LV_BORDER_SIDE_RIGHT));

LANDSCAPE_STYLE(kToggleRow, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kToggleRowHeightPx)),
                LANDSCAPE_FLEX_ROW(LV_FLEX_ALIGN_SPACE_BETWEEN), LV_STYLE_CONST_PAD_COLUMN(UI_PX(kToggleRowGapPx)));

LANDSCAPE_STYLE(kStackedRow, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(LV_SIZE_CONTENT),
                LANDSCAPE_FLEX_COLUMN(LV_FLEX_ALIGN_START), LV_STYLE_CONST_PAD_TOP(UI_PX(kStackedRowPadTopPx)),
                LV_STYLE_CONST_PAD_ROW(UI_PX(kStackedRowGapPx)));

LANDSCAPE_STYLE(kCaption, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(LV_SIZE_CONTENT),
                LANDSCAPE_FLEX_ROW(LV_FLEX_ALIGN_SPACE_BETWEEN));

// As tall as a touch target, inset by the knob radius so the knob is never clipped.
LANDSCAPE_STYLE(kSliderHolder, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kTouchSizePx)),
                LV_STYLE_CONST_PAD_LEFT(UI_PX(kSliderKnobRadiusPx)),
                LV_STYLE_CONST_PAD_RIGHT(UI_PX(kSliderKnobRadiusPx)));

LANDSCAPE_STYLE(kSegmented, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(LV_SIZE_CONTENT),
                LV_STYLE_CONST_LAYOUT(LV_LAYOUT_GRID), LV_STYLE_CONST_GRID_COLUMN_DSC_ARRAY(kOptionColumns),
                LV_STYLE_CONST_PAD_ROW(UI_PX(kSegmentGapPx)), LV_STYLE_CONST_PAD_COLUMN(UI_PX(kSegmentGapPx)));
LANDSCAPE_STYLE(kSegmentedOneRow, LV_STYLE_CONST_GRID_ROW_DSC_ARRAY(kOptionOneRow));
LANDSCAPE_STYLE(kSegmentedTwoRows, LV_STYLE_CONST_GRID_ROW_DSC_ARRAY(kOptionTwoRows));

LANDSCAPE_STYLE(kBottomBar, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kBottomBarHeightPx)),
                LANDSCAPE_FLEX_ROW(LV_FLEX_ALIGN_START), LANDSCAPE_PAD(kBarPadPx, kBarPadPx, kBarPadPx, kBarPadPx),
                LV_STYLE_CONST_PAD_COLUMN(UI_PX(kBarGapPx)), LANDSCAPE_SEPARATOR(LV_BORDER_SIDE_TOP));

// ---- Buttons ----------------------------------------------------------------

LANDSCAPE_STYLE(kOptionSelected, LV_STYLE_CONST_BG_COLOR(rgb(THEME_COLOR_PRIMARY)),
                LV_STYLE_CONST_BORDER_COLOR(rgb(THEME_COLOR_PRIMARY)));

#define SETTINGS_OPTION_CELL(name, column, row)                                                     \
    LANDSCAPE_STYLE(name, LV_STYLE_CONST_GRID_CELL_COLUMN_POS(column), LV_STYLE_CONST_GRID_CELL_ROW_POS(row),  \
                    LV_STYLE_CONST_GRID_CELL_X_ALIGN(LV_GRID_ALIGN_STRETCH),                         \
                    LV_STYLE_CONST_GRID_CELL_Y_ALIGN(LV_GRID_ALIGN_STRETCH))
SETTINGS_OPTION_CELL(kOptionCell0, 0, 0);
SETTINGS_OPTION_CELL(kOptionCell1, 1, 0);
SETTINGS_OPTION_CELL(kOptionCell2, 0, 1);
SETTINGS_OPTION_CELL(kOptionCell3, 1, 1);
#undef SETTINGS_OPTION_CELL
const lv_style_t* const kOptionCells[kOptionCellCount] = {&kOptionCell0, &kOptionCell1, &kOptionCell2, &kOptionCell3};

LANDSCAPE_STYLE(kBarButton, LV_STYLE_CONST_HEIGHT(LV_PCT(100)), LV_STYLE_CONST_FLEX_GROW(kBarButtonGrow));
LANDSCAPE_STYLE(kProfilesButton, LV_STYLE_CONST_HEIGHT(LV_PCT(100)), LV_STYLE_CONST_FLEX_GROW(kProfilesButtonGrow),
                LV_STYLE_CONST_BG_COLOR(rgb(kProfilesButtonColor)));

LANDSCAPE_STYLE(kDoneButton, LV_STYLE_CONST_WIDTH(UI_PX(kDoneButtonWidthPx)),
                LV_STYLE_CONST_HEIGHT(UI_PX(kTouchSizePx)), LV_STYLE_CONST_BG_COLOR(rgb(THEME_COLOR_PRIMARY)),
                LV_STYLE_CONST_BORDER_COLOR(rgb(THEME_COLOR_PRIMARY)), LV_STYLE_CONST_TEXT_FONT(UI_FONT(24)));

// ---- Switch -----------------------------------------------------------------

LANDSCAPE_STYLE(kSwitch, LV_STYLE_CONST_WIDTH(UI_PX(kSwitchWidthPx)), LV_STYLE_CONST_HEIGHT(UI_PX(kSwitchHeightPx)),
                LV_STYLE_CONST_BG_COLOR(rgb(kSwitchOffColor)),
                LV_STYLE_CONST_ANIM_DURATION(0));  // the knob jumps: no animation frames
LANDSCAPE_STYLE(kSwitchOn, LV_STYLE_CONST_BG_COLOR(rgb(THEME_COLOR_PRIMARY)));
LANDSCAPE_STYLE(kSwitchKnob, LV_STYLE_CONST_BG_COLOR(rgb(kKnobColor)));

// ---- Slider -----------------------------------------------------------------

LANDSCAPE_STYLE(kSlider, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kSliderTrackHeightPx)),
                LV_STYLE_CONST_ALIGN(LV_ALIGN_CENTER), LV_STYLE_CONST_BG_COLOR(rgb(kSliderTrackColor)),
                LV_STYLE_CONST_BG_OPA(LV_OPA_COVER));  // the theme draws the track at 20 %
LANDSCAPE_STYLE(kSliderIndicator, LV_STYLE_CONST_BG_COLOR(rgb(THEME_COLOR_PRIMARY)));
LANDSCAPE_STYLE(kSliderKnob, LV_STYLE_CONST_BG_COLOR(rgb(kKnobColor)),
                LANDSCAPE_PAD(kSliderKnobPadPx, kSliderKnobPadPx, kSliderKnobPadPx, kSliderKnobPadPx));

// ---- Labels -----------------------------------------------------------------

LANDSCAPE_STYLE(kHeader, LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_SECONDARY)),
                LV_STYLE_CONST_TEXT_LETTER_SPACE(UI_PX(kHeaderLetterSpacePx)),
                LV_STYLE_CONST_PAD_TOP(UI_PX(kHeaderPadTopPx)), LV_STYLE_CONST_PAD_BOTTOM(UI_PX(kHeaderPadBottomPx)));
LANDSCAPE_STYLE(kValue, LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_ACCENT)));
LANDSCAPE_STYLE(kBleStatus, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_PAD_TOP(UI_PX(kBleStatusPadTopPx)),
                LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_SECONDARY)));


}  // namespace settings_style

#endif  // HW_DISPLAY_NATIVE_LAYOUT
