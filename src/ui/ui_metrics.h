#pragma once
#include <lvgl.h>
#include <stdint.h>
#include "../config/constants.h"

//==============================================================================
// UI METRICS: layout sizes for the actual display
//==============================================================================
// The UI is designed for the 280x456 Waveshare screen. On a bigger display
// (HW_DISPLAY_NATIVE_LAYOUT 1, Guition) text, buttons and spacing keep their
// design size; only elements that span the full width stretch with the screen,
// keeping the same margins. Free space stays free for future content.
//   UI_PX(n)          a size, offset, padding or radius (design size everywhere)
//   UI_FONT(n)        the Montserrat font of that design size
//   UI_WIDTH(n)       a full-width element (design width n of the 280 px screen)
//   UI_WIDTH_HALF(n)  one of two side-by-side elements spanning the width
// On the Waveshare all of them are compile-time identities.

#define UI_DESIGN_WIDTH_PX 280
#define UI_DESIGN_HEIGHT_PX 456

#define UI_PX(design_px) (design_px)
#define UI_FONT(design_size) (&lv_font_montserrat_##design_size)

#if HW_DISPLAY_NATIVE_LAYOUT

// Call once before any screen is created.
void ui_metrics_init(int32_t display_width, int32_t display_height);
int32_t ui_extra_width();
bool ui_is_landscape();

#define UI_WIDTH(design_px) ((design_px) + ui_extra_width())
#define UI_WIDTH_HALF(design_px) ((design_px) + ui_extra_width() / 2)
#define UI_IS_LANDSCAPE() ui_is_landscape()

#else

#define UI_WIDTH(design_px) (design_px)
#define UI_WIDTH_HALF(design_px) (design_px)
#define UI_IS_LANDSCAPE() false

#endif  // HW_DISPLAY_NATIVE_LAYOUT
