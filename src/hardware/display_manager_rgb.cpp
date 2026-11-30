#include "../config/constants.h"

#if defined(HW_BOARD_GUITION_JC8048W550)

// Display backend for the Guition JC8048W550: 800x480 RGB-parallel panel with
// the framebuffer in PSRAM. LVGL keeps the 280x456 logical resolution of the
// Waveshare UI; every flush and touch point is shifted by the viewport offset
// so the UI is drawn centered on the panel.

#include "display_manager.h"
#include "../config/logging.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <cmath>

DisplayManager* g_display_manager = nullptr;

namespace {
constexpr size_t kDrawBufferRows = 40;  // 280 * 40 * 2 = 22,400 bytes (same as Waveshare)
constexpr uint32_t kBacklightMaxDuty = (1u << HW_BACKLIGHT_PWM_RESOLUTION_BITS) - 1u;

uint32_t brightness_to_duty(float brightness) {
    const float perceptual = powf(brightness, HW_BACKLIGHT_GAMMA);
    return static_cast<uint32_t>(lroundf(perceptual * static_cast<float>(kBacklightMaxDuty)));
}

bool is_inside_viewport(int32_t panel_x, int32_t panel_y) {
    return panel_x >= HW_DISPLAY_VIEWPORT_OFFSET_X_PX &&
           panel_x < HW_DISPLAY_VIEWPORT_OFFSET_X_PX + HW_DISPLAY_WIDTH_PX &&
           panel_y >= HW_DISPLAY_VIEWPORT_OFFSET_Y_PX &&
           panel_y < HW_DISPLAY_VIEWPORT_OFFSET_Y_PX + HW_DISPLAY_HEIGHT_PX;
}
}  // namespace

