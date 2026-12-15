#include "dashboard_controller.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include <Arduino.h>
#include <cstdio>
#include <cstring>
#include "../../controllers/grind_events.h"
#include "../../controllers/grind_mode_traits.h"
#include "../ui_manager.h"

DashboardUIController* DashboardUIController::instance_ = nullptr;

namespace {
// Live values change faster than they can be read; these limits keep the
// label redraws (and the panel's bandwidth) low.
constexpr uint32_t kIdleRefreshIntervalMs = 200;
constexpr uint32_t kGrindClockIntervalMs = 100;
constexpr int kProfileValueTextSize = 16;

// Data rows of the right column
constexpr int kRowWeight = 0;
constexpr int kRowSecond = 1;
constexpr int kRowThird = 2;
constexpr int kRowFourth = 3;
constexpr int kRowFifth = 4;

const char* phase_label(GrindPhase phase) {
    switch (phase) {
        case GrindPhase::INITIALIZING:
        case GrindPhase::SETUP:
            return "Starting";
        case GrindPhase::TARING:
        case GrindPhase::TARE_CONFIRM:
            return "Taring";
        case GrindPhase::PRIME:
        case GrindPhase::PRIME_SETTLING:
        case GrindPhase::PURGE_CONFIRM:
            return "Purging";
        case GrindPhase::PREDICTIVE:
        case GrindPhase::TIME_GRINDING:
            return "Grinding";
        case GrindPhase::PULSE_DECISION:
        case GrindPhase::PULSE_EXECUTE:
        case GrindPhase::PULSE_SETTLING:
        case GrindPhase::TIME_ADDITIONAL_PULSE:
            return "Pulsing";
        case GrindPhase::FINAL_SETTLING:
            return "Settling";
        case GrindPhase::COMPLETED:
            return "Done";
        case GrindPhase::TIMEOUT:
            return "Stopped";
        default:
            return "-";
    }
}

// The grind clock starts with the motor, not with the button press (taring
// takes about two seconds).
bool is_grinding_phase(GrindPhase phase) {
    switch (phase) {
        case GrindPhase::PRIME:
        case GrindPhase::PREDICTIVE:
        case GrindPhase::TIME_GRINDING:
            return true;
        default:
            return false;
    }
}

void format_weight(char* buffer, size_t size, float grams) {
    std::snprintf(buffer, size, SYS_WEIGHT_DISPLAY_FORMAT, grams);
}
}  // namespace

DashboardUIController::DashboardUIController(UIManager* manager)
    : ui_manager_(manager) {
    instance_ = this;
    // Read once at boot like every other layer (a change needs a restart).
    show_scale_data_ = !manager->hardware_manager || manager->hardware_manager->has_load_cell();
}

void DashboardUIController::build() {
    DashboardScreen::Handlers handlers{};
    handlers.on_mode_selected = on_mode_selected;
    handlers.on_tab_selected = on_tab_selected;
    handlers.on_profile_clicked = on_profile_clicked;
    handlers.on_target_long_pressed = on_target_long_pressed;
    handlers.on_settings_clicked = on_settings_clicked;
    handlers.user_data = this;

    ui_manager_->dashboard_screen.create(handlers, show_scale_data_);
    if (!show_scale_data_) {
        ui_manager_->dashboard_screen.set_mode_switch_available(false);  // time only without a load cell
    }
    if (show_scale_data_) {
        ui_manager_->grinding_screen.embed_chart(ui_manager_->dashboard_screen.get_graph_container());
    }
}

void DashboardUIController::dispatch_event(const GrindEventData& event_data) {
    GrindingUIController::dispatch_event(event_data);
    if (instance_) {
        instance_->handle_grind_event(event_data);
    }
}

