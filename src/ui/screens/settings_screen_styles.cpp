#include "settings_screen_styles.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include <cstdint>
#include "../ui_metrics.h"

namespace settings_style {
namespace {
// Layout of the 800x480 page in real pixels (UI_PX marks them as design sizes).
// The columns get 480 - 52 - 86 = 342 px; the grind column needs 328.
constexpr int32_t kTopBarHeightPx = 52;
constexpr int32_t kBottomBarHeightPx = 86;
constexpr int32_t kGrindColumnWidthPx = 190;
constexpr int32_t kPurgeColumnWidthPx = 210;
constexpr int32_t kDisplayColumnWidthPx = 220;  // Bluetooth takes the rest (180 px)
constexpr int32_t kColumnPadHorPx = 10;
constexpr int32_t kColumnPadVerPx = 6;
constexpr int32_t kTitlePadLeftPx = 16;
constexpr int32_t kStatusIconSpacePx = 80;  // the BLE and warning icons sit top right
constexpr int32_t kHintPadLeftPx = 20;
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
constexpr int32_t kButtonRadiusPx = 10;
constexpr int32_t kSeparatorWidthPx = 1;
constexpr int32_t kBarButtonGrow = 5;
constexpr int32_t kProfilesButtonGrow = 6;  // 1.2 x the other bar buttons: the settings entry among tools and info

constexpr uint32_t kSeparatorColor = 0x333333;
constexpr uint32_t kButtonColor = 0x262626;
constexpr uint32_t kButtonBorderColor = 0x444444;
constexpr uint32_t kProfilesButtonColor = 0x333333;
constexpr uint32_t kSwitchOffColor = 0x444444;
constexpr uint32_t kSliderTrackColor = 0x333333;
constexpr uint32_t kKnobColor = 0xFFFFFF;

// lv_color_hex() is not constexpr; constant styles need their colours at compile time.
constexpr lv_color_t rgb(uint32_t hex) {
    return lv_color_t{static_cast<uint8_t>(hex & 0xFF), static_cast<uint8_t>((hex >> 8) & 0xFF),
                      static_cast<uint8_t>((hex >> 16) & 0xFF)};
}

// Segmented controls: two equal columns, one or two rows of touch-sized buttons.
constexpr int32_t kOptionColumns[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_TEMPLATE_LAST};
constexpr int32_t kOptionOneRow[] = {UI_PX(kTouchSizePx), LV_GRID_TEMPLATE_LAST};
constexpr int32_t kOptionTwoRows[] = {UI_PX(kTouchSizePx), UI_PX(kTouchSizePx), LV_GRID_TEMPLATE_LAST};
}  // namespace

// Flex layouts: rows centre their items vertically, columns align them left.
#define SETTINGS_FLEX(flow, main_place, cross_place)                                                \
    LV_STYLE_CONST_LAYOUT(LV_LAYOUT_FLEX), LV_STYLE_CONST_FLEX_FLOW(flow),                          \
        LV_STYLE_CONST_FLEX_MAIN_PLACE(main_place), LV_STYLE_CONST_FLEX_CROSS_PLACE(cross_place),   \
        LV_STYLE_CONST_FLEX_TRACK_PLACE(LV_FLEX_ALIGN_START)
#define SETTINGS_FLEX_ROW(main_place) SETTINGS_FLEX(LV_FLEX_FLOW_ROW, main_place, LV_FLEX_ALIGN_CENTER)
#define SETTINGS_FLEX_COLUMN SETTINGS_FLEX(LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START)
#define SETTINGS_PAD(top, bottom, left, right)                                                      \
    LV_STYLE_CONST_PAD_TOP(UI_PX(top)), LV_STYLE_CONST_PAD_BOTTOM(UI_PX(bottom)),                   \
        LV_STYLE_CONST_PAD_LEFT(UI_PX(left)), LV_STYLE_CONST_PAD_RIGHT(UI_PX(right))
#define SETTINGS_SEPARATOR(side)                                                                    \
    LV_STYLE_CONST_BORDER_SIDE(side), LV_STYLE_CONST_BORDER_WIDTH(UI_PX(kSeparatorWidthPx)),        \
        LV_STYLE_CONST_BORDER_COLOR(rgb(kSeparatorColor))

// Defines the style `name` from its property list.
#define SETTINGS_STYLE(name, ...)                                                                   \
    namespace {                                                                                     \
    constexpr lv_style_const_prop_t name##Props[] = {__VA_ARGS__, LV_STYLE_CONST_PROPS_END};        \
    }                                                                                               \
    LV_STYLE_CONST_INIT(name, name##Props)

// ---- Containers -------------------------------------------------------------

// The theme draws every lv_obj as a card (white, border, radius, padding, gaps).
// The radius matters for the column separators: a rounded box bends their ends.
SETTINGS_STYLE(kPlain, LV_STYLE_CONST_RADIUS(0), LV_STYLE_CONST_BG_OPA(LV_OPA_TRANSP), LV_STYLE_CONST_BORDER_WIDTH(0),
               SETTINGS_PAD(0, 0, 0, 0), LV_STYLE_CONST_PAD_ROW(0), LV_STYLE_CONST_PAD_COLUMN(0),
               LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_TEXT_PRIMARY)));

