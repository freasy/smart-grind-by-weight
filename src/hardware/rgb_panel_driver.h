#pragma once
#include "../config/constants.h"
#include "display_orientation.h"

#if defined(HW_BOARD_GUITION_JC8048W550)

#include <esp_lcd_panel_rgb.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <stdint.h>

// Double-buffered RGB parallel panel (Guition JC8048W550).
//
// Two screen-sized framebuffers live in PSRAM. Drawing only ever touches the
// hidden back buffer; present() hands it to the LCD peripheral, which switches
// scan-out to it at the next frame boundary. With a bounce buffer the driver
// latches the newest presented buffer each time its bounce ISR finishes a frame
// (before VSYNC; reported every frame through on_frame_buf_complete), so the old
// buffer is free after the first such event following present();
// without one the driver re-links its DMA chain and, because of descriptor
// prefetch, may send the old buffer once more (see esp_lcd_panel_rgb.c), so it
// needs two VSYNCs. Then the region changed in the last frame is copied into
// it, keeping both buffers identical outside the next frame's changes.
class RgbPanelDriver {
public:
    // Creates the panel, clears both framebuffers to black and starts scan-out.
    // Returns false (and logs) on any driver error; the panel then stays dark.
    bool init();
    bool is_ready() const { return ready; }

    // Panel setup proper; init() runs it on HW_RGB_ISR_CORE so the LCD
    // interrupt is allocated there. Not for direct use.
    bool create_panel();

    // Copies a block of RGB565 pixels given in logical UI coordinates (280x456
    // portrait) into the back buffer, placed and turned for the current
    // orientation. `big_endian` swaps each pixel's bytes on the way (LVGL's
    // LV_COLOR_16_SWAP). Waits (at most two panel frames) until the back buffer
    // is off screen.
    void write_ui_area(int32_t ui_x, int32_t ui_y, int32_t width, int32_t height,
                       const uint16_t* pixels, bool big_endian);

    // Maps a raw touch point on the panel to logical UI coordinates. Returns
    // false for points outside the UI (the black bars).
    bool ui_point_from_panel(int32_t panel_x, int32_t panel_y, int32_t* ui_x, int32_t* ui_y) const;

    // Schedules everything written since the last present() for scan-out.
    // Does not block; the next write_ui_area() waits for the switch if needed.
    void present();

    // Sets the mounting orientation for all following writes and touch mapping.
    // The next frame first clears the back buffer (the UI area may move); the
    // caller redraws the whole UI.
    void set_orientation(DisplayOrientation new_orientation);
    DisplayOrientation get_orientation() const { return orientation; }

private:
    struct DirtyArea {
        int32_t x1, y1, x2, y2;  // inclusive panel coordinates
        bool valid;
    };

    static constexpr bool kBounceMode = HW_RGB_BOUNCE_BUFFER_PX > 0;
    static constexpr uint32_t kVsyncsUntilBufferFree = 2;  // DMA-relink mode only

    static bool on_vsync(esp_lcd_panel_handle_t panel, const esp_lcd_rgb_panel_event_data_t* event,
                         void* user_ctx);
    static bool on_frame_buf_complete(esp_lcd_panel_handle_t panel, const esp_lcd_rgb_panel_event_data_t* event,
                                      void* user_ctx);
    bool back_buffer_still_shown() const;
    void mark_dirty(int32_t x, int32_t y, int32_t width, int32_t height);
    void wait_until_back_buffer_free();
    void clear_back_buffer();
    void copy_area_from_front(const DirtyArea& area);

    esp_lcd_panel_handle_t panel = nullptr;
    uint16_t* frame_buffers[2] = {nullptr, nullptr};
    uint8_t back_index = 1;  // the driver scans out frame buffer 0 first
    StaticSemaphore_t vsync_semaphore_storage;
    SemaphoreHandle_t vsync_semaphore = nullptr;
    volatile uint32_t vsync_count = 0;         // incremented in the VSYNC ISR
    volatile uint32_t frame_switch_count = 0;  // incremented when the bounce ISR finishes a frame
    uint32_t presented_at_vsync = 0;
    uint32_t presented_at_switch = 0;
    DirtyArea dirty = {0, 0, 0, 0, false};         // written into the back buffer this frame
    DirtyArea pending_sync = {0, 0, 0, 0, false};  // last presented frame, still to copy back
    bool ready = false;
    bool vsync_timeout_logged = false;
    DisplayOrientation orientation = DisplayOrientation::LANDSCAPE;
    bool clear_pending = false;  // orientation changed: blank the back buffer before drawing
};

#endif  // HW_BOARD_GUITION_JC8048W550
