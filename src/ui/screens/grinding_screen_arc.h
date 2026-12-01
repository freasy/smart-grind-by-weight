#pragma once
#include <lvgl.h>
#include "../../config/constants.h"
#include "grinding_screen_base.h"

class GrindingScreenArc : public IGrindingScreen {
private:
    lv_obj_t* screen;
    lv_obj_t* profile_label;
    lv_obj_t* target_label;
    lv_obj_t* weight_label;
    lv_obj_t* progress_arc;
    lv_obj_t* detail_label = nullptr;  // time-only mode: "/ 5.0s" or "+2 pulses" under the elapsed time
    bool visible;
    bool time_mode;
    bool time_only = false;            // no load cell: the arc shows grind time, never weight
    char target_time_text[16] = "";

public:
    void create() override;
    void show() override;
    void hide() override;
    void update_profile_name(const char* name) override;
    void update_target_weight(float weight) override;
    void update_target_weight_text(const char* text) override;
    void update_target_time(float seconds);
    void update_current_weight(float weight) override;
    void update_tare_display() override;
    void update_progress(int percent) override;
    void set_time_mode(bool enabled);

    // Time-only mode (no load cell). Set before create(): the big label shows the
    // elapsed grind time instead of the weight, and weight updates are ignored.
    void set_time_only(bool enabled) { time_only = enabled; }
    void update_grind_time(uint32_t grind_time_ms);
    void update_pulse_count(int pulse_count);
    
    bool is_visible() const override { return visible; }
    lv_obj_t* get_screen() const override { return screen; }
};
