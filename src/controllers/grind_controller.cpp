#include "grind_controller.h"
#include "grind_events.h"
#include "../hardware/circular_buffer_math/circular_buffer_math.h"
#include "../config/constants.h"
#include "../system/diagnostics_controller.h"
#include "../system/statistics_manager.h"
#include <Arduino.h>
#include <esp_system.h>
#include <cstdarg>
#include <cstring>
#include <cmath>
#include <algorithm>

#if defined(DEBUG_ENABLE_LOADCELL_MOCK) && (DEBUG_ENABLE_LOADCELL_MOCK != 0)
#include "../hardware/mock_hx711_driver.h"
#endif

// UI event queue size
#define UI_EVENT_QUEUE_SIZE 10
#define UI_PROGRESS_QUEUE_SIZE 16  // progress samples (20 ms apart): 320 ms of UI lag before the oldest is dropped

// Flash operation queue size
#define FLASH_OP_QUEUE_SIZE 5

static constexpr float NO_WEIGHT_DELIVERED_THRESHOLD_G = 0.2f;

void GrindController::init(WeightSensor* lc, Grinder* gr, Preferences* prefs) {
    weight_sensor = lc;
    grinder = gr;
    preferences = prefs;
    phase = GrindPhase::IDLE;
    tolerance = GRIND_ACCURACY_TOLERANCE_G;
    current_profile_id = 0;
    force_measurement_log = false;
    target_time_ms = 0;
    time_grind_start_ms = 0;
    mode = GrindMode::WEIGHT;
    grinder_purge_mode_for_session = static_cast<GrinderPurgeMode>(GRIND_PURGE_MODE_DEFAULT);
    grinder_purge_amount_g_for_session = GRIND_PURGE_AMOUNT_DEFAULT_G;
    last_error_message[0] = '\0';
    last_session_result_ = GrindSessionResult::UNKNOWN;
    control_loop_paused_ = false;

    mechanical_anomaly_count_ = 0;
    last_mechanical_event_ms_ = 0;
    last_mechanical_weight_ = 0.0f;
    mechanical_monitor_initialized_ = false;

    // Initialize grind freshness tracking
    grinder_purged_since_boot = false;
    last_purge_runtime_ms = 0;
    if (preferences) {
        last_purge_runtime_ms = preferences->getULong64(PREF_KEY_LAST_GRIND_RUNTIME, 0);
    }

    // Set up grinder background indicator callback (if enabled)
    if (grinder) {
#if DEBUG_ENABLE_GRINDER_BACKGROUND_INDICATOR
        grinder->set_ui_event_callback([this](const GrindEventData& event_data) {
            // Forward grinder background events to our existing UI event queue
            if (event_data.event == UIGrindEvent::BACKGROUND_CHANGE) {
                this->emit_ui_event(event_data);
            }
        });
#else
        // Background indicator disabled - set empty callback
        grinder->set_ui_event_callback(nullptr);
#endif
    }
    
    // Initialize the grind logger
    if (!grind_logger.init(preferences)) {
        LOG_BLE("Warning: Grind logging disabled due to initialization failure\n");
    }
    
    // RealtimeController removed - functionality moved to FreeRTOS WeightSamplingTask and GrindControlTask
    
    // Initialize UI event system
    ui_event_callback = nullptr;
    ui_ready_for_setup = false;
    
    // Initialize thread-safe UI event queue
    ui_event_queue = xQueueCreate(UI_EVENT_QUEUE_SIZE, sizeof(GrindEventData));
    ui_progress_queue = xQueueCreate(UI_PROGRESS_QUEUE_SIZE, sizeof(GrindProgressSample));
    if (!ui_event_queue || !ui_progress_queue) {
        LOG_BLE("ERROR: Failed to create UI event queues\n");
    } else {
        LOG_BLE("UI event queues created successfully\n");
    }
    
    // Initialize thread-safe flash operation queue
    flash_op_queue = xQueueCreate(FLASH_OP_QUEUE_SIZE, sizeof(FlashOpRequest));
    if (!flash_op_queue) {
        LOG_BLE("ERROR: Failed to create flash operation queue\n");
    } else {
        LOG_BLE("Flash operation queue created successfully\n");
    }
    
    // Initialize thread-safe log message queue
    log_queue = xQueueCreate(LOG_QUEUE_SIZE, sizeof(LogMessage));
    if (!log_queue) {
        LOG_BLE("ERROR: Failed to create log message queue\n");
    } else {
        LOG_BLE("Log message queue created successfully\n");
    }

    strategy_context.controller = this;
    active_strategy = nullptr;

    // Load motor response latency from preferences
    load_motor_latency();

    // A grind that was still running when the grinder restarted
    if (preferences && preferences->getBool(PREF_KEY_GRIND_RUNNING, false)) {
        interrupted_grind_at_boot_ = true;
        grind_running_flag_ = true;
        LOG_BLE("[GRIND] The last grind was interrupted by a restart (reset reason %d)\n",
                static_cast<int>(esp_reset_reason()));
        set_grind_running_flag(false);
    }
}

void GrindController::set_grind_running_flag(bool running) {
    if (!preferences || grind_running_flag_ == running) {
        return;  // one NVS write at grind start and one at its end
    }
    grind_running_flag_ = running;
    preferences->putBool(PREF_KEY_GRIND_RUNNING, running);
}

bool GrindController::take_interrupted_grind_notice() {
    const bool interrupted = interrupted_grind_at_boot_;
    interrupted_grind_at_boot_ = false;
    return interrupted;
}

