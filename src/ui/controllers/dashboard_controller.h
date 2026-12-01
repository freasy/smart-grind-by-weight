#pragma once
#include <lvgl.h>
#include "../../config/constants.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include <cstdint>
#include "../../controllers/grind_controller.h"
#include "../../controllers/grind_mode.h"

class UIManager;
enum class UIState;
struct GrindEventData;

// Drives the landscape dashboard (DashboardScreen), which replaces the ready
// and grinding screens when the big display lies flat. Grinding itself stays
// with GrindingUIController: it still handles every grind event, owns the
// grind/pulse buttons (placed in the dashboard's left column) and feeds the
// chart, which GrindingScreen embeds in the dashboard's Graph tab. This class
// fills the columns, follows the profile/mode selection and shows live data.
class DashboardUIController {
public:
    explicit DashboardUIController(UIManager* manager);

    // Creates the dashboard. Call after the grinding screen exists and before
    // the grind buttons are built, so the buttons stay on top.
    void build();
    void on_state_changed(UIState new_state);
    void update(UIState current_state);

    // Grind event callback while the dashboard is in use: the grinding
    // controller handles the event first, then the dashboard shows it.
    static void dispatch_event(const GrindEventData& event_data);

private:
    void enter_ready();
    void enter_grinding();
    void handle_grind_event(const GrindEventData& event_data);

    void select_profile(int index);
    void select_mode(GrindMode mode);

    void rebuild_profile_list();
    void refresh_idle_view(bool force);
    void render_idle_rows();
    void render_grind_rows();
    void render_time_only_idle_rows();
    void render_time_only_grind_rows();
    void record_last_result(float final_weight, uint32_t motor_time_ms);
    uint32_t session_elapsed_ms() const;

    static void on_mode_selected(int index, void* user_data);
    static void on_tab_selected(int index, void* user_data);
    static void on_profile_clicked(lv_event_t* e);
    static void on_target_long_pressed(lv_event_t* e);
    static void on_settings_clicked(lv_event_t* e);

    static DashboardUIController* instance_;

    UIManager* ui_manager_;
    // Weight data (graph, scale and weight rows), off in time-only mode (no
    // load cell): then the middle column is the profile list only, W|T stays
    // on Time and the right column shows the grind time instead of weights.
    bool show_scale_data_ = true;

    // Grind session shown in the live data rows
    uint32_t session_start_ms_ = 0;
    uint32_t session_end_ms_ = 0;   // 0 while the grind runs
    uint32_t pause_start_ms_ = 0;   // purge popup open since (0 = not paused)
    GrindMode session_mode_ = GrindMode::WEIGHT;
    float live_weight_ = 0.0f;
    float live_flow_ = 0.0f;
    uint32_t live_grind_time_ms_ = 0;  // motor time of a time grind (GrindEventData::grind_time_ms)
    GrindPhase live_phase_ = GrindPhase::IDLE;
    bool taring_ = false;

    // Last finished grind, shown on the idle dashboard
    bool has_last_result_ = false;
    GrindMode last_mode_ = GrindMode::WEIGHT;
    float last_weight_ = 0.0f;
    float last_target_weight_ = 0.0f;
    float last_time_s_ = 0.0f;
    int last_pulse_count_ = 0;         // extra pulses after a time grind

    // Profile names the list rows were built from (rebuilt only when they change)
    int listed_count_ = -1;
    char listed_names_[USER_PROFILE_MAX_COUNT][USER_PROFILE_NAME_MAX_LENGTH] = {};

    // What the idle dashboard shows, to redraw only on changes
    int shown_profile_ = -1;
    GrindMode shown_mode_ = GrindMode::WEIGHT;
    float shown_target_ = -1.0f;
    uint32_t last_refresh_ms_ = 0;
};

#endif  // HW_DISPLAY_NATIVE_LAYOUT