SETTINGS_STYLE(kRoot, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(LV_PCT(100)), SETTINGS_FLEX_COLUMN,
               LV_STYLE_CONST_TEXT_FONT(UI_FONT(16)));  // the smallest size; text stays >= 15 px

SETTINGS_STYLE(kTopBar, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kTopBarHeightPx)),
               SETTINGS_FLEX_ROW(LV_FLEX_ALIGN_START), LV_STYLE_CONST_PAD_LEFT(UI_PX(kTitlePadLeftPx)),
               LV_STYLE_CONST_PAD_RIGHT(UI_PX(kStatusIconSpacePx)), SETTINGS_SEPARATOR(LV_BORDER_SIDE_BOTTOM));

SETTINGS_STYLE(kSpacer, LV_STYLE_CONST_WIDTH(0), LV_STYLE_CONST_HEIGHT(LV_PCT(100)), LV_STYLE_CONST_FLEX_GROW(1));

SETTINGS_STYLE(kColumns, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_FLEX_GROW(1),
               SETTINGS_FLEX_ROW(LV_FLEX_ALIGN_START));

SETTINGS_STYLE(kColumn, LV_STYLE_CONST_HEIGHT(LV_PCT(100)),
               SETTINGS_PAD(kColumnPadVerPx, kColumnPadVerPx, kColumnPadHorPx, kColumnPadHorPx), SETTINGS_FLEX_COLUMN);
SETTINGS_STYLE(kGrindColumn, LV_STYLE_CONST_WIDTH(UI_PX(kGrindColumnWidthPx)));
SETTINGS_STYLE(kPurgeColumn, LV_STYLE_CONST_WIDTH(UI_PX(kPurgeColumnWidthPx)));
SETTINGS_STYLE(kDisplayColumn, LV_STYLE_CONST_WIDTH(UI_PX(kDisplayColumnWidthPx)));
SETTINGS_STYLE(kBluetoothColumn, LV_STYLE_CONST_FLEX_GROW(1));
SETTINGS_STYLE(kColumnSeparator, SETTINGS_SEPARATOR(LV_BORDER_SIDE_RIGHT));

SETTINGS_STYLE(kToggleRow, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kToggleRowHeightPx)),
               SETTINGS_FLEX_ROW(LV_FLEX_ALIGN_SPACE_BETWEEN), LV_STYLE_CONST_PAD_COLUMN(UI_PX(kToggleRowGapPx)));

SETTINGS_STYLE(kStackedRow, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(LV_SIZE_CONTENT),
               SETTINGS_FLEX_COLUMN, LV_STYLE_CONST_PAD_TOP(UI_PX(kStackedRowPadTopPx)),
               LV_STYLE_CONST_PAD_ROW(UI_PX(kStackedRowGapPx)));

