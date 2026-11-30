#include "ui_metrics.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include <cmath>
#include <cstdlib>

namespace {

float g_scale = 1.0f;
bool g_landscape = false;

struct FontChoice {
    int size;
    const lv_font_t* font;
};

// Full fonts (ASCII + the LV_SYMBOL icons) compiled in for the native layout.
const FontChoice kTextFonts[] = {
    {14, &lv_font_montserrat_14},
    {16, &lv_font_montserrat_16},
    {24, &lv_font_montserrat_24},
    {28, &lv_font_montserrat_28},
    {32, &lv_font_montserrat_32},
    {36, &lv_font_montserrat_36},
    {40, &lv_font_montserrat_40},
    {48, &lv_font_montserrat_48},
    {56, &lv_font_montserrat_56},
    {60, &lv_font_montserrat_60},
};

// Big numbers only: the design sizes 56/60 are used for weights, times and
// percentages; above this size they use the 96 px digits font.
constexpr int kBigNumberDesignSize = 56;
constexpr float kDigitsFontMinTargetPx = 78.0f;  // between 60 px and the 96 px digits font

}  // namespace

void ui_metrics_init(int32_t display_width, int32_t display_height) {
    const float scale_x = static_cast<float>(display_width) / UI_DESIGN_WIDTH_PX;
    const float scale_y = static_cast<float>(display_height) / UI_DESIGN_HEIGHT_PX;
    g_scale = scale_x < scale_y ? scale_x : scale_y;
    g_landscape = display_width > display_height;
    LV_LOG_USER("UI metrics: %dx%d, scale %.2f, %s", static_cast<int>(display_width),
                static_cast<int>(display_height), static_cast<double>(g_scale),
                g_landscape ? "landscape" : "portrait");
}

int32_t ui_px(int32_t design_px) {
    return static_cast<int32_t>(lroundf(static_cast<float>(design_px) * g_scale));
}

const lv_font_t* ui_font(int design_size) {
    const float target = static_cast<float>(design_size) * g_scale;
    if (design_size >= kBigNumberDesignSize && target >= kDigitsFontMinTargetPx) {
        return &lv_font_montserrat_96_digits;
    }

    const FontChoice* best = &kTextFonts[0];
    for (const FontChoice& choice : kTextFonts) {
        if (std::fabs(choice.size - target) < std::fabs(best->size - target)) {
            best = &choice;
        }
    }
    return best->font;
}

bool ui_is_landscape() {
    return g_landscape;
}

#endif  // HW_DISPLAY_NATIVE_LAYOUT