void DashboardUIController::on_state_changed(UIState new_state) {
    DashboardScreen& screen = ui_manager_->dashboard_screen;
    bool shows_dashboard = true;

    switch (new_state) {
        case UIState::READY:
            enter_ready();
            break;
        case UIState::GRINDING:
            enter_grinding();
            break;
        case UIState::GRIND_COMPLETE:
        case UIState::GRIND_TIMEOUT:
            if (session_end_ms_ == 0) {
                session_end_ms_ = millis();
            }
            screen.set_idle_controls_enabled(false);
            break;
        case UIState::PURGE_CONFIRM:
            // The purge popup is full-screen; the grind clock pauses meanwhile.
            pause_start_ms_ = millis();
            shows_dashboard = false;
            break;
        default:
            shows_dashboard = false;
            break;
    }

    if (shows_dashboard) {
        // UIManager showed the portrait-style screen for this state; the
        // dashboard takes its place.
        ui_manager_->ready_screen.hide();
        ui_manager_->grinding_screen.hide();
        screen.show();
    } else {
        screen.hide();
    }

    if (ui_manager_->grinding_controller_) {
        ui_manager_->grinding_controller_->set_buttons_center_x(shows_dashboard ? screen.left_column_center_x() : 0);
    }
}

void DashboardUIController::enter_ready() {
    UIManager& ui = *ui_manager_;
    // Leaving the menu selects the (hidden) MENU tab of the ready screen; the
    // dashboard has no such tab, so the selected profile is the active tab.
    ui.current_tab = ui.profile_controller->get_current_profile();
    ui.ready_screen.set_active_tab(ui.current_tab);

    pause_start_ms_ = 0;
    rebuild_profile_list();
    refresh_idle_view(true);
    ui.dashboard_screen.set_middle_tab(DashboardScreen::MiddleTab::PROFILES);
    ui.dashboard_screen.set_idle_controls_enabled(true);
}

void DashboardUIController::enter_grinding() {
    UIManager& ui = *ui_manager_;
    if (pause_start_ms_ != 0) {
        // Back from the purge popup: same grind, the clock skips the pause.
        if (session_start_ms_ != 0) {
            session_start_ms_ += millis() - pause_start_ms_;
        }
        pause_start_ms_ = 0;
    } else {
        session_start_ms_ = 0;  // set when the motor starts
        live_grind_time_ms_ = 0;
        session_end_ms_ = 0;
        session_mode_ = ui.current_mode;
        live_weight_ = 0.0f;
        live_flow_ = 0.0f;
        live_phase_ = GrindPhase::INITIALIZING;
        taring_ = false;
        ui.dashboard_screen.set_middle_tab(DashboardScreen::MiddleTab::GRAPH);
    }

    ui.dashboard_screen.set_idle_controls_enabled(false);
    char target_text[kProfileValueTextSize];
    format_ready_value(target_text, sizeof(target_text), session_mode_,
                       get_current_profile_target(*ui.profile_controller, session_mode_));
    ui.dashboard_screen.show_profile(ui.profile_controller->get_current_name(), target_text);
    render_grind_rows();
}

void DashboardUIController::update(UIState current_state) {
    if (!ui_manager_->dashboard_screen.is_visible()) {
        return;
    }

    const uint32_t now = millis();
    if (current_state == UIState::READY) {
        if (now - last_refresh_ms_ >= kIdleRefreshIntervalMs) {
            last_refresh_ms_ = now;
            refresh_idle_view(false);
        }
    } else if (current_state == UIState::GRINDING || current_state == UIState::GRIND_COMPLETE) {
        // Grind events arrive at the grind loop rate (50 Hz); the rows are
        // redrawn at a readable rate instead, which also moves the clock.
        if (now - last_refresh_ms_ >= kGrindClockIntervalMs) {
            last_refresh_ms_ = now;
            render_grind_rows();
        }
    }
}

void DashboardUIController::handle_grind_event(const GrindEventData& event_data) {
    DashboardScreen& screen = ui_manager_->dashboard_screen;
    if (!screen.is_visible()) {
        return;  // purge popup or another full-screen state
    }

    switch (event_data.event) {
        case UIGrindEvent::PHASE_CHANGED:
        case UIGrindEvent::PROGRESS_UPDATED:
            if (ui_manager_->state_machine->is_state(UIState::READY)) {
                return;
            }
            live_phase_ = event_data.phase;
            if (session_start_ms_ == 0 && is_grinding_phase(live_phase_)) {
                session_start_ms_ = millis();
            }
            taring_ = event_data.show_taring_text;
            if (!taring_) {
                live_weight_ = event_data.current_weight;
            }
            if (event_data.event == UIGrindEvent::PROGRESS_UPDATED) {
                live_flow_ = event_data.flow_rate > 0.0f ? event_data.flow_rate : 0.0f;
            }
            live_grind_time_ms_ = event_data.grind_time_ms;
            break;  // drawn by update() at the clock rate
        case UIGrindEvent::COMPLETED:
            live_phase_ = GrindPhase::COMPLETED;
            taring_ = false;
            live_weight_ = event_data.final_weight;
            live_flow_ = 0.0f;
            live_grind_time_ms_ = event_data.grind_time_ms;
            last_pulse_count_ = event_data.pulse_count;  // repeated after every extra time-mode pulse
            record_last_result(event_data.final_weight, event_data.grind_time_ms);
            render_grind_rows();
            break;
        case UIGrindEvent::TIMEOUT:
            live_phase_ = GrindPhase::TIMEOUT;
            taring_ = false;
            live_weight_ = event_data.error_weight;
            live_flow_ = 0.0f;
            screen.show_error(event_data.error_message ? event_data.error_message : "Error");
            render_grind_rows();
            break;
        default:
            break;
    }
}