void GrindController::start_grind(float target, uint32_t time_ms, GrindMode grind_mode) {
    LOG_BLE("[%lums CONTROLLER] start_grind() called with target=%.1fg, time=%lums, mode=%s\n",
            millis(), target, (unsigned long)time_ms, grind_mode == GrindMode::TIME ? "TIME" : "WEIGHT");
    if (!weight_sensor || !grinder) return;
    if (!load_cell_installed_ && grind_mode != GrindMode::TIME) {
        LOG_BLE("ERROR: Cannot start a weight grind without a load cell (time-only mode)\n");
        return;
    }
    if (load_cell_installed_ && weight_sensor->has_hardware_fault()) {
        LOG_BLE("ERROR: Cannot start grind - load cell hardware fault detected (%d)\n",
                static_cast<int>(weight_sensor->get_hardware_fault()));
        return;
    }
    
    target_weight = target;
    target_time_ms = time_ms;
    mode = grind_mode;

    // Read grinder purge settings from preferences (always run for weight mode)
    grinder_purge_mode_for_session = static_cast<GrinderPurgeMode>(GRIND_PURGE_MODE_DEFAULT);
    grinder_purge_amount_g_for_session = GRIND_PURGE_AMOUNT_DEFAULT_G;
    if (preferences) {
        int purge_mode_int = preferences->getInt(PREF_KEY_GRINDER_MODE, GRIND_PURGE_MODE_DEFAULT);
        grinder_purge_mode_for_session = static_cast<GrinderPurgeMode>(purge_mode_int);
        float configured_amount = preferences->getFloat(PREF_KEY_GRINDER_AMOUNT_G, GRIND_PURGE_AMOUNT_DEFAULT_G);
        configured_amount = std::clamp(configured_amount, GRIND_PURGE_AMOUNT_MIN_G, GRIND_PURGE_AMOUNT_MAX_G);
        grinder_purge_amount_g_for_session = configured_amount;
    }

    start_time = millis();
    pulse_attempts = 0;
    timeout_phase = GrindPhase::IDLE; // Initialize timeout phase
    timeout_pause_start = 0;
    timeout_offset_ms = 0;
    last_session_result_ = GrindSessionResult::UNKNOWN;
    // Load cell now runs at constant high speed - no mode switching needed
    
    
    grind_latency_ms = 0;
    predictive_end_weight = 0;
    final_weight = 0;
    motor_stop_target_weight = GRIND_UNDERSHOOT_TARGET_G; // Start with a safe default

    time_grind_start_ms = 0;
    time_grind_elapsed_ms_ = 0;

    flow_start_confirmed = false;

    // Initialize dynamic pulse algorithm variables
    pulse_flow_rate = 0.0f;
    
    // Initialize loop counters
    current_phase_loop_count = 0;
    
    // Initialize measurement state tracking for logger
    last_logged_weight = 0.0f;
    last_logged_time = millis();
    force_measurement_log = false;

    // Reset UI acknowledgment flag for new grind
    ui_ready_for_setup = false;

    // Reset flash operation flag for new grind
    session_end_flash_queued = false;

    last_error_message[0] = '\0';

    session_descriptor.mode = mode;
    session_descriptor.target_weight = target_weight;
    session_descriptor.target_time_ms = target_time_ms;
    session_descriptor.tolerance = tolerance;
    session_descriptor.profile_id = current_profile_id;
    session_descriptor.load_cell = load_cell_installed_;

    // Initialize pulse tracking
    additional_pulse_count = 0;
    pulse_duration_ms = GRIND_TIME_PULSE_DURATION_MS;
    control_loop_paused_ = false;

    reset_mechanical_anomaly_count();

    if (diagnostics_controller_) {
        diagnostics_controller_->reset_diagnostic(DiagnosticCode::MECHANICAL_INSTABILITY);
    }

    if (mode == GrindMode::WEIGHT) {
        active_strategy = static_cast<IGrindStrategy*>(&weight_strategy);
    } else if (mode == GrindMode::TIME) {
        active_strategy = static_cast<IGrindStrategy*>(&time_strategy);
    } else {
        active_strategy = nullptr;
    }

    set_grind_running_flag(true);

    // Start with INITIALIZING phase - this emits immediate UI event
    // Create minimal loop_data for initial phase transition
    GrindLoopData loop_data = {};
    loop_data.now = millis();
    loop_data.timestamp_ms = loop_data.now - start_time;
    loop_data.current_weight = weight_sensor ? weight_sensor->get_weight_low_latency() : 0.0f;

    if (active_strategy) {
        active_strategy->on_enter(session_descriptor, strategy_context, loop_data);
    }
    
    switch_phase(GrindPhase::INITIALIZING, loop_data);
}

void GrindController::user_tare_request() {
    // Tare request is now handled automatically when grinding starts
    // This function is kept for compatibility but does nothing
}

void GrindController::return_to_idle() {
    // This is called by the UI to acknowledge a completed or timed-out grind
    // and return the controller to the IDLE state.
    if (phase == GrindPhase::COMPLETED || phase == GrindPhase::TIMEOUT) {
        LOG_BLE("[%lums CONTROLLER] UI acknowledged completion/timeout, returning to IDLE.\n", millis());
        time_grind_start_ms = 0;
        target_time_ms = 0;
        grinder_purge_mode_for_session = static_cast<GrinderPurgeMode>(GRIND_PURGE_MODE_DEFAULT);
        grinder_purge_amount_g_for_session = GRIND_PURGE_AMOUNT_DEFAULT_G;
        last_error_message[0] = '\0';
        if (active_strategy) {
            active_strategy->on_exit(session_descriptor, strategy_context);
            active_strategy = nullptr;
        }
        switch_phase(GrindPhase::IDLE);  // No loop_data needed for IDLE transition
    }
    // If already IDLE, do nothing. If in another active state, this method shouldn't be called.
}

void GrindController::stop_grind() {
    if (!grinder) return;

    // The user's STOP: the motor runs out as at a normal end, and the brake
    // follows after the coast time. Automatic safety stops brake at once.
    grinder->coast_stop();
    
    // Cancelled grinds just discard PSRAM data and go to IDLE
    grind_logger.discard_current_session();
    
    LOG_BLE("--- GRIND STOPPED BY USER ---\n");

    time_grind_start_ms = 0;
    target_time_ms = 0;
    grinder_purge_mode_for_session = static_cast<GrinderPurgeMode>(GRIND_PURGE_MODE_DEFAULT);
    grinder_purge_amount_g_for_session = GRIND_PURGE_AMOUNT_DEFAULT_G;
    last_error_message[0] = '\0';
    if (active_strategy) {
        active_strategy->on_exit(session_descriptor, strategy_context);
        active_strategy = nullptr;
    }
    switch_phase(GrindPhase::IDLE);  // No loop_data needed for IDLE transition
}

void GrindController::continue_from_purge() {
    // Called by UI when user confirms purge completion
    if (phase != GrindPhase::PURGE_CONFIRM) {
        LOG_BLE("[%lums CONTROLLER] Warning: continue_from_purge() called in wrong phase: %s\n",
                millis(), get_phase_name());
        return;
    }

    LOG_BLE("[%lums CONTROLLER] User confirmed purge, continuing to PREDICTIVE\n", millis());

    // Add time spent in PURGE_CONFIRM to timeout offset (exclude from timeout calculation)
    if (timeout_pause_start > 0) {
        unsigned long pause_duration = millis() - timeout_pause_start;
        timeout_offset_ms += pause_duration;
        LOG_BLE("[%lums CONTROLLER] Excluding %lums pause time from timeout (total offset: %lums)\n",
                millis(), pause_duration, timeout_offset_ms);
        timeout_pause_start = 0;
    }

    // Start motor and transition to predictive grinding
    if (grinder) {
        grinder->start();
    }
    time_grind_start_ms = millis();
    switch_phase(GrindPhase::PREDICTIVE);  // No loop_data needed for phase transition
}

