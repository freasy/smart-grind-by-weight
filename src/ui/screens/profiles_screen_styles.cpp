#include "profiles_screen_styles.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include <cstdint>
#include "landscape_page.h"

namespace profiles_style {
using landscape_page::kTouchSizePx;
using landscape_page::rgb;

namespace {
// Layout of the 800x480 page in real pixels (UI_PX marks them as design sizes).
// The page only exists in landscape, where the panel's short side is the height.
constexpr int32_t kPageHeightPx = HW_PANEL_HEIGHT_PX;
constexpr int32_t kBodyHeightPx = kPageHeightPx - landscape_page::kTopBarHeightPx;

// Top bar
constexpr int32_t kBackButtonPadHorPx = 8;
constexpr int32_t kBackButtonGapPx = 10;        // to the title
constexpr int32_t kPrimaryButtonWidthPx = 104;  // as the settings page's Done
constexpr int32_t kLimitNoteGapPx = 12;         // to "+ Add"

// List: one row per profile, all of them without scrolling.
constexpr int32_t kListWidthPx = 290;
constexpr int32_t kRowWidthPx = kListWidthPx - landscape_page::kSeparatorWidthPx;  // inside the list's right separator
constexpr int32_t kRowHeightPx = 48;
constexpr int32_t kRowPadHorPx = 12;
constexpr int32_t kRowGapPx = 8;
constexpr int32_t kRowSeparatorWidthPx = 1;
static_assert(USER_PROFILE_MAX_COUNT * kRowHeightPx <= kBodyHeightPx,
              "every profile row fits the list without scrolling");

// The row being edited: a red left edge, drawn as the first part of a hard-stop
// background gradient (gradient stops are 1/256 of the row width). A left border
// would replace the row's bottom separator: an object has one border colour.
constexpr int32_t kEditingEdgePx = 4;
constexpr uint8_t kEditingEdgeStop = (kEditingEdgePx * 256 + kRowWidthPx - 1) / kRowWidthPx;
static_assert((kEditingEdgeStop * kRowWidthPx) / 256 == kEditingEdgePx, "the red edge is kEditingEdgePx wide");
static_assert(LV_GRADIENT_MAX_STOPS >= 2, "the editing row's edge needs a two-stop gradient");

// Editor (the rest of the width: 800 - 290 - 2 x 16 = 478 px; a block's value gets 478 - 2 x 12 - 2 x 76 = 302 px)
constexpr int32_t kEditorPadHorPx = 16;
constexpr int32_t kEditorPadVerPx = 12;
constexpr int32_t kEditorGapPx = 12;
constexpr int32_t kNameRowHeightPx = 52;
constexpr int32_t kRenameButtonWidthPx = 150;
constexpr int32_t kEditorButtonHeightPx = 48;  // Rename and Delete
constexpr int32_t kStepperHeightPx = 112;
constexpr int32_t kStepperPadHorPx = 12;
constexpr int32_t kStepperRadiusPx = 14;
constexpr int32_t kStepperBorderPx = 1;
constexpr int32_t kStepButtonSizePx = 76;
constexpr int32_t kValueGapPx = 2;
constexpr int32_t kCaptionLineHeightPx = 18;  // Montserrat 16
constexpr int32_t kValueLineHeightPx = 61;    // Montserrat 56
constexpr int32_t kDeleteButtonWidthPx = 140;
constexpr int32_t kDeleteBorderPx = 2;
constexpr int32_t kCaptionLetterSpacePx = 1;
constexpr int32_t kHintHeightPx = 18;  // "Weight needs a load cell." (Montserrat 16), time-only mode
// Name row, two blocks, the hint and the footer (the tallest case: time-only mode).
constexpr int32_t kEditorHeightPx = 2 * kEditorPadVerPx + kNameRowHeightPx + 2 * kStepperHeightPx + kHintHeightPx +
                                    kEditorButtonHeightPx + 4 * kEditorGapPx;
static_assert(kEditorHeightPx <= kBodyHeightPx, "the editor fits below the top bar");
static_assert(kStepButtonSizePx <= kStepperHeightPx, "the - and + buttons fit their block");
static_assert(kCaptionLineHeightPx + kValueGapPx + kValueLineHeightPx <= kStepperHeightPx, "the value fits its block");

// Name keyboard
constexpr int32_t kKeyboardPadVerPx = 10;
constexpr int32_t kKeyboardPadHorPx = 14;
constexpr int32_t kKeyboardGapPx = 10;
constexpr int32_t kNameFieldHeightPx = 58;
constexpr int32_t kNameFieldBorderPx = 2;
constexpr int32_t kNameFieldRadiusPx = 12;
constexpr int32_t kNameFieldPadHorPx = 14;
constexpr int32_t kNameFieldLineHeightPx = 30;  // Montserrat 28
constexpr int32_t kNameFieldPadVerPx = (kNameFieldHeightPx - 2 * kNameFieldBorderPx - kNameFieldLineHeightPx) / 2;
constexpr int32_t kCursorWidthPx = 2;
constexpr int32_t kKeyRowCount = 5;  // numbers, QWERTY, ASDF, shift row, space
constexpr int32_t kKeyHeightPx = 58;
constexpr int32_t kKeyGapPx = 6;
constexpr int32_t kKeyRadiusPx = 8;
constexpr int32_t kKeysHeightPx = kKeyRowCount * kKeyHeightPx + (kKeyRowCount - 1) * kKeyGapPx;
static_assert(landscape_page::kTopBarHeightPx + 2 * kKeyboardPadVerPx + kNameFieldHeightPx + kKeyboardGapPx +
                      kKeysHeightPx <=
                  kPageHeightPx,
              "the keyboard fits the screen");

constexpr uint32_t kRowSeparatorColor = 0x1C1C1C;
constexpr uint32_t kRowPressedColor = 0x262626;
constexpr uint32_t kRowEditingColor = 0x1E1E1E;
constexpr uint32_t kStepperColor = 0x111111;
constexpr uint32_t kStepperBorderColor = 0x2C2C2C;
constexpr uint32_t kNoteColor = 0x888888;
constexpr uint32_t kKeyColor = 0x333333;

// Red up to the edge stop, the row colour from there (both stops at the same place: a hard edge).
constexpr lv_grad_dsc_t kEditingFill = {{{rgb(THEME_COLOR_PRIMARY), LV_OPA_COVER, kEditingEdgeStop},
                                         {rgb(kRowEditingColor), LV_OPA_COVER, kEditingEdgeStop}},
                                        2,
                                        LV_GRAD_DIR_HOR,
                                        LV_GRAD_EXTEND_PAD,
                                        {},
                                        nullptr};
}  // namespace

// ---- Page containers --------------------------------------------------------

LANDSCAPE_STYLE(kBody, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_FLEX_GROW(1),
                LANDSCAPE_FLEX(LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START));

LANDSCAPE_STYLE(kList, LV_STYLE_CONST_WIDTH(UI_PX(kListWidthPx)), LV_STYLE_CONST_HEIGHT(LV_PCT(100)),
                LANDSCAPE_FLEX_COLUMN(LV_FLEX_ALIGN_START), LANDSCAPE_SEPARATOR(LV_BORDER_SIDE_RIGHT));

// The row's text look is the targets label's ("18.0g • 10.0s"); the name has its own.
LANDSCAPE_STYLE(kRow, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kRowHeightPx)),
                LANDSCAPE_FLEX_ROW(LV_FLEX_ALIGN_START), LANDSCAPE_PAD(0, 0, kRowPadHorPx, kRowPadHorPx),
                LV_STYLE_CONST_PAD_COLUMN(UI_PX(kRowGapPx)),
                LANDSCAPE_BORDER(LV_BORDER_SIDE_BOTTOM, kRowSeparatorWidthPx, kRowSeparatorColor),
                LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_SECONDARY)));