void DashboardUIController::select_profile(int index) {
    UIManager& ui = *ui_manager_;
    if (!ui.state_machine->is_state(UIState::READY) || index < 0 ||
        index >= ui.profile_controller->get_home_profile_count()) {
        return;
    }
    ui.ready_screen.set_active_tab(index);
    if (ui.ready_controller_) {
        ui.ready_controller_->handle_tab_change(index);
    }
    refresh_idle_view(true);
}

void DashboardUIController::select_mode(GrindMode mode) {
    UIManager& ui = *ui_manager_;
    // Without a load cell only time grinds exist (the switch is greyed); a
    // WEIGHT mode here would leave GRIND doing nothing.
    if (ui.profile_controller->is_time_only()) {
        ui.dashboard_screen.set_mode(GrindMode::TIME);
        return;
    }
    if (!ui.state_machine->is_state(UIState::READY)) {
        ui.dashboard_screen.set_mode(ui.current_mode);
        return;
    }
    if (mode == ui.current_mode) {
        return;
    }

    ui.current_mode = mode;
    ui.profile_controller->set_grind_mode(mode);
    ui.grinding_screen.set_mode(mode);
    if (ui.ready_controller_) {
        ui.ready_controller_->refresh_profiles();
    }
    if (ui.grinding_controller_) {
        ui.grinding_controller_->update_grind_button_icon();  // time mode uses the accent colour
    }
    refresh_idle_view(true);
}

void DashboardUIController::rebuild_profile_list() {
    const ProfileController& profiles = *ui_manager_->profile_controller;
    const GrindMode mode = ui_manager_->current_mode;
    const int count = profiles.get_home_profile_count();

    // Coming back from a grind changes nothing in the list: keep the rows (a
    // rebuild redraws the middle column). Targets and the selection are
    // refreshed by refresh_idle_view().
    bool unchanged = count == listed_count_;
    for (int i = 0; unchanged && i < count; ++i) {
        unchanged = std::strncmp(listed_names_[i], profiles.get_profile_name(i), USER_PROFILE_NAME_MAX_LENGTH) == 0;
    }
    if (unchanged) {
        return;
    }
    listed_count_ = count;
    for (int i = 0; i < count; ++i) {
        std::strncpy(listed_names_[i], profiles.get_profile_name(i), USER_PROFILE_NAME_MAX_LENGTH - 1);
        listed_names_[i][USER_PROFILE_NAME_MAX_LENGTH - 1] = '\0';
    }

    const char* names[USER_PROFILE_MAX_COUNT];
    char value_texts[USER_PROFILE_MAX_COUNT][kProfileValueTextSize];
    const char* values[USER_PROFILE_MAX_COUNT];
    for (int i = 0; i < count; ++i) {
        names[i] = profiles.get_profile_name(i);
        format_ready_value(value_texts[i], sizeof(value_texts[i]), mode, get_profile_target(profiles, mode, i));
        values[i] = value_texts[i];
    }
    ui_manager_->dashboard_screen.rebuild_profile_rows(names, values, count);
    shown_profile_ = -1;  // row colours are set by the next refresh
}

