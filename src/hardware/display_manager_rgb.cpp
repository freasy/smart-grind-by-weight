#include "../config/constants.h"

#if defined(HW_BOARD_GUITION_JC8048W550)

// Display backend for the Guition JC8048W550: 800x480 RGB-parallel panel,
// double-buffered in PSRAM by RgbPanelDriver (tear-free). LVGL renders at the
// panel's native resolution for the saved mounting: 800x480 landscape or
// 480x800 portrait; RgbPanelDriver turns portrait frames and maps touch back.
// The resolution is fixed at boot: a change between portrait and landscape
// needs a restart, a 180° flip is applied live.

#include "display_manager.h"
#include "../config/logging.h"
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <cmath>

DisplayManager* g_display_manager = nullptr;

namespace {
constexpr uint32_t kBacklightMaxDuty = (1u << HW_BACKLIGHT_PWM_RESOLUTION_BITS) - 1u;

uint32_t brightness_to_duty(float brightness) {
    const float perceptual = powf(brightness, HW_BACKLIGHT_GAMMA);
    return static_cast<uint32_t>(lroundf(perceptual * static_cast<float>(kBacklightMaxDuty)));
}

// True while LVGL renders a frame. LVGL also sends LV_EVENT_INVALIDATE_AREA
// during rendering, with a made-up probe area to size its draw buffer
// (get_max_row() in lv_refr.c); only areas reported outside rendering are
// real invalidations of the next frame.
bool lvgl_rendering = false;

void render_state_cb(lv_event_t* e) {
    lvgl_rendering = lv_event_get_code(e) == LV_EVENT_RENDER_START;
}

}  // namespace

