#pragma once

enum class UIState {
    READY,
    GRINDING,
    GRIND_COMPLETE,
    GRIND_TIMEOUT,
    EDIT,
    MENU,
    SETTINGS,  // landscape settings page (Guition dashboard); the Waveshare never enters it
    PROFILES,  // landscape profiles page (Guition dashboard); the Waveshare never enters it
    SCALE,     // landscape scale + calibrate page (Guition dashboard); the Waveshare never enters it
    CALIBRATION,
    CONFIRM,
    PURGE_CONFIRM,
    AUTOTUNING,
    OTA_UPDATE,
    OTA_UPDATE_FAILED
};

class StateMachine {
private:
    UIState current_state;
    UIState previous_state;

public:
    void init(UIState initial_state = UIState::READY);
    void transition_to(UIState new_state);
    
    UIState get_current_state() const { return current_state; }
    UIState get_previous_state() const { return previous_state; }
    bool is_state(UIState state) const { return current_state == state; }
    // From grind start until the UI is back at READY (purge popup, completion and timeout included)
    bool is_grind_flow() const {
        return current_state == UIState::GRINDING || current_state == UIState::PURGE_CONFIRM ||
               current_state == UIState::GRIND_COMPLETE || current_state == UIState::GRIND_TIMEOUT;
    }
    const char* get_state_name(UIState state) const;
};