void DashboardUIController::refresh_idle_view(bool force) {
    UIManager& ui = *ui_manager_;
    const ProfileController& profiles = *ui.profile_controller;
    const int profile = profiles.get_current_profile();
    const GrindMode mode = ui.current_mode;
    const float target = get_current_profile_target(profiles, mode);

    // Profile, mode or target can also change from Bluetooth or a swipe.
    if (force || profile != shown_profile_ || mode != shown_mode_ || target != shown_target_) {
        shown_profile_ = profile;
        shown_mode_ = mode;
        shown_target_ = target;

        char text[kProfileValueTextSize];
        format_ready_value(text, sizeof(text), mode, target);
        ui.dashboard_screen.show_profile(profiles.get_current_name(), text);
        ui.dashboard_screen.show_grinder_setting(profiles.get_grinder_setting(profile));
        ui.dashboard_screen.set_mode(mode);

        const int rows = ui.dashboard_screen.get_profile_row_count();
        for (int i = 0; i < rows; ++i) {
            format_ready_value(text, sizeof(text), mode, get_profile_target(profiles, mode, i));
            ui.dashboard_screen.update_profile_row(i, text, i == profile);
        }
    }

    render_idle_rows();
}

void DashboardUIController::render_idle_rows() {
    if (!show_scale_data_) {
        render_time_only_idle_rows();
        return;
    }

    UIManager& ui = *ui_manager_;
    DashboardScreen& screen = ui.dashboard_screen;
    char text[24];

    WeightSensor* sensor = ui.hardware_manager ? ui.hardware_manager->get_weight_sensor() : nullptr;
    format_weight(text, sizeof(text), sensor ? sensor->get_display_weight() : 0.0f);
    screen.set_data_row(kRowWeight, "Scale", text);
    screen.set_data_row(kRowSecond, "Mode", get_grind_mode_traits(ui.current_mode).name);

    if (!has_last_result_) {
        screen.set_data_row(kRowThird, "Last", "-");
        screen.set_data_row(kRowFourth, nullptr, nullptr);
    } else {
        format_weight(text, sizeof(text), last_weight_);
        screen.set_data_row(kRowThird, "Last", text);
        if (last_mode_ == GrindMode::WEIGHT) {
            std::snprintf(text, sizeof(text), "%+.1fg", last_weight_ - last_target_weight_);
            screen.set_data_row(kRowFourth, "Diff", text);
        } else {
            std::snprintf(text, sizeof(text), "%.1fs", last_time_s_);
            screen.set_data_row(kRowFourth, "Time", text);
        }
    }
    screen.set_data_row(kRowFifth, nullptr, nullptr);
}

// Time-only mode: no scale, no mode choice; the last grind's motor time and
// its extra pulses.
void DashboardUIController::render_time_only_idle_rows() {
    DashboardScreen& screen = ui_manager_->dashboard_screen;
    char text[24];

    screen.set_data_row(kRowWeight, nullptr, nullptr);
    screen.set_data_row(kRowSecond, nullptr, nullptr);
    if (!has_last_result_) {
        screen.set_data_row(kRowThird, "Last", "-");
        screen.set_data_row(kRowFourth, nullptr, nullptr);
    } else {
        std::snprintf(text, sizeof(text), "%.1fs", last_time_s_);
        screen.set_data_row(kRowThird, "Last", text);
        if (last_pulse_count_ > 0) {
            std::snprintf(text, sizeof(text), "+%d", last_pulse_count_);
            screen.set_data_row(kRowFourth, "Pulses", text);
        } else {
            screen.set_data_row(kRowFourth, nullptr, nullptr);
        }
    }
    screen.set_data_row(kRowFifth, nullptr, nullptr);
}

void DashboardUIController::render_grind_rows() {
    if (!show_scale_data_) {
        render_time_only_grind_rows();
        return;
    }

    DashboardScreen& screen = ui_manager_->dashboard_screen;
    GrindController* grind = ui_manager_->grind_controller;
    char text[24];

    if (taring_) {
        screen.set_data_row(kRowWeight, "Weight", "TARE");
    } else {
        format_weight(text, sizeof(text), live_weight_);
        screen.set_data_row(kRowWeight, "Weight", text);
    }
    std::snprintf(text, sizeof(text), "%.1fg/s", live_flow_);
    screen.set_data_row(kRowSecond, "Flow", text);

    std::snprintf(text, sizeof(text), "%.1fs", session_elapsed_ms() / 1000.0f);
    screen.set_data_row(kRowThird, "Time", text);

    screen.set_data_row(kRowFourth, "Phase", phase_label(live_phase_));

    const int pulses = !grind ? 0
                       : session_mode_ == GrindMode::TIME ? grind->get_additional_pulse_count()
                                                          : grind->get_pulse_attempts();
    std::snprintf(text, sizeof(text), "%d", pulses);
    screen.set_data_row(kRowFifth, "Pulses", text);
}