void GrindController::update() {
    if (!is_active()) return;
    
    unsigned long now = millis();
    
    // Calculate all measurement values once at the start - pass to methods to avoid redundant calculations
    GrindLoopData loop_data = {};
    loop_data.now = now;
    loop_data.timestamp_ms = now - start_time;  // Relative to session start
    // Without a load cell nothing is sampled: all weight values stay 0.
    const bool read_weight = weight_sensor && load_cell_installed_;
    loop_data.current_weight = read_weight ? weight_sensor->get_weight_low_latency() : 0.0f;
    loop_data.display_weight = read_weight ? weight_sensor->get_display_weight() : 0.0f;
    loop_data.motor_is_on = grinder ? (grinder->is_grinding() ? 1 : 0) : 0;
    loop_data.phase_id = get_current_phase_id();
    loop_data.flow_rate = read_weight ? weight_sensor->get_flow_rate() : 0.0f;
    loop_data.weight_delta = loop_data.current_weight - last_logged_weight;

    if (control_loop_paused_) {
        emit_progress_update(loop_data);

        // Keep measurement baseline aligned for when logging resumes
        last_logged_weight = loop_data.current_weight;
        last_logged_time = loop_data.now;
        return;
    }
    
    // Increment loop counter for current phase performance tracking
    current_phase_loop_count = current_phase_loop_count + 1;

    if (phase == GrindPhase::TIME_GRINDING && time_grind_start_ms != 0) {
        time_grind_elapsed_ms_ = static_cast<uint32_t>(now - time_grind_start_ms);
    }

    monitor_mechanical_instability(loop_data);
    
    switch (phase) {
        case GrindPhase::INITIALIZING:
            // Wait for UI to acknowledge the phase transition before proceeding
            if (ui_ready_for_setup) {
                LOG_UI_DEBUG("UI acknowledged INITIALIZING phase, proceeding to SETUP\n");
                switch_phase(GrindPhase::SETUP, loop_data);
            }
            break;
            
        case GrindPhase::SETUP: {
            // Snapshot pre-tare weight so we can log the initial Cup state
            float pre_tare_weight = read_weight ? weight_sensor->get_weight_low_latency() : 0.0f;

            // Start logging immediately (synchronous PSRAM setup only)
            grind_logger.start_grind_session(session_descriptor, pre_tare_weight);

            // Initialize logging event for upcoming TARING phase
            memset(&event_in_progress, 0, sizeof(GrindEvent));
            if (session_descriptor.mode == GrindMode::TIME) {
                event_in_progress.event_flags |= GRIND_EVENT_FLAG_TIME_MODE;
            }

            if (!load_cell_installed_) {
                // Time-only mode: nothing to tare or settle, grind right away.
                grinder->start();
                time_grind_start_ms = loop_data.now;
                switch_phase(GrindPhase::TIME_GRINDING, loop_data);
            } else {
                switch_phase(GrindPhase::TARING, loop_data);
            }
            break;
        }
            
        case GrindPhase::TARING:
            if (weight_sensor->start_nonblocking_tare()) {
                LOG_LOADCELL_DEBUG("Non-blocking tare started\n");
                switch_phase(GrindPhase::TARE_CONFIRM, loop_data);
            }
            break;
            
        case GrindPhase::TARE_CONFIRM:
            // Check if tare is complete
            if (!weight_sensor->is_tare_in_progress()) {
                // Double confirm weights are settled
                if (weight_sensor->is_settled()) {
                    if (!grinder->is_grinding()) {
                        grinder->start();  // Ensure motor is running
                    }
                    time_grind_start_ms = loop_data.now;
                    if (mode == GrindMode::TIME) {
                        switch_phase(GrindPhase::TIME_GRINDING, loop_data);
                    } else {
                        // Always run chute operation for weight mode
                        switch_phase(GrindPhase::PRIME, loop_data);
                    }
                }
            }
            break;

        case GrindPhase::PRIME: {
            if (!grinder->is_grinding()) {
                grinder->start();
            }

            // Use configurable grinder purge amount
            bool reached_weight = loop_data.current_weight >= grinder_purge_amount_g_for_session;
            bool exceeded_duration = (loop_data.now - phase_start_time) >= GRIND_PRIME_MAX_DURATION_MS;
            if (reached_weight || exceeded_duration) {
                grinder->coast_stop();
                if (exceeded_duration && !reached_weight) {
                    queue_log_message("[GRINDER] Max duration reached (%.2fg delivered)\n", loop_data.current_weight);
                }
                switch_phase(GrindPhase::PRIME_SETTLING, loop_data);
            }
            break;
        }

        case GrindPhase::PRIME_SETTLING: {
            if (!weight_sensor) {
                break;
            }

            bool settled = weight_sensor->check_settling_complete(GRIND_SCALE_PRECISION_SETTLING_TIME_MS);
            bool settling_timed_out = (loop_data.now - phase_start_time) >= GRIND_SCALE_SETTLING_TIMEOUT_MS;
            if (settled || settling_timed_out) {
                if (settling_timed_out && !settled) {
                    queue_log_message("[GRINDER] Settling timeout, resuming grind\n");
                }
                flow_start_confirmed = false;
                grind_latency_ms = 0;

                // Check if grounds are stale and purge confirmation should be shown
                bool should_show_purge_popup = false;
                if (!grinder_purged_since_boot) {
                    // First grind since boot - grounds are stale
                    should_show_purge_popup = true;
                } else {
                    // Check if enough time has elapsed since last grind
                    uint64_t current_ms = esp_timer_get_time() / 1000;
                    uint64_t elapsed_ms = current_ms - last_purge_runtime_ms;
                    float freshness_hours = preferences ? preferences->getFloat(PREF_KEY_GRIND_FRESHNESS_HOURS, GRIND_FRESHNESS_DEFAULT_HOURS) : GRIND_FRESHNESS_DEFAULT_HOURS;
                    uint64_t threshold_ms = (uint64_t)(freshness_hours * 3600000.0f);
                    should_show_purge_popup = (elapsed_ms > threshold_ms);
                }

                // Determine next phase based on mode AND staleness
                if (grinder_purge_mode_for_session == GrinderPurgeMode::PURGE && should_show_purge_popup) {
                    // Purge mode with stale grounds: wait for user confirmation before continuing
                    timeout_pause_start = loop_data.now;  // Track when pause started for timeout offset
                    switch_phase(GrindPhase::PURGE_CONFIRM, loop_data);
                } else {
                    // Prime mode OR fresh grounds: continue immediately to grinding
                    grinder->start();
                    time_grind_start_ms = loop_data.now;
                    switch_phase(GrindPhase::PREDICTIVE, loop_data);
                }
            }
            break;
        }

        case GrindPhase::PURGE_CONFIRM: {
            // This phase waits for UI confirmation
            // The UI will call a method to acknowledge and continue to PREDICTIVE
            // For now, this case just holds the state
            break;
        }

        case GrindPhase::TIME_GRINDING:
            if (mode == GrindMode::TIME && active_strategy) {
                active_strategy->update(session_descriptor, strategy_context, loop_data);
            }
            break;

        case GrindPhase::PREDICTIVE:
            if (mode == GrindMode::WEIGHT && active_strategy) {
                active_strategy->update(session_descriptor, strategy_context, loop_data);
            }
            break;
            
        case GrindPhase::PULSE_DECISION:
            if (mode == GrindMode::WEIGHT && active_strategy) {
                active_strategy->update(session_descriptor, strategy_context, loop_data);
            }
            break;

        case GrindPhase::PULSE_EXECUTE:
            if (mode == GrindMode::WEIGHT && active_strategy) {
                active_strategy->update(session_descriptor, strategy_context, loop_data);
            }
            break;

        case GrindPhase::PULSE_SETTLING:
            if (mode == GrindMode::WEIGHT && active_strategy) {
                active_strategy->update(session_descriptor, strategy_context, loop_data);
            }
            break;

        case GrindPhase::FINAL_SETTLING:
            if (!load_cell_installed_) {
                final_weight = 0.0f;  // time-only mode: nothing to weigh
                switch_phase(GrindPhase::COMPLETED, loop_data);
            }
            // Wait for weight to settle with precision settling window
            else if (weight_sensor->check_settling_complete(GRIND_SCALE_PRECISION_SETTLING_TIME_MS)) {
                final_measurement(loop_data);
            }
            break;
            
        case GrindPhase::TIME_ADDITIONAL_PULSE:
            // Check for additional pulse completion
            if (grinder && grinder->is_pulse_complete()) {
                LOG_BLE("[%lums CONTROLLER] Additional pulse #%d completed, weight: %.2fg\n", 
                        millis(), additional_pulse_count, weight_sensor ? weight_sensor->get_display_weight() : 0.0f);
                
                // Return to completed phase
                switch_phase(GrindPhase::COMPLETED, loop_data);
            }
            break;
            
        case GrindPhase::COMPLETED:
            if (grind_logger.is_logging_active() && !session_end_flash_queued) {
                float error = final_weight - target_weight;
                if (mode == GrindMode::TIME) {
                    error = 0.0f;
                }

                const char* result_string = "COMPLETE";
                switch (last_session_result_) {
                    case GrindSessionResult::OVERSHOOT:
                        result_string = "OVERSHOOT";
                        LOG_BLE("--- RESULT: OVERSHOOT (Error: %+.2fg) ---\n", error);
                        break;
                    case GrindSessionResult::MAX_PULSES:
                        result_string = "COMPLETE - MAX PULSES";
                        LOG_BLE("--- RESULT: COMPLETE - MAX PULSES (Error: %+.2fg) ---\n", error);
                        break;
                    default:
                        LOG_BLE("--- RESULT: COMPLETE (Error: %+.2fg) ---\n", error);
                        break;
                }

                // Queue flash operation for Core 1 processing - no blocking on Core 0
                FlashOpRequest request = {};
                request.operation_type = FlashOpRequest::END_GRIND_SESSION;
                strncpy(request.result_string, result_string, sizeof(request.result_string) - 1);
                request.final_weight = final_weight;
                request.pulse_count = pulse_attempts;
                queue_flash_operation(request);
                
                // Mark flash operation as queued to prevent repeated calls
                session_end_flash_queued = true;
            }
            break;
            
        case GrindPhase::TIMEOUT:
            if (grind_logger.is_logging_active() && !session_end_flash_queued) {
                // Queue flash operation for Core 1 processing - no blocking on Core 0
                FlashOpRequest request = {};
                request.operation_type = FlashOpRequest::END_GRIND_SESSION;
                strncpy(request.result_string, "TIMEOUT", sizeof(request.result_string) - 1);
                request.final_weight = final_weight;
                request.pulse_count = pulse_attempts;
                queue_flash_operation(request);
                
                // Mark flash operation as queued to prevent repeated calls
                session_end_flash_queued = true;
            }
            break;
            
        default:
            break;
    }
    
    // Unified continuous logging for ALL active phases at the control loop rate
    if (should_log_measurements()) {
        grind_logger.log_continuous_measurement(loop_data.timestamp_ms, loop_data.current_weight, loop_data.weight_delta, 
                                               loop_data.flow_rate, loop_data.motor_is_on, loop_data.phase_id, motor_stop_target_weight);
        
        // Update tracking variables for next measurement
        last_logged_weight = loop_data.current_weight;
        last_logged_time = loop_data.now;
        force_measurement_log = false;
    } else if (!load_cell_installed_) {
        // Time-only mode logs no measurements, but the session still needs its motor time.
        grind_logger.track_motor_state(loop_data.motor_is_on == 1);
    }
    
    // Emit progress update events every cycle for responsive UI
    emit_progress_update(loop_data);

    // Check for negative weight failsafe after TARE_CONFIRM phase during active grinding
    // Only check after motor has settled to avoid false positives from startup transients
    if (load_cell_installed_ &&
        phase != GrindPhase::COMPLETED && phase != GrindPhase::TIMEOUT &&
        phase != GrindPhase::IDLE && phase != GrindPhase::INITIALIZING &&
        phase != GrindPhase::SETUP && phase != GrindPhase::TARING &&
        phase != GrindPhase::TARE_CONFIRM &&
        grinder->is_motor_settled() &&
        loop_data.current_weight < -1.0f) {
        timeout_phase = phase;
        grinder->stop();
        last_session_result_ = GrindSessionResult::ERROR;

        queue_log_message("--- NEGATIVE WEIGHT FAILSAFE TRIGGERED: %.2fg in phase %s ---\n",
                         loop_data.current_weight, get_phase_name(timeout_phase));
        set_error_message("Err: neg wt");
        switch_phase(GrindPhase::TIMEOUT, loop_data);
    }
    // Only check timeout during active grinding phases, not during completion states or user confirmation
    else if (phase != GrindPhase::COMPLETED && phase != GrindPhase::TIMEOUT && phase != GrindPhase::PURGE_CONFIRM && check_timeout()) {
        timeout_phase = phase;
        grinder->stop();
        last_session_result_ = GrindSessionResult::TIMEOUT;
        
        queue_log_message("--- GRIND TIMEOUT in phase %s ---\n", get_phase_name(timeout_phase));
        char timeout_msg[32];
        const char* phase_name = get_phase_name(timeout_phase);
        if (phase_name && phase_name[0]) {
            char phase_short[5];
            strncpy(phase_short, phase_name, sizeof(phase_short) - 1);
            phase_short[sizeof(phase_short) - 1] = '\0';
            snprintf(timeout_msg, sizeof(timeout_msg), "Timeout:%s", phase_short);
        } else {
            snprintf(timeout_msg, sizeof(timeout_msg), "Timeout");
        }
        set_error_message(timeout_msg);
        switch_phase(GrindPhase::TIMEOUT, loop_data);
    }
}

