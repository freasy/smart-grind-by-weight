#pragma once
#include <lvgl.h>
#include <stdint.h>
#include "../config/constants.h"

//==============================================================================
// UI METRICS: layout sizes for the actual display
//==============================================================================
// Layout sizes and fonts in the UI code are written for the 280x456 Waveshare
// screen. Wrap them so they fit the display the firmware runs on:
//   UI_PX(260)    a size, offset, padding or radius in pixels
//   UI_FONT(24)   the Montserrat font of that design size
//
// Fixed layout (HW_DISPLAY_NATIVE_LAYOUT 0, Waveshare): both are compile-time
// identities, so the hand-tuned 280x456 layout compiles exactly as written.
// Native layout (Guition): sizes scale at runtime from the display size
// (portrait 480x800 = x1.71, landscape 800x480 = x1.05) and fonts map to the
// nearest compiled size. LV_PCT() and LV_SIZE_CONTENT values must not be wrapped.

// Design size of the layout written in the UI code
#define UI_DESIGN_WIDTH_PX 280
#define UI_DESIGN_HEIGHT_PX 456

#if HW_DISPLAY_NATIVE_LAYOUT

// Call once before any screen is created.
void ui_metrics_init(int32_t display_width, int32_t display_height);
int32_t ui_px(int32_t design_px);
const lv_font_t* ui_font(int design_size);
bool ui_is_landscape();

#define UI_PX(design_px) ui_px(design_px)
#define UI_FONT(design_size) ui_font(design_size)
#define UI_IS_LANDSCAPE() ui_is_landscape()

#else

#define UI_PX(design_px) (design_px)
#define UI_FONT(design_size) (&lv_font_montserrat_##design_size)
#define UI_IS_LANDSCAPE() false

#endif  // HW_DISPLAY_NATIVE_LAYOUT
