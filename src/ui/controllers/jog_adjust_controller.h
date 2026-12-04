#pragma once
#include <lvgl.h>

class UIManager;

// Jog step callback: receives the caller context and direction * multiplier.
using JogStepFn = void (*)(void* context, int signed_steps);

// Provides accelerated increment logic shared by edit and calibration controllers

class JogAdjustController {
public:
    explicit JogAdjustController(UIManager* manager);

    void register_events();
    void update();
    // Without `on_steps` the jog edits the EDIT target / calibration weight.
    // With it, every timer tick calls on_steps(context, direction * multiplier)
    // instead (used by pages that apply the steps themselves). stop() clears it.
    void start(int direction, JogStepFn on_steps = nullptr, void* context = nullptr);
    void stop();
    void handle_timer(lv_timer_t* timer);

private:
    UIManager* ui_manager_;
    JogStepFn on_steps_ = nullptr;
    void* on_steps_context_ = nullptr;
    static void timer_callback(lv_timer_t* timer);
};
