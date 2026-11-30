#include "rgb_panel_driver.h"

#if defined(HW_BOARD_GUITION_JC8048W550)

#include "../config/logging.h"
#include <esp_attr.h>
#include <esp_cache.h>
#include <esp_err.h>
#include <esp_lcd_panel_ops.h>
#include <algorithm>
#include <cstring>

namespace {
constexpr size_t kFrameBufferBytes = static_cast<size_t>(HW_PANEL_WIDTH_PX) * HW_PANEL_HEIGHT_PX * sizeof(uint16_t);
constexpr TickType_t kVsyncTimeoutTicks = pdMS_TO_TICKS(50);  // one frame is ~19 ms at 22 MHz
constexpr size_t kDmaBurstBytes = 64;

bool check(esp_err_t err, const char* what) {
    if (err != ESP_OK) {
        LOG_BLE("[DISPLAY] ERROR: %s failed: %s\n", what, esp_err_to_name(err));
        return false;
    }
    return true;
}

esp_lcd_rgb_panel_config_t make_panel_config() {
    esp_lcd_rgb_panel_config_t config = {};
    config.clk_src = LCD_CLK_SRC_DEFAULT;

    config.timings.pclk_hz = HW_RGB_PCLK_HZ;
    config.timings.h_res = HW_PANEL_WIDTH_PX;
    config.timings.v_res = HW_PANEL_HEIGHT_PX;
    config.timings.hsync_pulse_width = HW_RGB_HSYNC_PULSE_WIDTH;
    config.timings.hsync_back_porch = HW_RGB_HSYNC_BACK_PORCH;
    config.timings.hsync_front_porch = HW_RGB_HSYNC_FRONT_PORCH;
    config.timings.vsync_pulse_width = HW_RGB_VSYNC_PULSE_WIDTH;
    config.timings.vsync_back_porch = HW_RGB_VSYNC_BACK_PORCH;
    config.timings.vsync_front_porch = HW_RGB_VSYNC_FRONT_PORCH;
    config.timings.flags.hsync_idle_low = (HW_RGB_HSYNC_POLARITY == 0) ? 1 : 0;
    config.timings.flags.vsync_idle_low = (HW_RGB_VSYNC_POLARITY == 0) ? 1 : 0;
    config.timings.flags.pclk_active_neg = HW_RGB_PCLK_ACTIVE_NEG;

    config.data_width = 16;  // RGB565 over 16 parallel lines
    config.bits_per_pixel = 16;
    config.num_fbs = 2;
    config.bounce_buffer_size_px = HW_RGB_BOUNCE_BUFFER_PX;
    config.dma_burst_size = kDmaBurstBytes;

    config.hsync_gpio_num = HW_RGB_PIN_HSYNC;
    config.vsync_gpio_num = HW_RGB_PIN_VSYNC;
    config.de_gpio_num = HW_RGB_PIN_DE;
    config.pclk_gpio_num = HW_RGB_PIN_PCLK;
    config.disp_gpio_num = -1;

    // Data line order expected by the LCD peripheral: B0..B4, G0..G5, R0..R4.
    const int data_pins[16] = {
        HW_RGB_PIN_B0, HW_RGB_PIN_B1, HW_RGB_PIN_B2, HW_RGB_PIN_B3, HW_RGB_PIN_B4,
        HW_RGB_PIN_G0, HW_RGB_PIN_G1, HW_RGB_PIN_G2, HW_RGB_PIN_G3, HW_RGB_PIN_G4, HW_RGB_PIN_G5,
        HW_RGB_PIN_R0, HW_RGB_PIN_R1, HW_RGB_PIN_R2, HW_RGB_PIN_R3, HW_RGB_PIN_R4,
    };
    std::copy(std::begin(data_pins), std::end(data_pins), config.data_gpio_nums);

    config.flags.fb_in_psram = 1;
    return config;
}

// The LCD driver allocates its interrupt on the core that creates the panel,
// and with a bounce buffer that interrupt copies the whole picture out of PSRAM
// ~54 times a second. A one-shot task pinned to HW_RGB_ISR_CORE creates the panel
// so the interrupt runs on the configured core (core 0 proved unsuitable: it also
// serves the BT controller). Static, so a timed-out wait can never leave the task
// with a dangling pointer.
constexpr TickType_t kInitTaskTimeoutTicks = pdMS_TO_TICKS(5000);
constexpr UBaseType_t kInitTaskPriority = 5;  // above all app tasks; runs before they exist

struct PanelInitJob {
    RgbPanelDriver* driver;
    bool succeeded;
    StaticSemaphore_t done_storage;
    SemaphoreHandle_t done;
};
PanelInitJob panel_init_job = {};

void panel_init_task(void* arg) {
    auto* job = static_cast<PanelInitJob*>(arg);
    job->succeeded = job->driver->create_panel();
    LOG_BLE("[DISPLAY] Panel created on core %d (init task stack high-water: %u bytes free)\n",
            xPortGetCoreID(), static_cast<unsigned>(uxTaskGetStackHighWaterMark(nullptr)));
    xSemaphoreGive(job->done);
    vTaskDelete(nullptr);
}
}  // namespace

