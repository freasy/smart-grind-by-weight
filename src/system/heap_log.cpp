#include "heap_log.h"
#include <esp_heap_caps.h>
#include "../config/constants.h"

void log_internal_heap(const char* context) {
    // PSRAM is logged too: on boards that steer LVGL into PSRAM, the PSRAM delta
    // shows what the same UI would cost in internal RAM on the Waveshare board.
    LOG_BLE("[HEAP] %s: internal free %u B, largest block %u B, minimum ever %u B, psram free %u B\n",
            context ? context : "",
            static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
            static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)),
            static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)),
            static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)));
}