// OLD predictive_grind method removed - logic now inline in update()

void GrindController::reset_mechanical_anomaly_count() {
    mechanical_anomaly_count_ = 0;
    last_mechanical_event_ms_ = 0;
    last_mechanical_weight_ = 0.0f;
    mechanical_monitor_initialized_ = false;
}

void GrindController::monitor_mechanical_instability(const GrindLoopData& loop_data) {
    // Only monitor during active grinding with motor running (and with a load cell)
    bool grinding_active = load_cell_installed_ && grinder && grinder->is_grinding();
    if (!grinding_active) {
        mechanical_monitor_initialized_ = false;
        return;
    }

    if (!mechanical_monitor_initialized_) {
        last_mechanical_weight_ = loop_data.current_weight;
        mechanical_monitor_initialized_ = true;
        return;
    }

    float delta = loop_data.current_weight - last_mechanical_weight_;
    if (delta <= -GRIND_MECHANICAL_DROP_THRESHOLD_G) {
        if (loop_data.now - last_mechanical_event_ms_ >= GRIND_MECHANICAL_EVENT_COOLDOWN_MS) {
            mechanical_anomaly_count_++;
            last_mechanical_event_ms_ = loop_data.now;
        }
    }

    last_mechanical_weight_ = loop_data.current_weight;
}

void GrindController::final_measurement(const GrindLoopData& loop_data) {
    final_weight = weight_sensor->get_weight_high_latency();

    if (mode == GrindMode::WEIGHT && target_weight >= 1.0f && final_weight < NO_WEIGHT_DELIVERED_THRESHOLD_G) {
        timeout_phase = GrindPhase::FINAL_SETTLING;
        set_error_message("Err: no wt");
        last_session_result_ = GrindSessionResult::ERROR;
        switch_phase(GrindPhase::TIMEOUT, loop_data);
        return;
    }

    // Switch to COMPLETED. The state machine will then transition to IDLE on the next tick.
    switch_phase(GrindPhase::COMPLETED, loop_data);
}