bool RgbPanelDriver::init() {
    vsync_semaphore = xSemaphoreCreateBinaryStatic(&vsync_semaphore_storage);

    panel_init_job.driver = this;
    panel_init_job.succeeded = false;
    panel_init_job.done = xSemaphoreCreateBinaryStatic(&panel_init_job.done_storage);

    if (xTaskCreatePinnedToCore(panel_init_task, "rgb_panel_init", HW_RGB_INIT_TASK_STACK_BYTES,
                                &panel_init_job, kInitTaskPriority, nullptr, HW_RGB_ISR_CORE) != pdPASS) {
        LOG_BLE("[DISPLAY] ERROR: could not start panel init task on core %d\n", HW_RGB_ISR_CORE);
        return false;
    }
    if (xSemaphoreTake(panel_init_job.done, kInitTaskTimeoutTicks) != pdTRUE) {
        LOG_BLE("[DISPLAY] ERROR: panel init on core %d timed out\n", HW_RGB_ISR_CORE);
        return false;
    }
    return panel_init_job.succeeded;
}

bool RgbPanelDriver::create_panel() {
    const esp_lcd_rgb_panel_config_t config = make_panel_config();
    if (!check(esp_lcd_new_rgb_panel(&config, &panel), "esp_lcd_new_rgb_panel")) {
        return false;
    }

    esp_lcd_rgb_panel_event_callbacks_t callbacks = {};
    callbacks.on_vsync = on_vsync;
    if (kBounceMode) {
        callbacks.on_frame_buf_complete = on_frame_buf_complete;  // every frame end; latches the presented buffer
    }
    if (!check(esp_lcd_rgb_panel_register_event_callbacks(panel, &callbacks, this), "register panel callbacks")) {
        return false;
    }

    void* fb0 = nullptr;
    void* fb1 = nullptr;
    if (!check(esp_lcd_rgb_panel_get_frame_buffer(panel, 2, &fb0, &fb1), "get frame buffers")) {
        return false;
    }
    frame_buffers[0] = static_cast<uint16_t*>(fb0);
    frame_buffers[1] = static_cast<uint16_t*>(fb1);

    for (uint16_t* fb : frame_buffers) {
        memset(fb, 0, kFrameBufferBytes);  // black
        if (!check(esp_cache_msync(fb, kFrameBufferBytes, ESP_CACHE_MSYNC_FLAG_DIR_C2M), "framebuffer cache sync")) {
            return false;
        }
    }

    if (!check(esp_lcd_panel_reset(panel), "esp_lcd_panel_reset") ||
        !check(esp_lcd_panel_init(panel), "esp_lcd_panel_init")) {
        return false;
    }

    ready = true;
    return true;
}