LANDSCAPE_STYLE(kRowPressed, LANDSCAPE_FILL(kRowPressedColor));
// The gradient wins over kRowPressed's colour: pressing the row being edited keeps its look.
LANDSCAPE_STYLE(kRowEditing, LV_STYLE_CONST_BG_OPA(LV_OPA_COVER), LV_STYLE_CONST_BG_GRAD(&kEditingFill));

LANDSCAPE_STYLE(kEditor, LV_STYLE_CONST_FLEX_GROW(1), LV_STYLE_CONST_HEIGHT(LV_PCT(100)),
                LANDSCAPE_PAD(kEditorPadVerPx, kEditorPadVerPx, kEditorPadHorPx, kEditorPadHorPx),
                LANDSCAPE_FLEX_COLUMN(LV_FLEX_ALIGN_START), LV_STYLE_CONST_PAD_ROW(UI_PX(kEditorGapPx)));

LANDSCAPE_STYLE(kNameRow, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kNameRowHeightPx)),
                LANDSCAPE_FLEX_ROW(LV_FLEX_ALIGN_START), LV_STYLE_CONST_PAD_COLUMN(UI_PX(kEditorGapPx)));

LANDSCAPE_STYLE(kStepper, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kStepperHeightPx)),
                LANDSCAPE_FLEX_ROW(LV_FLEX_ALIGN_SPACE_BETWEEN),
                LANDSCAPE_PAD(0, 0, kStepperPadHorPx, kStepperPadHorPx), LANDSCAPE_FILL(kStepperColor),
                LV_STYLE_CONST_RADIUS(UI_PX(kStepperRadiusPx)),
                LANDSCAPE_BORDER(LV_BORDER_SIDE_FULL, kStepperBorderPx, kStepperBorderColor));

