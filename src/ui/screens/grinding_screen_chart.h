#pragma once
#include <lvgl.h>
#include "grinding_screen_base.h"
#include "../../config/constants.h"

class GrindingScreenChart : public IGrindingScreen {
private:
    lv_obj_t* screen;
    lv_obj_t* profile_label;
    lv_obj_t* weight_spangroup;
    lv_obj_t* chart;
    lv_chart_series_t* weight_series;
    lv_chart_series_t* flow_rate_series;
    bool visible;
    bool time_mode;
    
    // Chart data management
    static const uint16_t MIN_CHART_POINTS = 32;
    static const uint16_t MAX_CHART_POINTS = 1000;
    static constexpr float REFERENCE_FLOW_RATE_GPS = 1.6f;  // Reference flow rate for time prediction
    static const uint32_t DATA_POINT_INTERVAL_MS = SYS_TASK_GRIND_CONTROL_INTERVAL_MS; // Match grind control loop (50Hz)
    uint32_t chart_start_time_ms;
    uint32_t predicted_grind_time_ms;
    uint16_t predicted_chart_points;
    uint32_t predicted_time_override_ms;
    float target_weight_value;
    float max_y_value;
    uint32_t last_data_point_time_ms;
    float target_time_seconds;

    void update_chart_point_configuration();

#if HW_DISPLAY_NATIVE_LAYOUT
    // Set by embed(): the host container decides when the chart is visible.
    bool embedded = false;
    // Every new point redraws the whole chart (shift mode). On the big display
    // that redraw is far slower than the grind loop, so only every Nth sample
    // becomes a point: at most ~10 redraws/s and ~120 points per grind.
    static const uint16_t MIN_SAMPLES_PER_POINT = 5;
    static const uint16_t MAX_DRAWN_POINTS = 120;
    uint16_t samples_per_point = MIN_SAMPLES_PER_POINT;
    uint16_t samples_since_point = 0;
    bool time_mode_applied = false;  // set_time_mode() ran once; later calls with the same mode do nothing
#endif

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
    void add_chart_data_point(float current_weight, float flow_rate, uint32_t current_time_ms) override;
    void set_chart_time_prediction(uint32_t predicted_time_ms);
    void reset_chart_data();
    void set_time_mode(bool enabled);
#if HW_DISPLAY_NATIVE_LAYOUT
    // Moves the chart into another container (the landscape dashboard) and
    // shows only the chart there; show()/hide() no longer apply.
    void embed(lv_obj_t* parent);
#endif

    bool is_visible() const override { return visible; }
    lv_obj_t* get_screen() const override { return screen; }
};