// Runs in the LCD ISR. With CONFIG_LCD_RGB_ISR_IRAM_SAFE the driver requires it in
// IRAM; it only touches the driver object (internal RAM) and an ISR-safe give.
bool IRAM_ATTR RgbPanelDriver::on_vsync(esp_lcd_panel_handle_t, const esp_lcd_rgb_panel_event_data_t*, void* user_ctx) {
    auto* self = static_cast<RgbPanelDriver*>(user_ctx);
    self->vsync_count = self->vsync_count + 1;
    BaseType_t higher_priority_woken = pdFALSE;
    xSemaphoreGiveFromISR(self->vsync_semaphore, &higher_priority_woken);
    return higher_priority_woken == pdTRUE;
}

// Runs in the LCD ISR right after the bounce ISR switched to the buffer for the
// next frame (bounce mode only); same IRAM rules as on_vsync.
bool IRAM_ATTR RgbPanelDriver::on_frame_buf_complete(esp_lcd_panel_handle_t, const esp_lcd_rgb_panel_event_data_t*,
                                                     void* user_ctx) {
    auto* self = static_cast<RgbPanelDriver*>(user_ctx);
    self->frame_switch_count = self->frame_switch_count + 1;
    BaseType_t higher_priority_woken = pdFALSE;
    xSemaphoreGiveFromISR(self->vsync_semaphore, &higher_priority_woken);
    return higher_priority_woken == pdTRUE;
}

bool RgbPanelDriver::back_buffer_still_shown() const {
    if (kBounceMode) {
        // One buffer switch after present() means the presented buffer is on screen.
        return static_cast<uint32_t>(frame_switch_count - presented_at_switch) < 1;
    }
    return static_cast<uint32_t>(vsync_count - presented_at_vsync) < kVsyncsUntilBufferFree;
}

void RgbPanelDriver::wait_until_back_buffer_free() {
    if (!pending_sync.valid) return;

    while (back_buffer_still_shown()) {
        if (xSemaphoreTake(vsync_semaphore, kVsyncTimeoutTicks) != pdTRUE) {
            if (!vsync_timeout_logged) {
                LOG_BLE("[DISPLAY] WARNING: no frame event within 50 ms, drawing without frame sync\n");
                vsync_timeout_logged = true;
            }
            break;
        }
    }

    // The back buffer is off screen now: bring it up to date with the last frame.
    // Copy back only what this frame does not redraw anyway (scrolling and
    // screen changes redraw everything: no full-frame PSRAM copy then).
    if (pending_area_count > 0) {
        for (uint8_t i = 0; i < pending_area_count; ++i) {
            if (!covered_by_next_frame(pending_areas[i])) {
                copy_area_from_front(pending_areas[i]);
            }
        }
    } else if (!covered_by_next_frame(pending_sync)) {
        copy_area_from_front(pending_sync);
    }
    pending_sync.valid = false;
    pending_area_count = 0;
}

namespace {
constexpr int32_t kPanelWidth = HW_PANEL_WIDTH_PX;     // 800
constexpr int32_t kPanelHeight = HW_PANEL_HEIGHT_PX;   // 480
static_assert(HW_RGB_BOUNCE_BUFFER_PX == 0 || (kPanelWidth * kPanelHeight) % HW_RGB_BOUNCE_BUFFER_PX == 0,
              "the framebuffer must be a whole number of bounce buffers (esp_lcd requirement)");

inline uint16_t convert_pixel(uint16_t pixel, bool big_endian) {
    return big_endian ? __builtin_bswap16(pixel) : pixel;
}
}  // namespace

int32_t RgbPanelDriver::ui_width() const {
    return display_orientation_is_portrait(orientation) ? kPanelHeight : kPanelWidth;
}

int32_t RgbPanelDriver::ui_height() const {
    return display_orientation_is_portrait(orientation) ? kPanelWidth : kPanelHeight;
}

