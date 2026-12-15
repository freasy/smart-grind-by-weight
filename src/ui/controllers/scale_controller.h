#pragma once
#include <lvgl.h>
#include "../../config/constants.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include <cstdint>
#include <limits>
#include "../screens/number_pad.h"
#include "../screens/scale_screen.h"
#include "calibration_flow.h"

class UIManager;
class WeightSensor;
enum class UIState;

// Drives the landscape Scale page (ScaleScreen) of the big display: the scale
// on the left (live weight, TARE, load-cell health), the load-cell calibration
// on the right, run by the CalibrationFlow that the portrait calibration
// screen uses too. The page exists only while UIState::SCALE shows: it is
// built on entry and deleted when the state is left. How it opens depends on
// UIManager::scale_entrance():
// - AT_REST (settings bar Scale): tares once, as the menu's Scale page does,
//   and shows the calibration at rest;
// - CALIBRATE (settings bar Calibrate): a calibration runs from step 1;
// - BOOT (uncalibrated at boot): as CALIBRATE, but Finish, Cancel and Back
//   lead to the dashboard (READY) instead of the settings page.
// While a calibration runs TARE is greyed; leaving the page cancels it.
// Only created together with the landscape dashboard.
class ScaleUIController {
public:
    explicit ScaleUIController(UIManager* manager);

    // Builds the page on SCALE and deletes it on every other state.
    void on_state_changed(UIState new_state);
    // Each UI cycle while SCALE shows, and right after a tare or calibration
    // of the flow completed: the right side when the flow changed, the left
    // side's values at their rates.
    void update();

private:
    // The left side's health rows, read at kHealthIntervalMs.
    struct Health {
        bool calibrated = false;
        float std_dev_g = std::numeric_limits<float>::quiet_NaN();
        bool noise_ok = true;
        float factor = 0.0f;
    };

    void open_page();
    void close_page();

    // Right side: rest or the running step with its values, TARE greyed while
    // a calibration runs. Every value the step shows is written each time
    // (the view keeps the last one otherwise, also from an earlier run).
    void draw_calibration();
    void draw_step_values(const CalibrationFlow& flow);
    // Left side: weight and raw ADC at kLiveIntervalMs, the health rows at
    // kHealthIntervalMs (sooner when refresh_live_ / refresh_health_ are set).
    void show_scale_values();
    void read_health(WeightSensor& sensor);
    float live_weight(WeightSensor& sensor) const;

    void handle_event(lv_event_t* e);
    void handle_click(ScaleControl control);
    void tare();
    void start_calibration();
    void confirm_step();
    void cancel_calibration();
    // After Finish or Cancel: back to rest, or to the dashboard (boot entrance).
    void end_calibration();

    // - / + change the known weight, in step WEIGHT only.
    bool known_weight_editable() const;
    void adjust_known_weight(int signed_steps);
    void open_number_pad();
    void start_jog(int direction);
    void stop_jog();
    static void on_jog_steps(void* context, int signed_steps);

    // Leaving the page deletes the object whose event asked for it, so the
    // state switch runs on the next LVGL cycle (lv_async_call). Until then the
    // page takes no other input. False: not queued.
    bool leave_after_event();
    static void run_leave(void* user_data);
    // Where Back (and, on the boot entrance, Finish and Cancel) lead.
    UIState exit_state() const;

    static void on_page_event(lv_event_t* e);
    CalibrationFlow& flow() const;
    WeightSensor* weight_sensor() const;
    float saved_calibration_weight() const;

    UIManager* ui_manager_;
    ScaleScreen screen_;
    NumberPad number_pad_;
    bool boot_entrance_ = false;  // opened by an uncalibrated boot: leaves to the dashboard
    bool leave_pending_ = false;  // run_leave is queued
    bool jog_active_ = false;     // this page's hold of - / + drives the shared jog

    uint32_t drawn_revision_ = 0;  // the flow's revision() the right side shows
    bool drawn_running_ = false;
    CalibrationStep drawn_step_ = CalibrationStep::EMPTY;

    Health health_;
    uint32_t live_shown_ms_ = 0;    // weight and raw ADC last shown
    uint32_t health_read_ms_ = 0;   // health rows last read
    bool refresh_live_ = true;      // show the live values on the next update, not at the next tick
    bool refresh_health_ = true;    // read the health rows with the next live values
};

#endif  // HW_DISPLAY_NATIVE_LAYOUT
