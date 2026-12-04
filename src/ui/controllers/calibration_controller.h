#pragma once
#include <lvgl.h>
#include <cstdint>
#include "calibration_flow.h"

class UIManager;
class CalibrationScreen;

// Portrait calibration screen (UIState::CALIBRATION): draws the
// CalibrationFlow that UIManager owns and passes the buttons on to it. OK is
// the step's action, Cancel ends the run; both Finish and Cancel return to
// the settings (UIManager::settings_home_state()).
class CalibrationUIController {
public:
    explicit CalibrationUIController(UIManager* manager);

    void register_events();
    // Draws the whole screen (on entering CALIBRATION, after the flow started).
    void redraw();
    // Draws what changed in the flow since the last draw.
    void update();

    void handle_ok();
    void handle_cancel();
    void handle_plus(lv_event_code_t code);
    void handle_minus(lv_event_code_t code);

private:
    UIManager* ui_manager_;
    uint32_t drawn_revision_ = 0;
    CalibrationStep drawn_step_ = CalibrationStep::EMPTY;

    void draw(bool whole_screen);
    void draw_noise_status(CalibrationScreen& screen, const CalibrationFlow& flow);
    void handle_weight_button(lv_event_code_t code, int direction);
    void return_to_settings();
};
