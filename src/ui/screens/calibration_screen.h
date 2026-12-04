#pragma once
#include <lvgl.h>
#include <cstdint>
#include "../../config/constants.h"
#include "../controllers/calibration_flow.h"

// Portrait calibration screen, drawn by CalibrationUIController from the
// CalibrationFlow. It holds no calibration state of its own.
class CalibrationScreen {
private:
    lv_obj_t* screen;
    lv_obj_t* title_label;
    lv_obj_t* instruction_label;
    lv_obj_t* weight_label;
    lv_obj_t* noise_status_label;
    lv_obj_t* noise_metric_label;
    lv_obj_t* ok_button;
    lv_obj_t* cancel_button;
    lv_obj_t* plus_btn;
    lv_obj_t* minus_btn;
    lv_obj_t* weight_input;
    lv_obj_t* top_button_row;
    bool visible;

public:
    void create();
    void show();
    void hide();
    // Title, instruction and which buttons and labels show for a step.
    void set_step(CalibrationStep step);
    // The big number: raw ADC (EMPTY), known weight (WEIGHT), measured weight (COMPLETE).
    void show_raw_reading(int32_t raw);
    void show_known_weight(float weight_g);
    void show_weight(float weight_g);
    void update_noise_status(const char* text, lv_color_t color);
    void update_noise_metric(float std_dev_g);
    void set_noise_ui_visible(bool visible);
    void set_ok_button_enabled(bool enabled);
    void set_ok_button_text(const char* text);
    void set_cancel_button_text(const char* text);

    bool is_visible() const { return visible; }
    lv_obj_t* get_screen() const { return screen; }
    lv_obj_t* get_ok_button() const { return ok_button; }
    lv_obj_t* get_cancel_button() const { return cancel_button; }
    lv_obj_t* get_plus_btn() const { return plus_btn; }
    lv_obj_t* get_minus_btn() const { return minus_btn; }
    lv_obj_t* get_weight_input() const { return weight_input; }
};
