#include "scale_screen_styles.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include <cstdint>
#include "landscape_page.h"
#include "scale_screen.h"

namespace scale_style {
using landscape_page::kStepButtonSizePx;
using landscape_page::kStepperHeightPx;
using landscape_page::kStepperPadHorPx;
using landscape_page::rgb;

namespace {
// Layout of the 800x480 page in real pixels (UI_PX marks them as design sizes).
// The page only exists in landscape, where the panel's long side is the width.
constexpr int32_t kPageWidthPx = HW_PANEL_WIDTH_PX;
constexpr int32_t kBodyHeightPx = HW_PANEL_HEIGHT_PX - landscape_page::kTopBarHeightPx;

// Line heights of the fonts used (lv_font_t::line_height)
constexpr int32_t kLineHeight16Px = 18;
constexpr int32_t kLineHeight24Px = 27;
constexpr int32_t kLineHeight28Px = 30;
constexpr int32_t kLineHeight56Px = 61;
// Widest weight text, "-1000.0g" in Montserrat 56
constexpr int32_t kWeightTextMaxWidthPx = 243;

// Scale column (left)
constexpr int32_t kScaleColumnWidthPx = 320;
constexpr int32_t kScaleColumnPadPx = 16;
constexpr int32_t kLiveWeightGapPx = 6;  // caption to weight
constexpr int32_t kTareGapTopPx = 14;
constexpr int32_t kTareGapBottomPx = 18;
constexpr int32_t kTareHeightPx = 64;
constexpr int32_t kHealthRowCount = 4;  // Calibrated, Noise, Raw ADC, Factor
constexpr int32_t kHealthRowHeightPx = 44;
constexpr int32_t kHealthRowGapPx = 12;  // name to value
constexpr int32_t kHealthLineWidthPx = 1;
static_assert(2 * kScaleColumnPadPx + kLineHeight16Px + kLiveWeightGapPx + kLineHeight56Px + kTareGapTopPx +
                      kTareHeightPx + kTareGapBottomPx + kHealthRowCount * kHealthRowHeightPx <=
                  kBodyHeightPx,
              "the scale column fits below the top bar");
static_assert(kScaleColumnWidthPx - 2 * kScaleColumnPadPx - landscape_page::kSeparatorWidthPx >= kWeightTextMaxWidthPx,
              "the live weight fits the column on one line");

// Calibration panel (right): rest or running
constexpr int32_t kPanelPadPx = 16;
constexpr int32_t kPanelInnerWidthPx = kPageWidthPx - kScaleColumnWidthPx - 2 * kPanelPadPx;  // 448
constexpr int32_t kPanelInnerHeightPx = kBodyHeightPx - 2 * kPanelPadPx;                    // 396
constexpr int32_t kExplanationGapPx = 10;
constexpr int32_t kExplanationHeightPx = 2 * kLineHeight24Px;  // two lines
constexpr int32_t kBigButtonHeightPx = 64;  // Start and the action row: the same place, the same size
constexpr int32_t kActionGapPx = 12;
constexpr int32_t kCancelGrow = 1;
constexpr int32_t kActionGrow = 2;
static_assert(kLineHeight28Px + kExplanationGapPx + kExplanationHeightPx + kBigButtonHeightPx <= kPanelInnerHeightPx,
              "the rest panel fits");

// Step bar: one dot with a name per calibration step; short lines take the width left over.
constexpr int32_t kStepCount = ScaleScreen::kStepCount;
constexpr int32_t kStepDotSizePx = 24;
constexpr int32_t kStepDotBorderPx = 2;
constexpr int32_t kStepDotPadTopPx = (kStepDotSizePx - 2 * kStepDotBorderPx - kLineHeight16Px) / 2;  // centres the digit
constexpr int32_t kStepNamesWidthPx = 265;  // "Empty", "Known weight", "Settle", "Done" in Montserrat 16
constexpr int32_t kStepGapPx = 5;  // between dots, names and lines
constexpr int32_t kStepLineMinWidthPx = 8;
constexpr int32_t kStepLineHeightPx = 2;
constexpr int32_t kStepBarGapCount = 2 * kStepCount + (kStepCount - 1) - 1;  // dots, names and lines: one gap less
static_assert(kStepCount * kStepDotSizePx + kStepNamesWidthPx + (kStepCount - 1) * kStepLineMinWidthPx +
                      kStepBarGapCount * kStepGapPx <=
                  kPanelInnerWidthPx,
              "the step bar fits the panel with a visible line between the steps");

// Running: step bar, instruction, the step's box (stepper or card, same size
// and place), the reading (step 2), action row.
constexpr int32_t kInstructionGapPx = 20;
constexpr int32_t kInstructionHeightPx = 2 * kLineHeight24Px;  // two lines: the box stays in place for every step
constexpr int32_t kCardGapPx = 16;
constexpr int32_t kCardLineGapPx = 2;
constexpr int32_t kReadingGapPx = 8;
static_assert(kStepDotSizePx + kInstructionGapPx + kInstructionHeightPx + kCardGapPx + kStepperHeightPx +
                      kReadingGapPx + kLineHeight16Px + kBigButtonHeightPx <=
                  kPanelInnerHeightPx,
              "the running calibration fits the panel");
static_assert(kPanelInnerWidthPx - 2 * (kStepperPadHorPx + landscape_page::kCardBorderPx + kStepButtonSizePx) >=
                  kWeightTextMaxWidthPx,
              "the known weight fits between - and +");

constexpr uint32_t kHealthLineColor = 0x1C1C1C;
constexpr uint32_t kStepIdleColor = 0x777777;
constexpr uint32_t kStepRingColor = 0x555555;
constexpr uint32_t kStepLineColor = 0x444444;
constexpr uint32_t kNoteColor = 0x888888;
constexpr uint32_t kGhostBorderColor = 0x555555;
}  // namespace

// ---- Page containers --------------------------------------------------------

LANDSCAPE_STYLE(kBody, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_FLEX_GROW(1),
                LANDSCAPE_FLEX(LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START));

LANDSCAPE_STYLE(kScaleColumn, LV_STYLE_CONST_WIDTH(UI_PX(kScaleColumnWidthPx)), LV_STYLE_CONST_HEIGHT(LV_PCT(100)),
                LANDSCAPE_PAD(kScaleColumnPadPx, kScaleColumnPadPx, kScaleColumnPadPx, kScaleColumnPadPx),
                LANDSCAPE_FLEX_COLUMN(LV_FLEX_ALIGN_START), LANDSCAPE_SEPARATOR(LV_BORDER_SIDE_RIGHT));

LANDSCAPE_STYLE(kHealthRow, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kHealthRowHeightPx)),
                LANDSCAPE_FLEX_ROW(LV_FLEX_ALIGN_START), LV_STYLE_CONST_PAD_COLUMN(UI_PX(kHealthRowGapPx)),
                LANDSCAPE_BORDER(LV_BORDER_SIDE_BOTTOM, kHealthLineWidthPx, kHealthLineColor));