void GrindController::switch_phase(GrindPhase new_phase, const GrindLoopData& loop_data) {
    if (phase == new_phase) return;

    // Check if we have valid loop_data (non-zero timestamp indicates valid data)
    bool has_loop_data = (loop_data.now > 0);
    unsigned long now = has_loop_data ? loop_data.now : millis();
    
#if ENABLE_GRIND_DEBUG
    // DEBUG: Log phase transition with boot time and proper phase duration
    unsigned long phase_duration = (phase_start_time > 0) ? (now - phase_start_time) : 0;
    queue_log_message("[DEBUG %lums] PHASE_CHANGE: %s -> %s (phase duration: %lums)\n", 
                  now, get_phase_name(), get_phase_name(new_phase), phase_duration);
#endif
    
    // Finalize and log the event for the phase that just ENDED (only when we have loop_data)
    if (has_loop_data && grind_logger.is_logging_active() && phase != GrindPhase::IDLE) {
        event_in_progress.duration_ms = now - phase_start_time;
        event_in_progress.end_weight = loop_data.current_weight;  // Use pre-calculated weight
        
        // Populate context-specific data for the completed event
        if (phase == GrindPhase::PREDICTIVE) {
            event_in_progress.motor_stop_target_weight = motor_stop_target_weight;
            event_in_progress.grind_latency_ms = grind_latency_ms;
            event_in_progress.pulse_flow_rate = pulse_flow_rate;
            event_in_progress.loop_count = current_phase_loop_count;
        } else if (phase == GrindPhase::PULSE_EXECUTE) {
            event_in_progress.pulse_duration_ms = current_pulse_duration_ms;
            event_in_progress.pulse_attempt_number = pulse_attempts; // attempts is 1-based
            event_in_progress.pulse_flow_rate = pulse_flow_rate;
            event_in_progress.loop_count = current_phase_loop_count;
        } else if (phase == GrindPhase::PULSE_DECISION) {
            event_in_progress.pulse_flow_rate = pulse_flow_rate;
            event_in_progress.loop_count = current_phase_loop_count;
        } else if (phase == GrindPhase::PULSE_SETTLING || phase == GrindPhase::FINAL_SETTLING || phase == GrindPhase::PRIME_SETTLING) {
            event_in_progress.settling_duration_ms = event_in_progress.duration_ms;
            event_in_progress.pulse_flow_rate = pulse_flow_rate;
            event_in_progress.loop_count = current_phase_loop_count;
        }
        
        // For all other phases, just log the general loop count
        if (phase != GrindPhase::PREDICTIVE && phase != GrindPhase::PULSE_EXECUTE && 
            phase != GrindPhase::PULSE_DECISION && phase != GrindPhase::PULSE_SETTLING && 
            phase != GrindPhase::FINAL_SETTLING && phase != GrindPhase::PRIME_SETTLING) {
            event_in_progress.loop_count = current_phase_loop_count;
        }

        grind_logger.log_event(event_in_progress);
    }
    
    // Update phase state
    phase = new_phase;
    control_loop_paused_ = (phase == GrindPhase::PURGE_CONFIRM);
    phase_start_time = now;

    if (new_phase == GrindPhase::PREDICTIVE) {
        predictive_start_weight_ = (weight_sensor && load_cell_installed_) ? weight_sensor->get_weight_low_latency() : 0.0f;
        predictive_flow_seen_ = false;
    } else if (new_phase == GrindPhase::COMPLETED || new_phase == GrindPhase::TIMEOUT || new_phase == GrindPhase::IDLE) {
        set_grind_running_flag(false);  // the grind ended without a restart
    }
    
    // Reset loop counter for new phase
    current_phase_loop_count = 0;

    // Set flag to force measurement logging in next update() cycle to capture exact motor state transition
    force_measurement_log = true;

    // Start a new event for the NEW phase (only when we have loop_data and not going to IDLE)
    if (has_loop_data && new_phase != GrindPhase::IDLE) {
        memset(&event_in_progress, 0, sizeof(GrindEvent));
        event_in_progress.phase_id = (uint8_t)new_phase;
        event_in_progress.timestamp_ms = loop_data.timestamp_ms;  // Use pre-calculated timestamp for perfect alignment
        event_in_progress.start_weight = loop_data.current_weight;  // Use pre-calculated weight

        if (session_descriptor.mode == GrindMode::TIME) {
            event_in_progress.event_flags |= GRIND_EVENT_FLAG_TIME_MODE;
        }

        switch (new_phase) {
            case GrindPhase::PRIME:
            case GrindPhase::PREDICTIVE:
            case GrindPhase::TIME_GRINDING:
                event_in_progress.event_flags |= GRIND_EVENT_FLAG_MOTOR_ACTIVE;
                break;
            case GrindPhase::PULSE_EXECUTE:
                event_in_progress.event_flags |= (GRIND_EVENT_FLAG_MOTOR_ACTIVE | GRIND_EVENT_FLAG_PULSE_PHASE);
                break;
            case GrindPhase::PULSE_SETTLING:
                event_in_progress.event_flags |= GRIND_EVENT_FLAG_PULSE_PHASE;
                break;
            case GrindPhase::PULSE_DECISION:
                // Motor state depends on strategy decision; leave flags unchanged
                break;
            default:
                break;
        }
    }
    
    
    // Side effects of the terminal phases; the UI event itself is built by make_phase_event()
    if (new_phase == GrindPhase::COMPLETED) {
        float error = final_weight - target_weight;
        if (mode == GrindMode::TIME) {
            error = 0.0f;
        }

        GrindSessionResult session_result = GrindSessionResult::SUCCESS;
        if (mode == GrindMode::WEIGHT) {
            if (error > tolerance) {
                session_result = GrindSessionResult::OVERSHOOT;
            } else if (pulse_attempts >= GRIND_MAX_PULSE_ATTEMPTS && fabsf(error) > tolerance) {
                session_result = GrindSessionResult::MAX_PULSES;
            }
        }
        last_session_result_ = session_result;

        // Update grind freshness tracking
        grinder_purged_since_boot = true;
        last_purge_runtime_ms = esp_timer_get_time() / 1000;
        if (preferences) {
            preferences->putULong64(PREF_KEY_LAST_GRIND_RUNTIME, last_purge_runtime_ms);
        }
    } else if (new_phase == GrindPhase::TIMEOUT) {
        if (last_session_result_ == GrindSessionResult::UNKNOWN) {
            last_session_result_ = GrindSessionResult::TIMEOUT;
        }
        if (last_error_message[0] == '\0') {
            set_error_message("Error");
        }
    }

    emit_ui_event(make_phase_event(new_phase));
}


uint32_t GrindController::get_timeout_ms() const {
    if (session_descriptor.mode == GrindMode::TIME) {
        return session_descriptor.target_time_ms + GRIND_TIMEOUT_TIME_MODE_MARGIN_SEC * 1000UL;
    }
    return GRIND_TIMEOUT_WEIGHT_MODE_SEC * 1000UL;
}

bool GrindController::check_timeout() const {
    // Calculate elapsed time excluding paused states (like PURGE_CONFIRM)
    unsigned long elapsed_ms = millis() - start_time;
    unsigned long active_time_ms = elapsed_ms - timeout_offset_ms;
    return active_time_ms >= get_timeout_ms();
}

bool GrindController::is_active() const {
    return phase != GrindPhase::IDLE;
}

int GrindController::get_progress_percent() const {
    if (active_strategy && session_descriptor.mode == GrindMode::TIME) {
        return active_strategy->progress_percent(session_descriptor, *this);
    }

    if (target_weight <= 0) return 0;
    
    float ground = (phase == GrindPhase::COMPLETED || phase == GrindPhase::TIMEOUT) 
                   ? final_weight 
                   : (weight_sensor ? weight_sensor->get_display_weight() : 0.0f);
    if (ground < 0) ground = 0;
    int progress = (int)((ground / target_weight) * 100);
    return min(progress, 100);
}