LANDSCAPE_STYLE(kStepperValue, LV_STYLE_CONST_FLEX_GROW(1), LV_STYLE_CONST_HEIGHT(LV_SIZE_CONTENT),
                LANDSCAPE_FLEX_COLUMN(LV_FLEX_ALIGN_CENTER), LV_STYLE_CONST_PAD_ROW(UI_PX(kValueGapPx)));

LANDSCAPE_STYLE(kFooter, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(LV_SIZE_CONTENT),
                LANDSCAPE_FLEX_ROW(LV_FLEX_ALIGN_SPACE_BETWEEN));

// ---- Buttons ----------------------------------------------------------------

LANDSCAPE_STYLE(kBackButton, LV_STYLE_CONST_WIDTH(LV_SIZE_CONTENT), LV_STYLE_CONST_HEIGHT(UI_PX(kTouchSizePx)),
                LV_STYLE_CONST_BG_OPA(LV_OPA_TRANSP), LV_STYLE_CONST_BORDER_WIDTH(0),
                LV_STYLE_CONST_PAD_LEFT(UI_PX(kBackButtonPadHorPx)),
                LV_STYLE_CONST_PAD_RIGHT(UI_PX(kBackButtonPadHorPx)),
                LV_STYLE_CONST_MARGIN_RIGHT(UI_PX(kBackButtonGapPx)),
                LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_SECONDARY)));

LANDSCAPE_STYLE(kPrimaryButton, LV_STYLE_CONST_WIDTH(UI_PX(kPrimaryButtonWidthPx)),
                LV_STYLE_CONST_HEIGHT(UI_PX(kTouchSizePx)), LV_STYLE_CONST_BG_COLOR(rgb(THEME_COLOR_PRIMARY)),
                LV_STYLE_CONST_BORDER_COLOR(rgb(THEME_COLOR_PRIMARY)), LV_STYLE_CONST_TEXT_FONT(UI_FONT(24)));

LANDSCAPE_STYLE(kRenameButton, LV_STYLE_CONST_WIDTH(UI_PX(kRenameButtonWidthPx)),
                LV_STYLE_CONST_HEIGHT(UI_PX(kEditorButtonHeightPx)));

LANDSCAPE_STYLE(kStepButton, LV_STYLE_CONST_WIDTH(UI_PX(kStepButtonSizePx)),
                LV_STYLE_CONST_HEIGHT(UI_PX(kStepButtonSizePx)), LV_STYLE_CONST_RADIUS(UI_PX(kStepperRadiusPx)),
                LV_STYLE_CONST_BG_COLOR(rgb(THEME_COLOR_PRIMARY)),
                LV_STYLE_CONST_BORDER_COLOR(rgb(THEME_COLOR_PRIMARY)), LV_STYLE_CONST_TEXT_FONT(UI_FONT(32)));

LANDSCAPE_STYLE(kDeleteButton, LV_STYLE_CONST_WIDTH(UI_PX(kDeleteButtonWidthPx)),
                LV_STYLE_CONST_HEIGHT(UI_PX(kEditorButtonHeightPx)), LV_STYLE_CONST_BG_OPA(LV_OPA_TRANSP),
                LANDSCAPE_BORDER(LV_BORDER_SIDE_FULL, kDeleteBorderPx, THEME_COLOR_ERROR),
                LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_ERROR)));

// ---- Labels -----------------------------------------------------------------

LANDSCAPE_STYLE(kRowName, LV_STYLE_CONST_FLEX_GROW(1), LV_STYLE_CONST_TEXT_FONT(UI_FONT(24)),
                LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_TEXT_PRIMARY)));
LANDSCAPE_STYLE(kRowNameActive, LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_ACCENT)));