void RgbPanelDriver::set_orientation(DisplayOrientation new_orientation) {
    if (new_orientation == orientation) return;
    orientation = new_orientation;
    clear_pending = true;
}

void RgbPanelDriver::clear_back_buffer() {
    memset(frame_buffers[back_index], 0, kFrameBufferBytes);
    coverage_complete = false;  // the whole panel changed: copy back the bounding box
    mark_dirty(0, 0, kPanelWidth, kPanelHeight);  // copy-back then blanks the other buffer too
}

// Mapping of a logical UI pixel (u, v) to the panel pixel (px, py); the UI
// covers the whole panel (W x H landscape, H x W portrait):
//   LANDSCAPE          px = u            py = v
//   LANDSCAPE_FLIPPED  px = W-1 - u      py = H-1 - v
//   PORTRAIT           px = W-1 - v      py = u
//   PORTRAIT_FLIPPED   px = v            py = H-1 - u
// Portrait turns each block: source column c becomes a panel row.
void RgbPanelDriver::write_ui_area(int32_t ui_x, int32_t ui_y, int32_t width, int32_t height,
                                   const uint16_t* pixels, bool big_endian) {
    if (!ready) return;

    wait_until_back_buffer_free();
    if (clear_pending) {
        clear_back_buffer();
        clear_pending = false;
    }

    uint16_t* back = frame_buffers[back_index];

    switch (orientation) {
        case DisplayOrientation::LANDSCAPE: {
            const int32_t x0 = ui_x;
            const int32_t y0 = ui_y;
            for (int32_t row = 0; row < height; ++row) {
                uint16_t* dst = back + static_cast<size_t>(y0 + row) * kPanelWidth + x0;
                const uint16_t* src = pixels + static_cast<size_t>(row) * width;
                if (big_endian) {
                    for (int32_t col = 0; col < width; ++col) dst[col] = __builtin_bswap16(src[col]);
                } else {
                    memcpy(dst, src, static_cast<size_t>(width) * sizeof(uint16_t));
                }
            }
            mark_dirty(x0, y0, width, height);
            break;
        }
        case DisplayOrientation::LANDSCAPE_FLIPPED: {
            // Point-mirrored: mirrored rectangle, rows and pixels in reverse order.
            const int32_t x0 = kPanelWidth - ui_x - width;
            const int32_t y0 = kPanelHeight - ui_y - height;
            for (int32_t row = 0; row < height; ++row) {
                uint16_t* dst = back + static_cast<size_t>(y0 + (height - 1 - row)) * kPanelWidth + x0;
                const uint16_t* src = pixels + static_cast<size_t>(row) * width;
                for (int32_t col = 0; col < width; ++col) {
                    dst[width - 1 - col] = convert_pixel(src[col], big_endian);
                }
            }
            mark_dirty(x0, y0, width, height);
            break;
        }
        case DisplayOrientation::PORTRAIT: {
            // Panel row (ui_x + c) holds source column c, bottom source row first.
            const int32_t x0 = kPanelWidth - ui_y - height;
            const int32_t y0 = ui_x;
            for (int32_t col = 0; col < width; ++col) {
                uint16_t* dst = back + static_cast<size_t>(y0 + col) * kPanelWidth + x0;
                for (int32_t k = 0; k < height; ++k) {
                    dst[k] = convert_pixel(pixels[static_cast<size_t>(height - 1 - k) * width + col], big_endian);
                }
            }
            mark_dirty(x0, y0, height, width);
            break;
        }
        case DisplayOrientation::PORTRAIT_FLIPPED: {
            // Panel row (H-1 - (ui_x + c)) holds source column c, top source row first.
            const int32_t x0 = ui_y;
            const int32_t y0 = kPanelHeight - ui_x - width;
            for (int32_t col = 0; col < width; ++col) {
                uint16_t* dst = back + static_cast<size_t>(y0 + (width - 1 - col)) * kPanelWidth + x0;
                for (int32_t k = 0; k < height; ++k) {
                    dst[k] = convert_pixel(pixels[static_cast<size_t>(k) * width + col], big_endian);
                }
            }
            mark_dirty(x0, y0, height, width);
            break;
        }
    }
}