float GrindController::get_grind_time() const {
    if (phase == GrindPhase::IDLE || start_time == 0) return 0.0f;
    return (millis() - start_time) / (float)SYS_MS_PER_SECOND;
}

const char* GrindController::get_phase_name(GrindPhase p) const {
    // Use provided phase, or current phase if not specified
    GrindPhase phase_to_check = (p == static_cast<GrindPhase>(-1)) ? phase : p;
    
    switch (phase_to_check) {
        case GrindPhase::IDLE: return "IDLE";
        case GrindPhase::INITIALIZING: return "INITIALIZING";
        case GrindPhase::SETUP: return "SETUP";
        case GrindPhase::TARING: return "TARING";
        case GrindPhase::TARE_CONFIRM: return "TARE_CONFIRM";
        case GrindPhase::PRIME: return "PRIME";
        case GrindPhase::PRIME_SETTLING: return "PRIME_SETTLING";
        case GrindPhase::PURGE_CONFIRM: return "PURGE_CONFIRM";
        case GrindPhase::PREDICTIVE: return "PREDICTIVE";
        case GrindPhase::PULSE_DECISION: return "PULSE_DECISION";
        case GrindPhase::PULSE_EXECUTE: return "PULSE_EXECUTE";
        case GrindPhase::PULSE_SETTLING: return "PULSE_SETTLING";
        case GrindPhase::FINAL_SETTLING: return "FINAL_SETTLING";
        case GrindPhase::TIME_GRINDING: return "TIME";
        case GrindPhase::TIME_ADDITIONAL_PULSE: return "PULSE";
        case GrindPhase::COMPLETED: return "COMPLETED";
        case GrindPhase::TIMEOUT: return "TIMEOUT";
        default: return "UNKNOWN";
    }
}



uint8_t GrindController::get_current_phase_id() const {
    return (uint8_t)phase;
}


void GrindController::send_measurements_data() {
    grind_logger.send_current_session_via_serial();
}

float GrindController::get_current_flow_rate() const {
    return weight_sensor->get_flow_rate(); 
}

void GrindController::set_ui_event_callback(void (*callback)(const GrindEventData&)) {
    ui_event_callback = callback;
}

void GrindController::ui_acknowledge_phase_transition() {
    if (phase == GrindPhase::INITIALIZING) {
        ui_ready_for_setup = true;
        LOG_UI_DEBUG("UI acknowledged INITIALIZING phase transition\n");
    }
}

GrindEventData GrindController::make_phase_event(GrindPhase new_phase) const {
    GrindEventData event_data = {};
    event_data.event = UIGrindEvent::PHASE_CHANGED;
    event_data.phase = new_phase;
    event_data.mode = session_descriptor.mode;
    event_data.current_weight = weight_sensor ? weight_sensor->get_display_weight() : 0.0f;
    event_data.progress_percent = get_progress_percent();
    event_data.phase_display_text = get_phase_name(new_phase);
    event_data.show_taring_text = show_taring_text();
    event_data.grind_time_ms = time_grind_elapsed_ms_;

    if (new_phase == GrindPhase::COMPLETED) {
        event_data.event = UIGrindEvent::COMPLETED;
        // Use final_weight if available (from final_measurement), otherwise use high latency weight
        event_data.final_weight = (final_weight > 0) ? final_weight :
                                 (weight_sensor ? weight_sensor->get_weight_high_latency() : 0.0f);

        // For time mode, also indicate pulse availability
        if (mode == GrindMode::TIME) {
            event_data.can_pulse = true;
            event_data.pulse_count = additional_pulse_count;
            event_data.pulse_duration_ms = pulse_duration_ms;
        }
    } else if (new_phase == GrindPhase::TIMEOUT) {
        event_data.event = UIGrindEvent::TIMEOUT;
        event_data.error_message = last_error_message;
        // Use non-blocking high latency weight instead of precision settled weight
        event_data.error_weight = weight_sensor ? weight_sensor->get_weight_high_latency() : 0.0f;
        event_data.error_progress = get_progress_percent();
    } else if (new_phase == GrindPhase::IDLE) {
        event_data.event = UIGrindEvent::STOPPED;
    }
    return event_data;
}

namespace {
// Sequence numbers wrap after 2^32 events: compare by signed distance.
bool sequence_before(uint32_t a, uint32_t b) {
    return static_cast<int32_t>(a - b) < 0;
}
}  // namespace

void GrindController::emit_ui_event(const GrindEventData& data) {
    // Thread-safe hand-off to the UI task (Core 0 and the UI task itself); never blocks.
    GrindEventData event = data;
    event.sequence = ui_event_sequence_.fetch_add(1) + 1;

    if (event.event == UIGrindEvent::PROGRESS_UPDATED) {
        queue_progress_sample(event);
        return;
    }

    event.state_sequence = ui_state_sequence_.fetch_add(1) + 1;
#if DEBUG_UI_DROP_STATE_EVENT_EVERY > 0
    const bool test_drop = (event.state_sequence % DEBUG_UI_DROP_STATE_EVENT_EVERY) == 0;
#else
    const bool test_drop = false;
#endif
    if (test_drop || !ui_event_queue || xQueueSend(ui_event_queue, &event, 0) != pdPASS) {
        // Only progress used to fill this queue; if it still happens, the UI
        // rebuilds its state from the current phase instead of losing the event.
        ui_resync_needed_.store(true);
        LOG_BLE("WARNING: UI state event %d (#%lu) could not be queued - UI will resync\n",
                (int)event.event, (unsigned long)event.state_sequence);
        return;
    }

    const char* event_name = "UNKNOWN";
    switch (event.event) {
        case UIGrindEvent::PHASE_CHANGED: event_name = "PHASE_CHANGED"; break;
        case UIGrindEvent::PROGRESS_UPDATED: event_name = "PROGRESS_UPDATED"; break;
        case UIGrindEvent::COMPLETED: event_name = "COMPLETED"; break;
        case UIGrindEvent::TIMEOUT: event_name = "TIMEOUT"; break;
        case UIGrindEvent::STOPPED: event_name = "STOPPED"; break;
        case UIGrindEvent::BACKGROUND_CHANGE: event_name = "BACKGROUND_CHANGE"; break;
        case UIGrindEvent::PULSE_AVAILABLE: event_name = "PULSE_AVAILABLE"; break;
        case UIGrindEvent::PULSE_STARTED: event_name = "PULSE_STARTED"; break;
        case UIGrindEvent::PULSE_COMPLETED: event_name = "PULSE_COMPLETED"; break;
    }
    LOG_BLE("[%lums UI_EVENT] QUEUED %s: phase=%s, weight=%.2fg, progress=%d%%\n",
            millis(), event_name, event.phase_display_text, event.current_weight, event.progress_percent);
}

void GrindController::queue_progress_sample(const GrindEventData& event) {
    if (!ui_progress_queue) {
        return;
    }

    GrindProgressSample sample = {};
    sample.sequence = event.sequence;
    sample.phase = event.phase;
    sample.mode = event.mode;
    sample.current_weight = event.current_weight;
    sample.flow_rate = event.flow_rate;
    sample.progress_percent = event.progress_percent;
    sample.grind_time_ms = event.grind_time_ms;
    sample.show_taring_text = event.show_taring_text;

    if (xQueueSend(ui_progress_queue, &sample, 0) != pdPASS) {
        // The UI is more than UI_PROGRESS_QUEUE_SIZE samples behind: drop the oldest,
        // so the newest progress always gets through.
        GrindProgressSample oldest;
        xQueueReceive(ui_progress_queue, &oldest, 0);
        ui_progress_dropped_.fetch_add(1);
        xQueueSend(ui_progress_queue, &sample, 0);
    }
}

