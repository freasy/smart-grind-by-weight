#pragma once
#include <Arduino_GFX_Library.h>
#include <lvgl.h>
#include "touch_driver.h"
#include "display_orientation.h"
#include "../config/constants.h"
#if defined(HW_BOARD_GUITION_JC8048W550)
#include "rgb_panel_driver.h"
#endif

// One DisplayManager per build. The Waveshare AMOLED backend lives in
// display_manager.cpp, the Guition JC8048W550 RGB backend in
// display_manager_rgb.cpp; HW_BOARD_GUITION_JC8048W550 selects which one compiles.
// Waveshare member order is kept as it was.
class DisplayManager {
private:
#if defined(HW_BOARD_GUITION_JC8048W550)
    RgbPanelDriver rgb_panel;  // double-buffered panel; gfx_device stays unused
    bool backlight_ready;
    bool backlight_held_full;  // after a brownout reset: backlight fully on, no PWM dimming
#else
    Arduino_DataBus* bus;
#endif
    Arduino_GFX* gfx_device;
    lv_display_t* lvgl_display;
    lv_indev_t* lvgl_input;
    lv_color_t* draw_buffer;
#if !defined(HW_BOARD_GUITION_JC8048W550)
    uint16_t* dma_staging_buffer;
#endif
    TouchDriver touch_driver;
#if !defined(HW_BOARD_GUITION_JC8048W550)
    uint16_t dma_staging_rows;
#endif

    uint32_t screen_width;
    uint32_t screen_height;
    uint32_t buffer_size;
    bool initialized;

public:
    void init();
    void update();
    void set_brightness(float brightness);

    uint32_t get_width() const { return screen_width; }
    uint32_t get_height() const { return screen_height; }
    bool is_initialized() const { return initialized; }
    TouchDriver* get_touch_driver() { return &touch_driver; }
#if HW_DISPLAY_SUPPORTS_ORIENTATION
    // Turns drawing and touch for the panel's mounting and redraws at once.
    // Returns false (nothing changed) when the new orientation has the other
    // axis: the UI layout depends on it, so that change needs a restart.
    bool set_orientation(DisplayOrientation orientation);
    bool orientation_change_needs_restart(DisplayOrientation orientation) const;
    DisplayOrientation get_orientation() const;
#endif

private:
    static void display_flush_cb(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map);
    static void display_rounder_cb(lv_event_t* e);
    static void touchpad_read_cb(lv_indev_t* indev, lv_indev_data_t* data);
    static uint32_t millis_cb();
};

extern DisplayManager* g_display_manager;