bool RgbPanelDriver::ui_point_from_panel(int32_t panel_x, int32_t panel_y, int32_t* ui_x, int32_t* ui_y) const {
    if (panel_x < 0 || panel_x >= kPanelWidth || panel_y < 0 || panel_y >= kPanelHeight) return false;

    int32_t u = 0;
    int32_t v = 0;
    switch (orientation) {
        case DisplayOrientation::LANDSCAPE:
            u = panel_x;
            v = panel_y;
            break;
        case DisplayOrientation::LANDSCAPE_FLIPPED:
            u = kPanelWidth - 1 - panel_x;
            v = kPanelHeight - 1 - panel_y;
            break;
        case DisplayOrientation::PORTRAIT:
            u = panel_y;
            v = kPanelWidth - 1 - panel_x;
            break;
        case DisplayOrientation::PORTRAIT_FLIPPED:
            u = kPanelHeight - 1 - panel_y;
            v = panel_x;
            break;
    }
    *ui_x = u;
    *ui_y = v;
    return true;
}

void RgbPanelDriver::present() {
    if (!ready || !dirty.valid) return;

    // Hand the back buffer to the driver: it scans it out from the next frame
    // boundary (bounce mode: the bounce ISR picks it up; DMA mode: cache
    // write-back plus DMA re-link).
    if (!check(esp_lcd_panel_draw_bitmap(panel, 0, 0, HW_PANEL_WIDTH_PX, HW_PANEL_HEIGHT_PX,
                                         frame_buffers[back_index]), "present frame")) {
        return;
    }

    presented_at_vsync = vsync_count;
    presented_at_switch = frame_switch_count;
    pending_sync = dirty;
    take_coverage_as_pending();
    coverage_count = 0;  // invalidations from now on belong to the next frame
    coverage_complete = true;
    dirty.valid = false;
    back_index ^= 1;
}

namespace {
uint32_t area_pixels(int32_t x1, int32_t y1, int32_t x2, int32_t y2) {
    return static_cast<uint32_t>(x2 - x1 + 1) * static_cast<uint32_t>(y2 - y1 + 1);
}

bool area_contains(int32_t ox1, int32_t oy1, int32_t ox2, int32_t oy2,
                   int32_t ix1, int32_t iy1, int32_t ix2, int32_t iy2) {
    return ix1 >= ox1 && iy1 >= oy1 && ix2 <= ox2 && iy2 <= oy2;
}
}  // namespace

// What the presented frame redrew is what the next frame must copy back into
// the other buffer: the areas LVGL reported, or the bounding box of all writes
// (pending_sync, used when pending_area_count is 0).
// The reported areas, not the joined areas LVGL actually drew, are enough:
// joining only adds pixels that did not change, and those already match in
// both buffers.
// LVGL reports an area before checking whether an earlier one contains it, so
// the list holds duplicates and overlaps; copying each of them would copy the
// same pixels several times (a screen change could copy the whole frame 2-3x,
// and that PSRAM traffic starves the panel's scan-out). Contained areas are
// dropped, and once the rest copies at least as many pixels as the bounding
// box, the bounding box is copied once instead.
void RgbPanelDriver::take_coverage_as_pending() {
    pending_area_count = 0;
    if (!coverage_complete || !pending_sync.valid) {
        return;
    }

    const uint32_t bounding_pixels = area_pixels(pending_sync.x1, pending_sync.y1, pending_sync.x2, pending_sync.y2);
    uint32_t listed_pixels = 0;
    for (uint8_t i = 0; i < coverage_count; ++i) {
        const DirtyArea& area = coverage[i];
        bool redundant = false;
        for (uint8_t j = 0; j < coverage_count && !redundant; ++j) {
            if (j == i) continue;
            const DirtyArea& other = coverage[j];
            const bool inside_other = area_contains(other.x1, other.y1, other.x2, other.y2,
                                                    area.x1, area.y1, area.x2, area.y2);
            const bool same_area = inside_other && area_contains(area.x1, area.y1, area.x2, area.y2,
                                                                 other.x1, other.y1, other.x2, other.y2);
            redundant = inside_other && (!same_area || j < i);  // of equal areas, keep the first
        }
        if (redundant) continue;

        pending_areas[pending_area_count++] = area;
        listed_pixels += area_pixels(area.x1, area.y1, area.x2, area.y2);
    }

    if (listed_pixels >= bounding_pixels) {
        pending_area_count = 0;  // one bounding-box copy is no more work
    }
}