LANDSCAPE_STYLE(kPanel, LV_STYLE_CONST_FLEX_GROW(1), LV_STYLE_CONST_HEIGHT(LV_PCT(100)),
                LANDSCAPE_PAD(kPanelPadPx, kPanelPadPx, kPanelPadPx, kPanelPadPx),
                LANDSCAPE_FLEX_COLUMN(LV_FLEX_ALIGN_START));

LANDSCAPE_STYLE(kFill, LV_STYLE_CONST_WIDTH(0), LV_STYLE_CONST_FLEX_GROW(1));

// A gap instead of margins on the lines: LVGL's flex layout does not subtract the
// margins of a growing item, so they would push the last step off the panel.
LANDSCAPE_STYLE(kStepBar, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kStepDotSizePx)),
                LANDSCAPE_FLEX_ROW(LV_FLEX_ALIGN_START), LV_STYLE_CONST_PAD_COLUMN(UI_PX(kStepGapPx)));

LANDSCAPE_STYLE(kStepLine, LV_STYLE_CONST_FLEX_GROW(1), LV_STYLE_CONST_HEIGHT(UI_PX(kStepLineHeightPx)),
                LANDSCAPE_FILL(kStepLineColor));

LANDSCAPE_STYLE(kStepperGap, LV_STYLE_CONST_MARGIN_TOP(UI_PX(kCardGapPx)));

LANDSCAPE_STYLE(kCard, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kStepperHeightPx)),
                LV_STYLE_CONST_MARGIN_TOP(UI_PX(kCardGapPx)), LANDSCAPE_CARD,
                LANDSCAPE_FLEX(LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER),
                LANDSCAPE_PAD(0, 0, kStepperPadHorPx, kStepperPadHorPx), LV_STYLE_CONST_PAD_ROW(UI_PX(kCardLineGapPx)));

LANDSCAPE_STYLE(kActionRow, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kBigButtonHeightPx)),
                LANDSCAPE_FLEX_ROW(LV_FLEX_ALIGN_START), LV_STYLE_CONST_PAD_COLUMN(UI_PX(kActionGapPx)));

// ---- Buttons ----------------------------------------------------------------

LANDSCAPE_STYLE(kTareButton, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kTareHeightPx)),
                LV_STYLE_CONST_MARGIN_TOP(UI_PX(kTareGapTopPx)), LV_STYLE_CONST_MARGIN_BOTTOM(UI_PX(kTareGapBottomPx)),
                LV_STYLE_CONST_BG_COLOR(rgb(THEME_COLOR_PRIMARY)),
                LV_STYLE_CONST_BORDER_COLOR(rgb(THEME_COLOR_PRIMARY)), LV_STYLE_CONST_TEXT_FONT(UI_FONT(24)));

LANDSCAPE_STYLE(kStartButton, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kBigButtonHeightPx)),
                LV_STYLE_CONST_BG_COLOR(rgb(THEME_COLOR_PRIMARY)),
                LV_STYLE_CONST_BORDER_COLOR(rgb(THEME_COLOR_PRIMARY)), LV_STYLE_CONST_TEXT_FONT(UI_FONT(24)));