// Time-only mode: the motor time against the target ("3.2/5.0s"), the phase
// and the extra pulses.
void DashboardUIController::render_time_only_grind_rows() {
    DashboardScreen& screen = ui_manager_->dashboard_screen;
    GrindController* grind = ui_manager_->grind_controller;
    char text[24];

    screen.set_data_row(kRowWeight, nullptr, nullptr);
    screen.set_data_row(kRowSecond, nullptr, nullptr);

    const float target_s = grind ? grind->get_session_descriptor().target_time_ms / 1000.0f : 0.0f;
    std::snprintf(text, sizeof(text), "%.1f/%.1fs", live_grind_time_ms_ / 1000.0f, target_s);
    screen.set_data_row(kRowThird, "Time", text);
    screen.set_data_row(kRowFourth, "Phase", phase_label(live_phase_));
    std::snprintf(text, sizeof(text), "%d", grind ? grind->get_additional_pulse_count() : 0);
    screen.set_data_row(kRowFifth, "Pulses", text);
}

void DashboardUIController::record_last_result(float final_weight, uint32_t motor_time_ms) {
    const GrindSessionDescriptor& session = ui_manager_->grind_controller->get_session_descriptor();
    has_last_result_ = true;
    last_mode_ = session.mode;
    last_weight_ = final_weight;
    last_target_weight_ = session.target_weight;
    // A time grind reports its measured motor time; a weight grind has the clock.
    last_time_s_ = (session.mode == GrindMode::TIME && motor_time_ms > 0) ? motor_time_ms / 1000.0f
                                                                           : session_elapsed_ms() / 1000.0f;
}

uint32_t DashboardUIController::session_elapsed_ms() const {
    if (session_start_ms_ == 0) {
        return 0;
    }
    const uint32_t end = session_end_ms_ != 0 ? session_end_ms_ : millis();
    const uint32_t elapsed = end - session_start_ms_;
    // A time grind stops the motor at the target; the scale then settles for
    // a moment before the grind reports completion.
    if (session_mode_ == GrindMode::TIME) {
        const uint32_t target_ms = ui_manager_->grind_controller->get_session_descriptor().target_time_ms;
        if (target_ms > 0 && elapsed > target_ms) {
            return target_ms;
        }
    }
    return elapsed;
}

void DashboardUIController::on_mode_selected(int index, void* user_data) {
    if (auto* controller = static_cast<DashboardUIController*>(user_data)) {
        controller->select_mode(index == 1 ? GrindMode::TIME : GrindMode::WEIGHT);
    }
}

void DashboardUIController::on_tab_selected(int index, void* user_data) {
    if (auto* controller = static_cast<DashboardUIController*>(user_data)) {
        controller->ui_manager_->dashboard_screen.set_middle_tab(static_cast<DashboardScreen::MiddleTab>(index));
    }
}

void DashboardUIController::on_profile_clicked(lv_event_t* e) {
    auto* controller = static_cast<DashboardUIController*>(lv_event_get_user_data(e));
    auto* row = static_cast<lv_obj_t*>(lv_event_get_current_target(e));
    if (controller && row) {
        controller->select_profile(static_cast<int>(reinterpret_cast<intptr_t>(lv_obj_get_user_data(row))));
    }
}

void DashboardUIController::on_target_long_pressed(lv_event_t* e) {
    auto* controller = static_cast<DashboardUIController*>(lv_event_get_user_data(e));
    if (controller && controller->ui_manager_->state_machine->is_state(UIState::READY)) {
        controller->ui_manager_->open_profiles_page(true);  // all values of the active profile
    }
}

void DashboardUIController::on_settings_clicked(lv_event_t* e) {
    auto* controller = static_cast<DashboardUIController*>(lv_event_get_user_data(e));
    if (controller && controller->ui_manager_->state_machine->is_state(UIState::READY)) {
        controller->ui_manager_->switch_to_state(controller->ui_manager_->settings_home_state());
    }
}

#endif  // HW_DISPLAY_NATIVE_LAYOUT