SETTINGS_STYLE(kCaption, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(LV_SIZE_CONTENT),
               SETTINGS_FLEX_ROW(LV_FLEX_ALIGN_SPACE_BETWEEN));

// As tall as a touch target, inset by the knob radius so the knob is never clipped.
SETTINGS_STYLE(kSliderHolder, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kTouchSizePx)),
               LV_STYLE_CONST_PAD_LEFT(UI_PX(kSliderKnobRadiusPx)), LV_STYLE_CONST_PAD_RIGHT(UI_PX(kSliderKnobRadiusPx)));

SETTINGS_STYLE(kSegmented, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(LV_SIZE_CONTENT),
               LV_STYLE_CONST_LAYOUT(LV_LAYOUT_GRID), LV_STYLE_CONST_GRID_COLUMN_DSC_ARRAY(kOptionColumns),
               LV_STYLE_CONST_PAD_ROW(UI_PX(kSegmentGapPx)), LV_STYLE_CONST_PAD_COLUMN(UI_PX(kSegmentGapPx)));
SETTINGS_STYLE(kSegmentedOneRow, LV_STYLE_CONST_GRID_ROW_DSC_ARRAY(kOptionOneRow));
SETTINGS_STYLE(kSegmentedTwoRows, LV_STYLE_CONST_GRID_ROW_DSC_ARRAY(kOptionTwoRows));

SETTINGS_STYLE(kBottomBar, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kBottomBarHeightPx)),
               SETTINGS_FLEX_ROW(LV_FLEX_ALIGN_START), SETTINGS_PAD(kBarPadPx, kBarPadPx, kBarPadPx, kBarPadPx),
               LV_STYLE_CONST_PAD_COLUMN(UI_PX(kBarGapPx)), SETTINGS_SEPARATOR(LV_BORDER_SIDE_TOP));

// ---- Buttons ----------------------------------------------------------------

// Flat, dark, thin border (the theme's shadow costs drawing time); the label sits in the centre.
SETTINGS_STYLE(kPageButton, LV_STYLE_CONST_RADIUS(UI_PX(kButtonRadiusPx)), LV_STYLE_CONST_BG_COLOR(rgb(kButtonColor)),
               LV_STYLE_CONST_BORDER_WIDTH(UI_PX(1)), LV_STYLE_CONST_BORDER_COLOR(rgb(kButtonBorderColor)),
               LV_STYLE_CONST_SHADOW_WIDTH(0), SETTINGS_PAD(0, 0, 0, 0), LV_STYLE_CONST_TEXT_FONT(UI_FONT(16)),
               LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_TEXT_PRIMARY)), LV_STYLE_CONST_TEXT_ALIGN(LV_TEXT_ALIGN_CENTER),
               SETTINGS_FLEX(LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER));

SETTINGS_STYLE(kOptionSelected, LV_STYLE_CONST_BG_COLOR(rgb(THEME_COLOR_PRIMARY)),
               LV_STYLE_CONST_BORDER_COLOR(rgb(THEME_COLOR_PRIMARY)));

#define SETTINGS_OPTION_CELL(name, column, row)                                                     \
    SETTINGS_STYLE(name, LV_STYLE_CONST_GRID_CELL_COLUMN_POS(column), LV_STYLE_CONST_GRID_CELL_ROW_POS(row), \
                   LV_STYLE_CONST_GRID_CELL_X_ALIGN(LV_GRID_ALIGN_STRETCH),                         \
                   LV_STYLE_CONST_GRID_CELL_Y_ALIGN(LV_GRID_ALIGN_STRETCH))
SETTINGS_OPTION_CELL(kOptionCell0, 0, 0);
SETTINGS_OPTION_CELL(kOptionCell1, 1, 0);
SETTINGS_OPTION_CELL(kOptionCell2, 0, 1);
SETTINGS_OPTION_CELL(kOptionCell3, 1, 1);
#undef SETTINGS_OPTION_CELL
const lv_style_t* const kOptionCells[kOptionCellCount] = {&kOptionCell0, &kOptionCell1, &kOptionCell2, &kOptionCell3};

