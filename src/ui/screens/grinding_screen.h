#pragma once
#include "grinding_screen_base.h"
#include "grinding_screen_arc.h"
#include "grinding_screen_chart.h"
#include <Preferences.h>
#include "../../controllers/grind_mode.h"

// Unified grinding screen that wraps both implementations
class GrindingScreen : public IGrindingScreen {
private:
    IGrindingScreen* active_screen;
    GrindScreenLayout current_layout;
    GrindingScreenArc arc_screen;
    GrindingScreenChart chart_screen;
    Preferences* preferences;
    GrindMode current_mode;
    bool time_only = false;
    
public:
    GrindingScreen();
    void init(Preferences* prefs);
    void set_layout(GrindScreenLayout layout);
    GrindScreenLayout get_layout() const { return current_layout; }
    
    // IGrindingScreen implementation - delegates to active screen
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
    bool is_visible() const override;
    lv_obj_t* get_screen() const override;
    void add_chart_data_point(float current_weight, float flow_rate, uint32_t current_time_ms) override;
    void reset_chart_data();
    void set_mode(GrindMode mode);
    void set_chart_time_prediction(uint32_t predicted_time_ms);
#if HW_DISPLAY_NATIVE_LAYOUT
    // Shows the grind chart inside `parent` (landscape dashboard) for good; the
    // chart keeps receiving data and settings through this class.
    void embed_chart(lv_obj_t* parent) { chart_screen.embed(parent); }
#endif

    // Time-only mode (no load cell). Call after init() and before create(): the
    // arc layout is used, showing the grind time; the weight chart is never shown.
    void set_time_only(bool enabled);
    void update_grind_time(uint32_t grind_time_ms) { arc_screen.update_grind_time(grind_time_ms); }
    void update_pulse_count(int pulse_count) { arc_screen.update_pulse_count(pulse_count); }

    // ADDED: Public accessors for individual screen objects
    lv_obj_t* get_arc_screen_obj() const { return arc_screen.get_screen(); }
    lv_obj_t* get_chart_screen_obj() const { return chart_screen.get_screen(); }
};
