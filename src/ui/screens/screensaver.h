#pragma once
#include <lvgl.h>
#include "../../config/constants.h"

// Idle screensaver: coffee grounds fall into a small cup on a black screen; when
// the cup is full it empties and moves to a new spot (no burn-in on the AMOLED).
//
// It lives on LVGL's top layer, above every screen (the landscape dashboard
// included), and its objects exist only while it shows. Only small objects move,
// at 10 frames per second, so each frame redraws a few small areas: a full-screen
// frame is slow on the Guition (HW_DISPLAY_SLOW_FULL_REDRAW).
//
// The waking touch is swallowed: every hide() makes LVGL ignore a touch in
// progress until its release, so it cannot press a button underneath, also when
// ScreenTimeoutController hides the screensaver before LVGL has read the press.
class Screensaver {
public:
    void show();
    // from_event: called from one of its own LVGL events (deletes asynchronously)
    void hide(bool from_event = false);
    bool is_visible() const { return overlay_ != nullptr; }

private:
    static constexpr int kGroundCount = 7;
    static constexpr uint32_t kFrameMs = 100;  // 10 frames per second

    struct Ground {
        lv_obj_t* obj;
        int32_t x;
        int32_t y;
        int32_t speed;  // px per frame
    };

    lv_obj_t* overlay_ = nullptr;
    lv_obj_t* cup_ = nullptr;
    lv_obj_t* fill_ = nullptr;
    lv_timer_t* timer_ = nullptr;
    Ground grounds_[kGroundCount] = {};
    int32_t width_ = 0;
    int32_t height_ = 0;
    int32_t cup_x_ = 0;       // top-left corner of the cup
    int32_t cup_y_ = 0;
    int32_t fill_level_ = 0;  // height of the coffee in the cup

    lv_obj_t* create_rect(lv_obj_t* parent, uint32_t color);
    void place_cup();
    void respawn(Ground& ground, bool stagger);
    void step();
    static void frame_cb(lv_timer_t* timer);
    static void pressed_cb(lv_event_t* event);
};