SETTINGS_STYLE(kBarButton, LV_STYLE_CONST_HEIGHT(LV_PCT(100)), LV_STYLE_CONST_FLEX_GROW(kBarButtonGrow));
SETTINGS_STYLE(kProfilesButton, LV_STYLE_CONST_HEIGHT(LV_PCT(100)), LV_STYLE_CONST_FLEX_GROW(kProfilesButtonGrow),
               LV_STYLE_CONST_BG_COLOR(rgb(kProfilesButtonColor)));

SETTINGS_STYLE(kDoneButton, LV_STYLE_CONST_WIDTH(UI_PX(kDoneButtonWidthPx)), LV_STYLE_CONST_HEIGHT(UI_PX(kTouchSizePx)),
               LV_STYLE_CONST_BG_COLOR(rgb(THEME_COLOR_PRIMARY)), LV_STYLE_CONST_BORDER_COLOR(rgb(THEME_COLOR_PRIMARY)),
               LV_STYLE_CONST_TEXT_FONT(UI_FONT(24)));

// ---- Switch -----------------------------------------------------------------

SETTINGS_STYLE(kSwitch, LV_STYLE_CONST_WIDTH(UI_PX(kSwitchWidthPx)), LV_STYLE_CONST_HEIGHT(UI_PX(kSwitchHeightPx)),
               LV_STYLE_CONST_BG_COLOR(rgb(kSwitchOffColor)),
               LV_STYLE_CONST_ANIM_DURATION(0));  // the knob jumps: no animation frames
SETTINGS_STYLE(kSwitchOn, LV_STYLE_CONST_BG_COLOR(rgb(THEME_COLOR_PRIMARY)));
SETTINGS_STYLE(kSwitchKnob, LV_STYLE_CONST_BG_COLOR(rgb(kKnobColor)));

// ---- Slider -----------------------------------------------------------------

SETTINGS_STYLE(kSlider, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kSliderTrackHeightPx)),
               LV_STYLE_CONST_ALIGN(LV_ALIGN_CENTER), LV_STYLE_CONST_BG_COLOR(rgb(kSliderTrackColor)),
               LV_STYLE_CONST_BG_OPA(LV_OPA_COVER));  // the theme draws the track at 20 %
SETTINGS_STYLE(kSliderIndicator, LV_STYLE_CONST_BG_COLOR(rgb(THEME_COLOR_PRIMARY)));
SETTINGS_STYLE(kSliderKnob, LV_STYLE_CONST_BG_COLOR(rgb(kKnobColor)),
               SETTINGS_PAD(kSliderKnobPadPx, kSliderKnobPadPx, kSliderKnobPadPx, kSliderKnobPadPx));

// ---- Labels -----------------------------------------------------------------

SETTINGS_STYLE(kTitle, LV_STYLE_CONST_TEXT_FONT(UI_FONT(28)));
SETTINGS_STYLE(kHint, LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_WARNING)), LV_STYLE_CONST_PAD_LEFT(UI_PX(kHintPadLeftPx)));
SETTINGS_STYLE(kHeader, LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_SECONDARY)),
               LV_STYLE_CONST_TEXT_LETTER_SPACE(UI_PX(kHeaderLetterSpacePx)),
               LV_STYLE_CONST_PAD_TOP(UI_PX(kHeaderPadTopPx)), LV_STYLE_CONST_PAD_BOTTOM(UI_PX(kHeaderPadBottomPx)));
SETTINGS_STYLE(kValue, LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_ACCENT)));
SETTINGS_STYLE(kBleStatus, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_PAD_TOP(UI_PX(kBleStatusPadTopPx)),
               LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_SECONDARY)));

#undef SETTINGS_STYLE
#undef SETTINGS_SEPARATOR
#undef SETTINGS_PAD
#undef SETTINGS_FLEX_COLUMN
#undef SETTINGS_FLEX_ROW
#undef SETTINGS_FLEX

}  // namespace settings_style

#endif  // HW_DISPLAY_NATIVE_LAYOUT