void RgbPanelDriver::mark_dirty(int32_t x, int32_t y, int32_t width, int32_t height) {
    const int32_t x2 = x + width - 1;
    const int32_t y2 = y + height - 1;
    if (!dirty.valid) {
        dirty = {x, y, x2, y2, true};
        return;
    }
    dirty.x1 = std::min(dirty.x1, x);
    dirty.y1 = std::min(dirty.y1, y);
    dirty.x2 = std::max(dirty.x2, x2);
    dirty.y2 = std::max(dirty.y2, y2);
}

RgbPanelDriver::DirtyArea RgbPanelDriver::panel_area_from_ui(int32_t x1, int32_t y1, int32_t x2, int32_t y2) const {
    // Same transforms as write_ui_area(), applied to the rectangle corners.
    switch (orientation) {
        case DisplayOrientation::LANDSCAPE:
            return {x1, y1, x2, y2, true};
        case DisplayOrientation::LANDSCAPE_FLIPPED:
            return {kPanelWidth - 1 - x2, kPanelHeight - 1 - y2, kPanelWidth - 1 - x1, kPanelHeight - 1 - y1, true};
        case DisplayOrientation::PORTRAIT:
            return {kPanelWidth - 1 - y2, x1, kPanelWidth - 1 - y1, x2, true};
        case DisplayOrientation::PORTRAIT_FLIPPED:
            return {y1, kPanelHeight - 1 - x2, y2, kPanelHeight - 1 - x1, true};
    }
    return {0, 0, 0, 0, false};
}

void RgbPanelDriver::add_upcoming_coverage(int32_t ui_x1, int32_t ui_y1, int32_t ui_x2, int32_t ui_y2) {
    if (coverage_count >= kMaxCoverageAreas) {
        coverage_complete = false;  // not tracked: copy back the bounding box (safe)
        return;
    }
    coverage[coverage_count++] = panel_area_from_ui(ui_x1, ui_y1, ui_x2, ui_y2);
}

bool RgbPanelDriver::covered_by_next_frame(const DirtyArea& area) const {
    // Only a single redrawn area that contains the whole region counts: the
    // bounding box of several areas would include pixels nobody redraws.
    for (uint8_t i = 0; i < coverage_count; ++i) {
        const DirtyArea& c = coverage[i];
        if (area.x1 >= c.x1 && area.y1 >= c.y1 && area.x2 <= c.x2 && area.y2 <= c.y2) {
            return true;
        }
    }
    return false;
}

void RgbPanelDriver::copy_area_from_front(const DirtyArea& area) {
    const uint16_t* front = frame_buffers[back_index ^ 1];
    uint16_t* back = frame_buffers[back_index];
    const size_t row_bytes = static_cast<size_t>(area.x2 - area.x1 + 1) * sizeof(uint16_t);

    for (int32_t y = area.y1; y <= area.y2; ++y) {
        const size_t offset = static_cast<size_t>(y) * HW_PANEL_WIDTH_PX + area.x1;
        memcpy(back + offset, front + offset, row_bytes);
    }
}

#endif  // HW_BOARD_GUITION_JC8048W550