GrindEventData GrindController::make_progress_event(const GrindProgressSample& sample) const {
    GrindEventData event = {};
    event.event = UIGrindEvent::PROGRESS_UPDATED;
    event.sequence = sample.sequence;
    event.phase = sample.phase;
    event.mode = sample.mode;
    event.current_weight = sample.current_weight;
    event.flow_rate = sample.flow_rate;
    event.progress_percent = sample.progress_percent;
    event.grind_time_ms = sample.grind_time_ms;
    event.show_taring_text = sample.show_taring_text;
    event.phase_display_text = get_phase_name(sample.phase);
    return event;
}

void GrindController::emit_progress_update(const GrindLoopData& loop_data) {
    GrindEventData progress_event = {};
    progress_event.event = UIGrindEvent::PROGRESS_UPDATED;
    progress_event.phase = phase;
    progress_event.mode = session_descriptor.mode;
    progress_event.current_weight = (phase == GrindPhase::COMPLETED || phase == GrindPhase::TIMEOUT)
                                    ? final_weight
                                    : loop_data.display_weight;
    progress_event.progress_percent = get_progress_percent();
    progress_event.phase_display_text = get_phase_name();
    progress_event.show_taring_text = show_taring_text();
    progress_event.flow_rate = loop_data.flow_rate;
    progress_event.grind_time_ms = time_grind_elapsed_ms_;
    emit_ui_event(progress_event);
}

//==============================================================================
// CORE 0 HELPER METHODS
//==============================================================================


bool GrindController::should_log_measurements() const {
    return SYS_CONTINUOUS_LOGGING_ENABLED
        && load_cell_installed_  // time-only mode: no weight time series
        && phase != GrindPhase::INITIALIZING
        && phase != GrindPhase::SETUP
        && phase != GrindPhase::COMPLETED
        && phase != GrindPhase::TIMEOUT
        && phase != GrindPhase::PURGE_CONFIRM;  // Don't log while waiting for user to confirm purge
}

void GrindController::process_queued_ui_events() {
    // UI task (Core 1): deliver state events and progress samples in the order they
    // were emitted (merged by sequence number), as the single queue did before.
    // Bounded to what is queued now, so a busy producer cannot hold the UI task here.
    UBaseType_t budget = (ui_event_queue ? uxQueueMessagesWaiting(ui_event_queue) : 0) +
                         (ui_progress_queue ? uxQueueMessagesWaiting(ui_progress_queue) : 0);
    bool resync = ui_resync_needed_.exchange(false);

    GrindEventData state_event;
    GrindProgressSample sample;
    while (budget-- > 0) {
        const bool have_state = ui_event_queue && xQueuePeek(ui_event_queue, &state_event, 0) == pdPASS;
        const bool have_sample = ui_progress_queue && xQueuePeek(ui_progress_queue, &sample, 0) == pdPASS;
        if (!have_state && !have_sample) {
            break;
        }

        if (have_state && (!have_sample || sequence_before(state_event.sequence, sample.sequence))) {
            xQueueReceive(ui_event_queue, &state_event, 0);  // single consumer: the peeked event
            if (!sequence_before(ui_resync_sequence_, state_event.sequence)) {
                // Older than the last resync, which already showed the phase it led to.
                // Still count it, so the next event is not taken for a gap.
                if (sequence_before(ui_last_state_sequence_, state_event.state_sequence)) {
                    ui_last_state_sequence_ = state_event.state_sequence;
                }
                continue;
            }
            if (state_event.state_sequence != ui_last_state_sequence_ + 1) {
                LOG_BLE("WARNING: UI state event gap (expected #%lu, got #%lu) - UI will resync\n",
                        (unsigned long)(ui_last_state_sequence_ + 1), (unsigned long)state_event.state_sequence);
                resync = true;
            }
            if (sequence_before(ui_last_state_sequence_, state_event.state_sequence)) {
                ui_last_state_sequence_ = state_event.state_sequence;
            }
            deliver_state_event(state_event);
        } else if (xQueueReceive(ui_progress_queue, &sample, 0) == pdPASS &&
                   sequence_before(ui_applied_sequence_, sample.sequence)) {
            // (If the producer dropped the peeked sample meanwhile, this is the next one.)
            // Progress older than the last applied state would undo that state's display.
            if (ui_event_callback) {
                ui_event_callback(make_progress_event(sample));
            }
        }
    }

    const uint32_t dropped = ui_progress_dropped_.exchange(0);
    if (dropped > 0) {
        LOG_BLE("[UI_EVENT] UI behind: %lu oldest progress samples dropped\n", (unsigned long)dropped);
    }

    if (resync) {
        resync_ui();
    }
}

void GrindController::deliver_state_event(const GrindEventData& event) {
    ui_applied_sequence_ = event.sequence;
    if (ui_event_callback) {
        ui_event_callback(event);  // Safe - runs on Core 1
    }
}

void GrindController::resync_ui() {
    // A state event was lost: show the phase the grind is in now. The counters are
    // read before the phase, so every event numbered up to them is already reflected
    // and is neither delivered again nor counted as a gap. (emit_ui_event numbers
    // `sequence` before `state_sequence`, hence the reverse order here.)
    const uint32_t state_sequence = ui_state_sequence_.load();
    const uint32_t sequence = ui_event_sequence_.load();
    if (sequence_before(ui_last_state_sequence_, state_sequence)) {
        ui_last_state_sequence_ = state_sequence;
    }
    // Accepted race: this reads the grind task's members (phase, weights, error text)
    // from the UI task without a lock, so a phase change during the read can mix two
    // phases' values. The next state event then corrects the screen, and the UI
    // handlers are idempotent; resyncs only follow a lost event.
    GrindEventData snapshot = make_phase_event(phase);
    snapshot.sequence = sequence;
    snapshot.resync = true;
    ui_resync_sequence_ = sequence;
    LOG_BLE("[UI_EVENT] Resync to phase %s (#%lu)\n", snapshot.phase_display_text, (unsigned long)sequence);
    deliver_state_event(snapshot);
}

void GrindController::queue_flash_operation(const FlashOpRequest& request) {
    // Thread-safe Core 0 → Core 1 flash operation queuing
    if (flash_op_queue) {
        BaseType_t result = xQueueSend(flash_op_queue, &request, 0); // 0 = no wait (non-blocking)
        
        if (result != pdPASS) {
            // Queue full - this shouldn't happen with reasonable queue size
            LOG_BLE("WARNING: Flash operation queue full, dropping request type %d\n", (int)request.operation_type);
        } else {
            const char* op_name = (request.operation_type == FlashOpRequest::END_GRIND_SESSION)
                                   ? "END_GRIND_SESSION" : "START_GRIND_SESSION";
            LOG_BLE("[%lums FLASH_OP] QUEUED %s operation for Core 1 processing\n", millis(), op_name);
        }
    }
}