void DisplayManager::init() {
    g_display_manager = this;

    // Keep LVGL's many small allocations out of internal RAM (see board header).
    heap_caps_malloc_extmem_enable(HW_MALLOC_INTERNAL_BELOW_BYTES);

    gfx_device = nullptr;  // Arduino_GFX is not used on this board

    // The mounting decides the LVGL resolution, so it is read before the display exists.
#if HW_DISPLAY_SUPPORTS_ORIENTATION
    rgb_panel.set_orientation(load_saved_display_orientation());
#endif
    if (!rgb_panel.init()) {
        LOG_BLE("[DISPLAY] ERROR: RGB panel init failed - display disabled\n");
        return;
    }

    backlight_ready = ledcAttach(HW_BACKLIGHT_PIN, HW_BACKLIGHT_PWM_FREQ_HZ, HW_BACKLIGHT_PWM_RESOLUTION_BITS);
    if (!backlight_ready) {
        LOG_BLE("[DISPLAY] ERROR: Backlight PWM attach failed on GPIO%d\n", HW_BACKLIGHT_PIN);
    }

    // Below full brightness the backlight driver is switched on and off at the
    // PWM frequency, and every switch-on draws a current spike. A weak 5 V supply
    // (the DRI0042's 500 mA regulator) sags on those spikes and the chip resets,
    // and a saved dimmed brightness would then reset it again at every boot.
    // After a brownout reset the backlight therefore stays fully on (steady, no
    // switching) for this session; the saved values apply again at the next
    // normal start.
    backlight_held_full = (esp_reset_reason() == ESP_RST_BROWNOUT) || (DEBUG_SIMULATE_BROWNOUT_BOOT != 0);
    if (backlight_held_full) {
        LOG_BLE("[DISPLAY] Last reset was a brownout: backlight held at 100%% for this session\n");
    }

    lv_init();
    lv_tick_set_cb(millis_cb);

    screen_width = rgb_panel.ui_width();
    screen_height = rgb_panel.ui_height();
    // Same byte budget in every orientation (23 rows portrait, 14 rows landscape).
    buffer_size = HW_DISPLAY_DRAW_BUFFER_BYTES;

    // Render in internal RAM: LVGL's blending read-modify-writes the draw buffer,
    // and doing that in PSRAM competes with the panel's PSRAM scan-out.
    draw_buffer = static_cast<lv_color_t*>(
        heap_caps_aligned_alloc(LV_DRAW_BUF_ALIGN, buffer_size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    if (!draw_buffer) {
        LOG_BLE("[DISPLAY] WARNING: LVGL draw buffer not in internal RAM, using PSRAM\n");
        draw_buffer = static_cast<lv_color_t*>(
            heap_caps_aligned_alloc(LV_DRAW_BUF_ALIGN, buffer_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    }
    if (!draw_buffer) {
        LOG_BLE("[DISPLAY] ERROR: Failed to allocate LVGL draw buffer\n");
        return;
    }

    lvgl_display = lv_display_create(screen_width, screen_height);
    lv_display_set_flush_cb(lvgl_display, display_flush_cb);
    lv_display_set_buffers(lvgl_display, draw_buffer, NULL, buffer_size, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_add_event_cb(lvgl_display, display_rounder_cb, LV_EVENT_INVALIDATE_AREA, NULL);
    lv_display_add_event_cb(lvgl_display, render_state_cb, LV_EVENT_RENDER_START, NULL);
    lv_display_add_event_cb(lvgl_display, render_state_cb, LV_EVENT_RENDER_READY, NULL);

    touch_driver.init();
    lvgl_input = lv_indev_create();
    lv_indev_set_type(lvgl_input, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(lvgl_input, touchpad_read_cb);

    initialized = true;
    LOG_BLE("[DISPLAY] Guition JC8048W550 ready: %ux%u UI (orientation %u), "
            "internal heap %u KB free (largest block %u KB)\n",
            static_cast<unsigned>(screen_width), static_cast<unsigned>(screen_height),
            static_cast<unsigned>(rgb_panel.get_orientation()),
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
static_assert(HW_PANEL_WIDTH_PX % 2 == 0 && HW_PANEL_HEIGHT_PX % 2 == 0,
              "even-width rounding needs an even UI width in both orientations");
static_assert(HW_DISPLAY_DRAW_BUFFER_BYTES >= HW_PANEL_WIDTH_PX * 2 * 8,
              "draw buffer must hold several full rows in landscape");

void DisplayManager::display_rounder_cb(lv_event_t* e) {
    lv_area_t* area = static_cast<lv_area_t*>(lv_event_get_param(e));

    area->x1 &= ~1;  // down to even
    area->x2 |= 1;   // up to odd (UI width is even, so x2 stays inside the view)

    // LVGL redraws every area it reports here in the next frame (the probe
    // areas sent while rendering still need the rounding, but are no redraws).
    if (g_display_manager && !lvgl_rendering) {
        g_display_manager->rgb_panel.add_upcoming_coverage(area->x1, area->y1, area->x2, area->y2);
    }
}

void DisplayManager::display_flush_cb(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map) {
    if (!g_display_manager || !g_display_manager->rgb_panel.is_ready()) {
        lv_display_flush_ready(disp);
        return;
    }

    RgbPanelDriver& panel = g_display_manager->rgb_panel;

    // Rows are packed (even-width rounder). LV_COLOR_16_SWAP makes LVGL hand
    // over big-endian RGB565 (same as on the Waveshare); the framebuffer is
    // native little-endian, so the panel driver swaps on the way in.
    panel.write_ui_area(area->x1, area->y1, lv_area_get_width(area), lv_area_get_height(area),
                        reinterpret_cast<const uint16_t*>(px_map), LV_COLOR_16_SWAP != 0);

    // The last chunk of a frame: schedule the finished back buffer for scan-out.
    if (lv_display_flush_is_last(disp)) {
        panel.present();
    }

    lv_display_flush_ready(disp);
}

void DisplayManager::touchpad_read_cb(lv_indev_t* indev, lv_indev_data_t* data) {
    if (!g_display_manager) return;

    const TouchData touch = g_display_manager->touch_driver.get_touch_data();
    int32_t ui_x = 0;
    int32_t ui_y = 0;

    if (touch.pressed && g_display_manager->rgb_panel.ui_point_from_panel(touch.x, touch.y, &ui_x, &ui_y)) {
        data->state = LV_INDEV_STATE_PRESSED;
        data->point.x = ui_x;
        data->point.y = ui_y;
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
    if (backlight_held_full) brightness = 1.0f;  // see init(): no PWM switching after a brownout

    if (!ledcWrite(HW_BACKLIGHT_PIN, brightness_to_duty(brightness))) {
        LOG_BLE("[DISPLAY] ERROR: Backlight PWM write failed\n");
    }
}

#if HW_DISPLAY_SUPPORTS_ORIENTATION
bool DisplayManager::orientation_change_needs_restart(DisplayOrientation orientation) const {
    return !display_orientations_share_axis(rgb_panel.get_orientation(), orientation);
}

bool DisplayManager::set_orientation(DisplayOrientation orientation) {
    if (rgb_panel.get_orientation() == orientation) return true;
    if (orientation_change_needs_restart(orientation)) {
        // The UI is laid out for the current width and height; the caller saves
        // the new orientation and restarts.
        LOG_BLE("[DISPLAY] Orientation %u needs a restart (other axis)\n", static_cast<unsigned>(orientation));
        return false;
    }

    // A 180° flip: same size, so the layout stays. Called from the UI task
    // between LVGL refreshes; the driver blanks the back buffer and the
    // full-screen invalidate redraws the UI turned.
    rgb_panel.set_orientation(orientation);
    if (lvgl_display) {
        lv_obj_invalidate(lv_display_get_screen_active(lvgl_display));
    }
    LOG_BLE("[DISPLAY] Orientation set to %u\n", static_cast<unsigned>(orientation));
    return true;
}

DisplayOrientation DisplayManager::get_orientation() const {
    return rgb_panel.get_orientation();
}
#endif  // HW_DISPLAY_SUPPORTS_ORIENTATION

#endif  // HW_BOARD_GUITION_JC8048W550
