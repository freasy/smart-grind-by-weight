#include "ui_metrics.h"

#if HW_DISPLAY_NATIVE_LAYOUT

namespace {
int32_t g_extra_width = 0;
bool g_landscape = false;
}  // namespace

void ui_metrics_init(int32_t display_width, int32_t display_height) {
    g_extra_width = display_width > UI_DESIGN_WIDTH_PX ? display_width - UI_DESIGN_WIDTH_PX : 0;
    g_landscape = display_width > display_height;
    LV_LOG_USER("UI metrics: %dx%d, full-width elements +%d px, %s", static_cast<int>(display_width),
                static_cast<int>(display_height), static_cast<int>(g_extra_width),
                g_landscape ? "landscape" : "portrait");
}

int32_t ui_extra_width() {
    return g_extra_width;
}

bool ui_is_landscape() {
    return g_landscape;
}

#endif  // HW_DISPLAY_NATIVE_LAYOUT