void GrindController::process_queued_flash_operations() {
    FlashOpRequest request;
    
    // Process all queued flash operations from Core 0
    while (xQueueReceive(flash_op_queue, &request, 0) == pdPASS) {
        switch (request.operation_type) {
            case FlashOpRequest::START_GRIND_SESSION:
                // Perform the blocking flash operation on Core 1
                LOG_BLE("[%lums FLASH_OP] Processing START_GRIND_SESSION on Core 1: mode=%s, profile=%d\n", 
                        millis(),
                        request.descriptor.mode == GrindMode::TIME ? "TIME" : "WEIGHT",
                        request.descriptor.profile_id);
                grind_logger.start_grind_session(request.descriptor, request.start_weight);
                break;
                
            case FlashOpRequest::END_GRIND_SESSION:
                // Perform the blocking flash operation on Core 1
                LOG_BLE("[%lums FLASH_OP] Processing END_GRIND_SESSION on Core 1: %s, %.2fg, %d pulses\n", 
                        millis(), request.result_string, request.final_weight, request.pulse_count);
                grind_logger.end_grind_session(request.result_string, request.final_weight, request.pulse_count);
                break;
                
            default:
                LOG_BLE("WARNING: Unknown flash operation type %d\n", request.operation_type);
                break;
        }
    }
}

void GrindController::queue_log_message(const char* format, ...) {
    // Thread-safe Core 0 → Core 1 log message queuing
    if (log_queue) {
        LogMessage log_msg;
        
        // Format the message using va_list
        va_list args;
        va_start(args, format);
        vsnprintf(log_msg.message, sizeof(log_msg.message), format, args);
        va_end(args);
        
        // Ensure null termination
        log_msg.message[sizeof(log_msg.message) - 1] = '\0';
        
        BaseType_t result = xQueueSend(log_queue, &log_msg, 0); // 0 = no wait (non-blocking)
        
        if (result != pdPASS) {
            // Queue full - silently drop the message to avoid blocking Core 0
            // Don't log this error as it could cause recursion
        }
    }
}

void GrindController::process_queued_log_messages() {
    LogMessage log_msg;
    
    // Process all queued log messages from Core 0
    while (xQueueReceive(log_queue, &log_msg, 0) == pdPASS) {
        // Output the message using LOG_BLE on Core 1
        LOG_BLE("%s", log_msg.message);
    }
}

void GrindController::set_error_message(const char* message) {
    if (!message || !message[0]) {
        last_error_message[0] = '\0';
        return;
    }
    strncpy(last_error_message, message, sizeof(last_error_message) - 1);
    last_error_message[sizeof(last_error_message) - 1] = '\0';
}

void GrindController::start_additional_pulse() {
    if (!can_pulse()) {
        return;
    }
    
    if (!grinder) {
        LOG_BLE("ERROR: Cannot pulse - grinder not available\n");
        return;
    }
    
    additional_pulse_count++;

    // Update statistics for time mode pulse
    statistics_manager.update_time_pulse();

    // Reset timeout timer to prevent timeout during additional pulses
    start_time = millis();

    LOG_BLE("[%lums CONTROLLER] Starting additional pulse #%d (%lums) - timeout timer reset\n",
            millis(), additional_pulse_count, (unsigned long)pulse_duration_ms);

    // Start the pulse before entering the pulse phase: this runs on the UI task, and
    // the grind task polls is_pulse_complete() in that phase. In the other order it
    // could poll before the pulse exists and report it complete at once.
    grinder->start_pulse(pulse_duration_ms);

    // Transition to additional pulse phase (without loop_data since this is a manual action)
    GrindLoopData empty_loop_data = {};
    empty_loop_data.now = millis();
    switch_phase(GrindPhase::TIME_ADDITIONAL_PULSE, empty_loop_data);
    
    // Notify mock driver for weight simulation (if mock is active)
#if defined(DEBUG_ENABLE_LOADCELL_MOCK) && (DEBUG_ENABLE_LOADCELL_MOCK != 0)
    MockHX711Driver::notify_pulse(pulse_duration_ms);
#endif
}

bool GrindController::can_pulse() const {
    // Only allow pulses in time mode when grind is completed and not in pulse phase
    return mode == GrindMode::TIME &&
           phase == GrindPhase::COMPLETED;
}

//==============================================================================
// Motor Response Latency Management
//==============================================================================

void GrindController::load_motor_latency() {
    if (!preferences) {
        motor_response_latency_ms = GRIND_MOTOR_RESPONSE_LATENCY_DEFAULT_MS;
        LOG_BLE("Motor latency: Using default %.1fms (no preferences)\n", motor_response_latency_ms);
        return;
    }

    // A different motor drive (soft start, braking stop) responds differently: the
    // latency Tune Pulses measured with the old one no longer applies.
    const int stored_drive = preferences->isKey(PREF_KEY_MOTOR_DRIVE_ID) ? preferences->getInt(PREF_KEY_MOTOR_DRIVE_ID, 0) : 0;
    if (stored_drive != HW_MOTOR_DRIVE_ID) {
        if (preferences->isKey("motor_lat_ms")) {
            preferences->remove("motor_lat_ms");
        }
        preferences->putInt(PREF_KEY_MOTOR_DRIVE_ID, HW_MOTOR_DRIVE_ID);
        LOG_BLE("Motor latency: motor drive changed (%d -> %d), stored latency reset - run Tune Pulses\n",
                stored_drive, HW_MOTOR_DRIVE_ID);
    }

    motor_response_latency_ms = preferences->getFloat("motor_lat_ms", GRIND_MOTOR_RESPONSE_LATENCY_DEFAULT_MS);

    // Validate loaded value
    if (motor_response_latency_ms < GRIND_AUTOTUNE_LATENCY_MIN_MS ||
        motor_response_latency_ms > GRIND_AUTOTUNE_LATENCY_MAX_MS) {
        LOG_BLE("Warning: Invalid motor latency %.1fms in preferences, using default %.1fms\n",
                motor_response_latency_ms, GRIND_MOTOR_RESPONSE_LATENCY_DEFAULT_MS);
        motor_response_latency_ms = GRIND_MOTOR_RESPONSE_LATENCY_DEFAULT_MS;
    } else {
        LOG_BLE("Motor latency: Loaded %.1fms from preferences\n", motor_response_latency_ms);
    }
}

void GrindController::save_motor_latency(float value) {
    if (!preferences) {
        LOG_BLE("ERROR: Cannot save motor latency - no preferences available\n");
        return;
    }

    // Validate value
    if (value < GRIND_AUTOTUNE_LATENCY_MIN_MS || value > GRIND_AUTOTUNE_LATENCY_MAX_MS) {
        LOG_BLE("ERROR: Cannot save invalid motor latency %.1fms (range: %.1f-%.1fms)\n",
                value, GRIND_AUTOTUNE_LATENCY_MIN_MS, GRIND_AUTOTUNE_LATENCY_MAX_MS);
        return;
    }

    motor_response_latency_ms = value;
    size_t written = preferences->putFloat("motor_lat_ms", value);
    if (written == 0) {
        LOG_BLE("ERROR: Failed to save motor latency to NVS\n");
    } else {
        LOG_BLE("Motor latency: Saved %.1fms to preferences\n", value);
    }
}

void GrindController::set_motor_response_latency(float value) {
    // Validate value
    if (value < GRIND_AUTOTUNE_LATENCY_MIN_MS || value > GRIND_AUTOTUNE_LATENCY_MAX_MS) {
        LOG_BLE("ERROR: Cannot set invalid motor latency %.1fms (range: %.1f-%.1fms)\n",
                value, GRIND_AUTOTUNE_LATENCY_MIN_MS, GRIND_AUTOTUNE_LATENCY_MAX_MS);
        return;
    }

    motor_response_latency_ms = value;
    LOG_BLE("Motor latency: Set to %.1fms (not saved to NVS)\n", value);
}