LANDSCAPE_STYLE(kEditorName, LV_STYLE_CONST_FLEX_GROW(1), LV_STYLE_CONST_TEXT_FONT(UI_FONT(32)));

LANDSCAPE_STYLE(kValueCaption, LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_SECONDARY)),
                LV_STYLE_CONST_TEXT_LETTER_SPACE(UI_PX(kCaptionLetterSpacePx)));
// The large-value font of the other screens (EDIT, dashboard, calibration):
// already in flash, where Montserrat 48 would add ~100 KB for this label alone.
LANDSCAPE_STYLE(kValue, LV_STYLE_CONST_TEXT_FONT(UI_FONT(56)));

LANDSCAPE_STYLE(kNote, LV_STYLE_CONST_TEXT_COLOR(rgb(kNoteColor)));
LANDSCAPE_STYLE(kLimitNote, LV_STYLE_CONST_TEXT_COLOR(rgb(kNoteColor)),
                LV_STYLE_CONST_MARGIN_RIGHT(UI_PX(kLimitNoteGapPx)));

// ---- Name keyboard ----------------------------------------------------------

// Opaque, so nothing of the page below it is drawn.
LANDSCAPE_STYLE(kKeyboardPage, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(LV_PCT(100)),
                LANDSCAPE_FILL(THEME_COLOR_BACKGROUND), LANDSCAPE_FLEX_COLUMN(LV_FLEX_ALIGN_START));

LANDSCAPE_STYLE(kKeyboardBody, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_FLEX_GROW(1),
                LANDSCAPE_PAD(kKeyboardPadVerPx, kKeyboardPadVerPx, kKeyboardPadHorPx, kKeyboardPadHorPx),
                LANDSCAPE_FLEX_COLUMN(LV_FLEX_ALIGN_START), LV_STYLE_CONST_PAD_ROW(UI_PX(kKeyboardGapPx)));

LANDSCAPE_STYLE(kNameField, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kNameFieldHeightPx)),
                LV_STYLE_CONST_RADIUS(UI_PX(kNameFieldRadiusPx)), LV_STYLE_CONST_BG_OPA(LV_OPA_TRANSP),
                LANDSCAPE_BORDER(LV_BORDER_SIDE_FULL, kNameFieldBorderPx, THEME_COLOR_ACCENT),
                LANDSCAPE_PAD(kNameFieldPadVerPx, kNameFieldPadVerPx, kNameFieldPadHorPx, kNameFieldPadHorPx),
                LV_STYLE_CONST_SHADOW_WIDTH(0), LV_STYLE_CONST_TEXT_FONT(UI_FONT(28)),
                LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_TEXT_PRIMARY)));
LANDSCAPE_STYLE(kNameFieldError, LV_STYLE_CONST_BORDER_COLOR(rgb(THEME_COLOR_ERROR)));

// Always visible: the field is never focused, so the theme's blinking cursor does not apply.
LANDSCAPE_STYLE(kNameCursor, LV_STYLE_CONST_BG_OPA(LV_OPA_TRANSP),
                LANDSCAPE_BORDER(LV_BORDER_SIDE_LEFT, kCursorWidthPx, THEME_COLOR_TEXT_PRIMARY));

LANDSCAPE_STYLE(kKeys, LV_STYLE_CONST_WIDTH(LV_PCT(100)), LV_STYLE_CONST_HEIGHT(UI_PX(kKeysHeightPx)),
                LV_STYLE_CONST_PAD_ROW(UI_PX(kKeyGapPx)), LV_STYLE_CONST_PAD_COLUMN(UI_PX(kKeyGapPx)));
LANDSCAPE_STYLE(kKey, LANDSCAPE_FILL(kKeyColor), LV_STYLE_CONST_RADIUS(UI_PX(kKeyRadiusPx)),
                LV_STYLE_CONST_BORDER_WIDTH(0), LV_STYLE_CONST_SHADOW_WIDTH(0), LANDSCAPE_PAD(0, 0, 0, 0),
                LV_STYLE_CONST_TEXT_FONT(UI_FONT(24)), LV_STYLE_CONST_TEXT_COLOR(rgb(THEME_COLOR_TEXT_PRIMARY)));
LANDSCAPE_STYLE(kKeyActive, LV_STYLE_CONST_BG_COLOR(rgb(THEME_COLOR_ACCENT)));

}  // namespace profiles_style

#endif  // HW_DISPLAY_NATIVE_LAYOUT
