#pragma once
#include "grind_controller.h"

// Event types that GrindController can emit to UIManager
enum class UIGrindEvent {
    PHASE_CHANGED,    // Tare started/completed, grinding phases changed
    PROGRESS_UPDATED, // Weight/progress changes during grinding
    COMPLETED,        // Grind completed successfully
    TIMEOUT,          // Grind timed out with phase info
    STOPPED,          // Grind stopped by user or error
    BACKGROUND_CHANGE,// Background color change for grinder activity indication
    PULSE_AVAILABLE,  // Time mode completion - pulses can be requested
    PULSE_STARTED,    // Additional pulse started
    PULSE_COMPLETED   // Additional pulse finished, weight updated
};

// Data payload for grind events
struct GrindEventData {
    UIGrindEvent event;
    GrindPhase phase;
    GrindMode mode;
    float current_weight;
    int progress_percent;
    const char* phase_display_text;
    bool show_taring_text;
    float flow_rate;              // For PROGRESS_UPDATED event
    uint32_t grind_time_ms;       // TIME mode: motor time of the main grind so far (without extra pulses)
    
    // Additional data for specific events
    float final_weight;           // For COMPLETED event
    const char* error_message;    // For TIMEOUT/ERROR event
    float error_weight;           // For TIMEOUT/ERROR event
    int error_progress;           // For TIMEOUT/ERROR event
    bool background_active;       // For BACKGROUND_CHANGE event
    
    // Pulse-specific data
    int pulse_count;              // Number of additional pulses performed
    uint32_t pulse_duration_ms;   // Duration of current/last pulse
    bool can_pulse;               // Whether additional pulses are allowed

    // Delivery bookkeeping, set by GrindController::emit_ui_event()
    uint32_t sequence;            // Order of all events (progress included)
    uint32_t state_sequence;      // State events only: consecutive, so a lost one shows as a gap
    bool resync;                  // Rebuilt from the controller's phase after an event was lost
};

// PROGRESS_UPDATED as queued for the UI task: only the fields progress carries,
// so the progress queue can hold one sample per grind control cycle cheaply.
// GrindController expands it back to a GrindEventData on the UI task.
struct GrindProgressSample {
    uint32_t sequence;
    GrindPhase phase;
    GrindMode mode;
    float current_weight;
    float flow_rate;
    int progress_percent;
    uint32_t grind_time_ms;
    bool show_taring_text;
};