LANDSCAPE_STYLE(kCancelButton, LV_STYLE_CONST_FLEX_GROW(kCancelGrow), LV_STYLE_CONST_HEIGHT(LV_PCT(100)),
                LV_STYLE_CONST_BG_OPA(LV_OPA_TRANSP), LV_STYLE_CONST_BORDER_COLOR(rgb(kGhostBorderColor)),
                LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_TEXT_SECONDARY)), LV_STYLE_CONST_TEXT_FONT(UI_FONT(24)));

LANDSCAPE_STYLE(kActionButton, LV_STYLE_CONST_FLEX_GROW(kActionGrow), LV_STYLE_CONST_HEIGHT(LV_PCT(100)),
                LV_STYLE_CONST_BG_COLOR(rgb(THEME_COLOR_PRIMARY)),
                LV_STYLE_CONST_BORDER_COLOR(rgb(THEME_COLOR_PRIMARY)), LV_STYLE_CONST_TEXT_FONT(UI_FONT(24)));

// ---- Labels -----------------------------------------------------------------

// landscape_page::kValue's font, one line across the column.
LANDSCAPE_STYLE(kLiveWeight, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_MARGIN_TOP(UI_PX(kLiveWeightGapPx)),
                LV_STYLE_CONST_TEXT_FONT(UI_FONT(56)));

// Takes the row's free width, so a new value redraws only this label.
LANDSCAPE_STYLE(kHealthValue, LV_STYLE_CONST_FLEX_GROW(1), LV_STYLE_CONST_TEXT_ALIGN(LV_TEXT_ALIGN_RIGHT),
                LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_SECONDARY)));

LANDSCAPE_STYLE(kHeading, LV_STYLE_CONST_TEXT_FONT(UI_FONT(28)));
LANDSCAPE_STYLE(kExplanation, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_MARGIN_TOP(UI_PX(kExplanationGapPx)),
                LV_STYLE_CONST_TEXT_FONT(UI_FONT(24)), LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_SECONDARY)));

// A label drawn as a ring: no extra object for the circle.
LANDSCAPE_STYLE(kStepDot, LV_STYLE_CONST_WIDTH(UI_PX(kStepDotSizePx)), LV_STYLE_CONST_HEIGHT(UI_PX(kStepDotSizePx)),
                LV_STYLE_CONST_RADIUS(LV_RADIUS_CIRCLE),
                LANDSCAPE_BORDER(LV_BORDER_SIDE_FULL, kStepDotBorderPx, kStepRingColor),
                LANDSCAPE_PAD(kStepDotPadTopPx, 0, 0, 0), LV_STYLE_CONST_TEXT_ALIGN(LV_TEXT_ALIGN_CENTER),
                LV_STYLE_CONST_TEXT_COLOR(rgb(kStepIdleColor)));
LANDSCAPE_STYLE(kStepDotDone, LANDSCAPE_FILL(THEME_COLOR_SUCCESS), LV_STYLE_CONST_BORDER_COLOR(rgb(THEME_COLOR_SUCCESS)),
                LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_TEXT_PRIMARY)));
LANDSCAPE_STYLE(kStepDotCurrent, LANDSCAPE_FILL(THEME_COLOR_PRIMARY),
                LV_STYLE_CONST_BORDER_COLOR(rgb(THEME_COLOR_PRIMARY)),
                LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_TEXT_PRIMARY)));

LANDSCAPE_STYLE(kStepName, LV_STYLE_CONST_TEXT_COLOR(rgb(kStepIdleColor)));
LANDSCAPE_STYLE(kStepNameCurrent, LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_TEXT_PRIMARY)));

LANDSCAPE_STYLE(kInstruction, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kInstructionHeightPx)),
                LV_STYLE_CONST_MARGIN_TOP(UI_PX(kInstructionGapPx)), LV_STYLE_CONST_TEXT_FONT(UI_FONT(24)));

LANDSCAPE_STYLE(kReading, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_MARGIN_TOP(UI_PX(kReadingGapPx)),
                LV_STYLE_CONST_TEXT_ALIGN(LV_TEXT_ALIGN_CENTER), LV_STYLE_CONST_TEXT_COLOR(rgb(kNoteColor)));

// The portrait calibration screen's status colours (CalibrationUIController).
LANDSCAPE_STYLE(kNoiseStatus, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_TEXT_ALIGN(LV_TEXT_ALIGN_CENTER),
                LV_STYLE_CONST_TEXT_FONT(UI_FONT(32)), LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_TEXT_SECONDARY)));
LANDSCAPE_STYLE(kNoiseDetail, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_TEXT_ALIGN(LV_TEXT_ALIGN_CENTER),
                LV_STYLE_CONST_TEXT_COLOR(rgb(kNoteColor)));

LANDSCAPE_STYLE(kTextStrong, LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_TEXT_PRIMARY)));
LANDSCAPE_STYLE(kTextGood, LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_SUCCESS)));
LANDSCAPE_STYLE(kTextWarning, LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_WARNING)));
LANDSCAPE_STYLE(kTextError, LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_ERROR)));

}  // namespace scale_style

#endif  // HW_DISPLAY_NATIVE_LAYOUT
