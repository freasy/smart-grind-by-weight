#include "screensaver.h"

#include "../ui_metrics.h"
#include "../../system/heap_log.h"

namespace {
// Design sizes (280x456 layout)
constexpr int32_t kCupWidth = UI_PX(72);
constexpr int32_t kCupHeight = UI_PX(54);
constexpr int32_t kCupBorder = UI_PX(3);
constexpr int32_t kCupRadius = UI_PX(4);
constexpr int32_t kCupMargin = UI_PX(24);        // from the side edges
constexpr int32_t kCupBottomMargin = UI_PX(36);  // from the bottom edge
constexpr int32_t kCupBottomJitter = UI_PX(40);  // the cup also moves up and down a little
constexpr int32_t kGroundSize = UI_PX(6);
constexpr int32_t kFillPerGround = UI_PX(2);     // the cup fills a little with every ground
constexpr int32_t kCatchDepth = UI_PX(8);        // a ground disappears this far below the rim

// Ignore the rest of any touch in progress: LVGL drops presses until the next
// release. Without a finger down the flag clears at the next (released) read.
void swallow_current_touch() {
    for (lv_indev_t* indev = lv_indev_get_next(nullptr); indev; indev = lv_indev_get_next(indev)) {
        if (lv_indev_get_type(indev) == LV_INDEV_TYPE_POINTER) {
            lv_indev_wait_release(indev);
        }
    }
}

// Signed random number in [min, max] (lv_rand works on unsigned values)
int32_t random_between(int32_t min, int32_t max) {
    return min + static_cast<int32_t>(lv_rand(0, static_cast<uint32_t>(max - min)));
}
}  // namespace

lv_obj_t* Screensaver::create_rect(lv_obj_t* parent, uint32_t color) {
    lv_obj_t* obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    // Only the overlay takes the touch, so it always sees the press
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    return obj;
}

void Screensaver::show() {
    if (overlay_) {
        return;
    }
    log_internal_heap("before screensaver");

    overlay_ = lv_obj_create(lv_layer_top());
    lv_obj_remove_style_all(overlay_);
    lv_obj_set_size(overlay_, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(overlay_, lv_color_hex(THEME_COLOR_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(overlay_, LV_OPA_COVER, 0);
    lv_obj_add_flag(overlay_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(overlay_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(overlay_, pressed_cb, LV_EVENT_PRESSED, this);
    lv_obj_update_layout(overlay_);
    width_ = lv_obj_get_width(overlay_);    // follows the panel orientation
    height_ = lv_obj_get_height(overlay_);

    // Cup: an outline open at the top, with the coffee as a bar growing from its bottom
    cup_ = lv_obj_create(overlay_);
    lv_obj_remove_style_all(cup_);
    lv_obj_set_size(cup_, kCupWidth, kCupHeight);
    lv_obj_set_style_border_color(cup_, lv_color_hex(THEME_COLOR_SCREENSAVER_CUP), 0);
    lv_obj_set_style_border_width(cup_, kCupBorder, 0);
    lv_obj_set_style_border_side(cup_, static_cast<lv_border_side_t>(LV_BORDER_SIDE_LEFT | LV_BORDER_SIDE_RIGHT |
                                                                     LV_BORDER_SIDE_BOTTOM), 0);
    lv_obj_set_style_radius(cup_, kCupRadius, 0);
    lv_obj_remove_flag(cup_, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(cup_, LV_OBJ_FLAG_SCROLLABLE);

    fill_ = create_rect(cup_, THEME_COLOR_SCREENSAVER_GROUNDS);
    lv_obj_set_width(fill_, LV_PCT(100));
    lv_obj_align(fill_, LV_ALIGN_BOTTOM_MID, 0, 0);

    for (Ground& ground : grounds_) {
        ground.obj = create_rect(overlay_, THEME_COLOR_SCREENSAVER_GROUNDS);
        lv_obj_set_size(ground.obj, kGroundSize, kGroundSize);
        lv_obj_set_style_radius(ground.obj, LV_RADIUS_CIRCLE, 0);
    }

    place_cup();
    timer_ = lv_timer_create(frame_cb, kFrameMs, this);

    log_internal_heap("screensaver shown");
}

void Screensaver::hide(bool from_event) {
    if (!overlay_) {
        return;
    }
    // Whatever closes the screensaver, a touch in progress is the waking touch.
    // ScreenTimeoutController may see it (touch driver timestamp) before LVGL
    // reads the press, so the overlay is not always there to take it.
    swallow_current_touch();
    if (timer_) {
        lv_timer_delete(timer_);
        timer_ = nullptr;
    }
    if (from_event) {
        lv_obj_delete_async(overlay_);  // still inside the overlay's own event
    } else {
        lv_obj_delete(overlay_);
    }
    overlay_ = nullptr;
    cup_ = nullptr;
    fill_ = nullptr;
    for (Ground& ground : grounds_) {
        ground.obj = nullptr;
    }
    log_internal_heap(from_event ? "screensaver closed by touch" : "screensaver hidden");
}

void Screensaver::place_cup() {
    const int32_t max_x = width_ - kCupWidth - kCupMargin;
    cup_x_ = max_x > kCupMargin ? random_between(kCupMargin, max_x) : (width_ - kCupWidth) / 2;
    cup_y_ = height_ - kCupHeight - kCupBottomMargin - random_between(0, kCupBottomJitter);
    lv_obj_set_pos(cup_, cup_x_, cup_y_);

    fill_level_ = 0;
    lv_obj_set_height(fill_, 0);

    for (Ground& ground : grounds_) {
        respawn(ground, true);
    }
}

void Screensaver::respawn(Ground& ground, bool stagger) {
    // Grounds fall from the top towards the cup, a little spread around its middle
    const int32_t spread = kCupWidth / 3;
    ground.x = cup_x_ + kCupWidth / 2 - kGroundSize / 2 + random_between(-spread, spread);
    // Staggered starts spread the grounds over the whole fall
    ground.y = stagger ? -random_between(0, height_ / 2) : -kGroundSize;
    // 2.2-3.2 s from the top to the cup on any screen height
    ground.speed = LV_MAX(height_ / random_between(22, 32), 2);
    lv_obj_set_pos(ground.obj, ground.x, ground.y);
}

void Screensaver::step() {
    const int32_t inner_height = kCupHeight - kCupBorder;
    for (Ground& ground : grounds_) {
        ground.y += ground.speed;
        if (ground.y + kGroundSize < cup_y_ + kCatchDepth) {
            lv_obj_set_pos(ground.obj, ground.x, ground.y);
            continue;
        }
        // Caught: the cup fills; a full cup empties and moves to a new spot
        fill_level_ += kFillPerGround;
        if (fill_level_ >= inner_height) {
            place_cup();
            return;
        }
        lv_obj_set_height(fill_, fill_level_);
        respawn(ground, false);
    }
}

void Screensaver::frame_cb(lv_timer_t* timer) {
    auto* self = static_cast<Screensaver*>(lv_timer_get_user_data(timer));
    if (self && self->overlay_) {
        self->step();
    }
}

void Screensaver::pressed_cb(lv_event_t* event) {
    // The overlay took the press: hide() swallows the rest of the touch
    auto* self = static_cast<Screensaver*>(lv_event_get_user_data(event));
    if (self) {
        self->hide(true);
    }
}
