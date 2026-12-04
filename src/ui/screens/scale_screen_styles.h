#pragma once
#include <lvgl.h>
#include "../../config/constants.h"

#if HW_DISPLAY_NATIVE_LAYOUT

// The look of the landscape Scale page (ScaleScreen) as shared, constant LVGL
// styles (why constant: landscape_page.h). The generic ones (plain container,
// root, top bar, page and back button, title, unavailable, the known-weight
// stepper, value caption and large value) are in landscape_page.h; these are
// the page's own.
namespace scale_style {

// ---- Page containers (each on top of landscape_page::kPlain) ----
extern const lv_style_t kBody;         // below the top bar: scale column | calibration panel
extern const lv_style_t kScaleColumn;  // left: live weight, TARE, health rows
extern const lv_style_t kHealthRow;    // name left, value right, thin line below
extern const lv_style_t kPanel;        // right: the rest panel or the running calibration (one shows)
extern const lv_style_t kFill;         // takes the free height of a panel (pushes the buttons down)
extern const lv_style_t kStepBar;      // 1 Empty - 2 Known weight - 3 Settle - 4 Done
extern const lv_style_t kStepLine;     // the short line between two steps
extern const lv_style_t kStepperGap;   // with landscape_page::kStepper: the known weight's distance to the instruction
extern const lv_style_t kCard;         // noise check, result: the stepper's box and place, lines stacked in the centre
extern const lv_style_t kActionRow;    // Cancel + the step's action

// ---- Buttons (each on top of landscape_page::kPageButton) ----
extern const lv_style_t kTareButton;    // red, full column width
extern const lv_style_t kStartButton;   // red, full panel width, where the action row sits
extern const lv_style_t kCancelButton;  // ghost: outline only
extern const lv_style_t kActionButton;  // red, twice Cancel's width (all of it when Cancel is hidden)

// ---- Labels ----
extern const lv_style_t kLiveWeight;   // the scale's weight (Montserrat 56), below its caption
extern const lv_style_t kHealthValue;  // right side of a health row
extern const lv_style_t kHeading;      // "Calibrate the scale"
extern const lv_style_t kExplanation;  // two lines below the heading
extern const lv_style_t kStepDot;          // the step's number in a ring
extern const lv_style_t kStepDotDone;      // ScaleScreen's done-step state: green, with a tick
extern const lv_style_t kStepDotCurrent;   // ScaleScreen's current-step state: red
extern const lv_style_t kStepName;
extern const lv_style_t kStepNameCurrent;  // current-step state: white
extern const lv_style_t kInstruction;  // what to do in this step (up to two lines)
extern const lv_style_t kReading;      // "Reading <raw ADC>" below the known-weight stepper
extern const lv_style_t kNoiseStatus;  // "Checking...", "Stable (3s)", "OK", "Too noisy"
extern const lv_style_t kNoiseDetail;  // "Std dev <g>"

// Text colours of value labels, each for one of ScaleScreen's tone states.
extern const lv_style_t kTextStrong;   // white
extern const lv_style_t kTextGood;     // green
extern const lv_style_t kTextWarning;  // orange
extern const lv_style_t kTextError;    // red

}  // namespace scale_style

#endif  // HW_DISPLAY_NATIVE_LAYOUT