void DisplayManager::init() {
    g_display_manager = this;

    rgb_panel = new Arduino_ESP32RGBPanel(
        HW_RGB_PIN_DE, HW_RGB_PIN_VSYNC, HW_RGB_PIN_HSYNC, HW_RGB_PIN_PCLK,
        HW_RGB_PIN_R0, HW_RGB_PIN_R1, HW_RGB_PIN_R2, HW_RGB_PIN_R3, HW_RGB_PIN_R4,
        HW_RGB_PIN_G0, HW_RGB_PIN_G1, HW_RGB_PIN_G2, HW_RGB_PIN_G3, HW_RGB_PIN_G4, HW_RGB_PIN_G5,
        HW_RGB_PIN_B0, HW_RGB_PIN_B1, HW_RGB_PIN_B2, HW_RGB_PIN_B3, HW_RGB_PIN_B4,
        HW_RGB_HSYNC_POLARITY, HW_RGB_HSYNC_FRONT_PORCH, HW_RGB_HSYNC_PULSE_WIDTH, HW_RGB_HSYNC_BACK_PORCH,
        HW_RGB_VSYNC_POLARITY, HW_RGB_VSYNC_FRONT_PORCH, HW_RGB_VSYNC_PULSE_WIDTH, HW_RGB_VSYNC_BACK_PORCH,
        HW_RGB_PCLK_ACTIVE_NEG, HW_RGB_PCLK_HZ, false /* useBigEndian */,
        0 /* de_idle_high */, 0 /* pclk_idle_high */, HW_RGB_BOUNCE_BUFFER_PX);

    gfx_device = new Arduino_RGB_Display(HW_PANEL_WIDTH_PX, HW_PANEL_HEIGHT_PX, rgb_panel,
                                         0 /* rotation */, true /* auto_flush */);

    if (!gfx_device->begin()) {
        LOG_BLE("[DISPLAY] ERROR: RGB panel init failed\n");
        return;
    }

    // Paint the whole panel once; LVGL only ever redraws the centered viewport.
    gfx_device->fillScreen(RGB565_BLACK);

    backlight_ready = ledcAttach(HW_BACKLIGHT_PIN, HW_BACKLIGHT_PWM_FREQ_HZ, HW_BACKLIGHT_PWM_RESOLUTION_BITS);
    if (!backlight_ready) {
        LOG_BLE("[DISPLAY] ERROR: Backlight PWM attach failed on GPIO%d\n", HW_BACKLIGHT_PIN);
    }

    lv_init();
    lv_tick_set_cb(millis_cb);

    screen_width = HW_DISPLAY_WIDTH_PX;
    screen_height = HW_DISPLAY_HEIGHT_PX;
    buffer_size = screen_width * kDrawBufferRows * sizeof(uint16_t);

    draw_buffer = static_cast<lv_color_t*>(
        heap_caps_aligned_alloc(LV_DRAW_BUF_ALIGN, buffer_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    if (!draw_buffer) {
        draw_buffer = static_cast<lv_color_t*>(
            heap_caps_aligned_alloc(LV_DRAW_BUF_ALIGN, buffer_size, MALLOC_CAP_8BIT));
    }
    if (!draw_buffer) {
        LOG_BLE("[DISPLAY] ERROR: Failed to allocate LVGL draw buffer\n");
        return;
    }

    lvgl_display = lv_display_create(screen_width, screen_height);
    lv_display_set_flush_cb(lvgl_display, display_flush_cb);
    lv_display_set_buffers(lvgl_display, draw_buffer, NULL, buffer_size, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_add_event_cb(lvgl_display, display_rounder_cb, LV_EVENT_INVALIDATE_AREA, NULL);

    touch_driver.init();
    lvgl_input = lv_indev_create();
    lv_indev_set_type(lvgl_input, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(lvgl_input, touchpad_read_cb);

    initialized = true;
    LOG_BLE("[DISPLAY] Guition JC8048W550 ready: %dx%d UI centered on %dx%d panel, "
            "internal heap %u KB free (largest block %u KB)\n",
            HW_DISPLAY_WIDTH_PX, HW_DISPLAY_HEIGHT_PX, HW_PANEL_WIDTH_PX, HW_PANEL_HEIGHT_PX,
            static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
            static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024));
}

void DisplayManager::update() {
    if (!initialized) return;

    touch_driver.update();
    lv_timer_handler();
}

// Round every redraw area to an even pixel width. An even-width RGB565 row is a
// multiple of 4 bytes, so LVGL never pads rows and its LV_COLOR_16_SWAP pass
// (which swaps w*h contiguous pixels) covers every pixel. Narrower than the
// Waveshare's full-width rows, which keeps PSRAM traffic down.
static_assert(4 % LV_DRAW_BUF_STRIDE_ALIGN == 0,
              "even-width RGB565 rows (multiple of 4 bytes) must need no stride padding");
static_assert(HW_DISPLAY_WIDTH_PX % 2 == 0, "even-width rounding needs an even UI width");

void DisplayManager::display_rounder_cb(lv_event_t* e) {
    lv_area_t* area = static_cast<lv_area_t*>(lv_event_get_param(e));

    area->x1 &= ~1;  // down to even
    area->x2 |= 1;   // up to odd (UI width is even, so x2 stays inside the view)
}

void DisplayManager::display_flush_cb(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map) {
    if (!g_display_manager || !g_display_manager->gfx_device) {
        lv_display_flush_ready(disp);
        return;
    }

    const int16_t panel_x = static_cast<int16_t>(area->x1 + HW_DISPLAY_VIEWPORT_OFFSET_X_PX);
    const int16_t panel_y = static_cast<int16_t>(area->y1 + HW_DISPLAY_VIEWPORT_OFFSET_Y_PX);
    const int16_t w = static_cast<int16_t>(lv_area_get_width(area));
    const int16_t h = static_cast<int16_t>(lv_area_get_height(area));
    uint16_t* pixels = reinterpret_cast<uint16_t*>(px_map);

    // LV_COLOR_16_SWAP makes LVGL hand over big-endian RGB565 (same as on the
    // Waveshare); the framebuffer is native little-endian.
    if (LV_COLOR_16_SWAP) {
        g_display_manager->gfx_device->draw16bitBeRGBBitmap(panel_x, panel_y, pixels, w, h);
    } else {
        g_display_manager->gfx_device->draw16bitRGBBitmap(panel_x, panel_y, pixels, w, h);
    }

    lv_display_flush_ready(disp);
}

void DisplayManager::touchpad_read_cb(lv_indev_t* indev, lv_indev_data_t* data) {
    if (!g_display_manager) return;

    const TouchData touch = g_display_manager->touch_driver.get_touch_data();
    const int32_t panel_x = touch.x;
    const int32_t panel_y = touch.y;

    // Touches on the black bars around the UI are ignored (read as released).
    if (touch.pressed && is_inside_viewport(panel_x, panel_y)) {
        data->state = LV_INDEV_STATE_PRESSED;
        data->point.x = panel_x - HW_DISPLAY_VIEWPORT_OFFSET_X_PX;
        data->point.y = panel_y - HW_DISPLAY_VIEWPORT_OFFSET_Y_PX;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

uint32_t DisplayManager::millis_cb() {
    return millis();
}

void DisplayManager::set_brightness(float brightness) {
    if (!initialized || !backlight_ready) return;

    // Clamp brightness to valid hardware range [0.0, 1.0]
    if (brightness < 0.0f) brightness = 0.0f;
    if (brightness > 1.0f) brightness = 1.0f;

    if (!ledcWrite(HW_BACKLIGHT_PIN, brightness_to_duty(brightness))) {
        LOG_BLE("[DISPLAY] ERROR: Backlight PWM write failed\n");
    }
}

#endif  // HW_BOARD_GUITION_JC8048W550
