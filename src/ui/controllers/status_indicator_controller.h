#pragma once
#include <lvgl.h>
#include "../../config/constants.h"
#if DEBUG_ENABLE_LOADCELL_MOCK
#include "../components/grind_clock.h"
#endif

class UIManager;
struct GrindEventData;

// Shows Bluetooth connection status icon with color coding
// Shows diagnostic warning icon when issues detected
// Mock builds: shows the grind time top left while a grind runs

class StatusIndicatorController {
public:
    explicit StatusIndicatorController(UIManager* manager);

    void build();
    void update();
#if DEBUG_ENABLE_LOADCELL_MOCK
    void on_grind_event(const GrindEventData& event_data);
#endif

private:
    void update_ble_status_icon();
    void update_warning_icon();
#if DEBUG_ENABLE_LOADCELL_MOCK
    void update_grind_clock();
#endif

    UIManager* ui_manager_;
    lv_obj_t* ble_status_icon_ = nullptr;
#if HW_DISPLAY_SLOW_FULL_REDRAW
    int8_t ble_icon_connected_state_ = -1;  // -1 = colour not set yet
#endif
    lv_obj_t* warning_icon_ = nullptr;
#if DEBUG_ENABLE_LOADCELL_MOCK
    lv_obj_t* grind_clock_label_ = nullptr;
    GrindClock grind_clock_;
#endif
};
