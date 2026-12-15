#include "ui_manager.h"
#include "ui_metrics.h"
#include <Arduino.h>
#include <esp_system.h>
#include <Preferences.h>
#include <cmath>
#include "../config/constants.h"
#include "screens/calibration_screen.h"
#include "../logging/grind_logging.h"
#include "../controllers/grind_mode_traits.h"
#include "../system/heap_log.h"
#include <utility>
// Static instance pointer for grind event callbacks
UIManager* UIManager::instance = nullptr;

UIManager::~UIManager() = default;

void UIManager::init(HardwareManager* hw_mgr, StateMachine* sm, 
                     ProfileController* pc, GrindController* gc, BluetoothManager* bluetooth) {
    hardware_manager = hw_mgr;
    state_machine = sm;
    profile_controller = pc;
    grind_controller = gc;
    bluetooth_manager = bluetooth;
    
    // Set static instance for event callbacks
    instance = this;
    
    edit_target = 0.0f;
    original_target = 0.0f;
    edit_profile_index = profile_controller->get_current_profile();
    edit_mode = profile_controller->get_grind_mode();
    edit_return_state = UIState::READY;
    calibration_weight = USER_CALIBRATION_REFERENCE_WEIGHT_G;
    current_tab = profile_controller->get_current_profile();
    current_mode = profile_controller->get_grind_mode();
    jog_timer = nullptr;
    // Initialize the unified overlay system
    BlockingOperationOverlay::getInstance().init();
    jog_start_time = 0;
    jog_stage = 1;
    
#if HW_DISPLAY_NATIVE_LAYOUT
    // Layout sizes follow the display (480x800 portrait / 800x480 landscape)
    ui_metrics_init(hardware_manager->get_display()->get_width(), hardware_manager->get_display()->get_height());
#endif

    // Initialize controller scaffolding (instances only)
    init_controllers();

    create_ui();

    // Register controller event hooks now that the UI elements exist
    register_controller_events();

    refresh_auto_action_settings();

    if (grind_controller) {
        grind_controller->set_diagnostics_controller(diagnostics_controller_.get());
    }
    
    // Set initial brightness from preferences
    float initial_brightness = USER_SCREEN_BRIGHTNESS_NORMAL;
    if (menu_controller_) {
        initial_brightness = menu_controller_->get_normal_brightness();
    }
    hardware_manager->get_display()->set_brightness(initial_brightness);

    
    // Register grind event callback
#if HW_DISPLAY_NATIVE_LAYOUT
    if (dashboard_controller_) {
        grind_controller->set_ui_event_callback(DashboardUIController::dispatch_event);
    } else {
        grind_controller->set_ui_event_callback(GrindingUIController::dispatch_event);
    }
#else
    grind_controller->set_ui_event_callback(GrindingUIController::dispatch_event);
#endif
    
    
    initialized = true;

    // Landscape: an uncalibrated boot lands on the Scale page instead of the
    // calibration screen. Leaving CALIBRATION cancels the run its entry started;
    // the page starts its own.
    if (is_dashboard_active() && state_machine->is_state(UIState::CALIBRATION)) {
        open_scale_page(ScaleEntrance::BOOT);
    }
}

void UIManager::create_ui() {
    // Set background style (update_screen_background() turns it green while grinding)
    static lv_style_t style_screen;
    lv_style_init(&style_screen);
    lv_style_set_bg_color(&style_screen, lv_color_hex(THEME_COLOR_BACKGROUND));
    lv_obj_add_style(lv_scr_act(), &style_screen, 0);

    // Create all screens
    ready_screen.create();
    edit_screen.create();
    grinding_screen.init(hardware_manager->get_preferences());
    grinding_screen.set_time_only(!hardware_manager->has_load_cell());
    grinding_screen.create();
    grinding_screen.set_mode(current_mode);
    menu_screen.create(bluetooth_manager, grind_controller, &grinding_screen, hardware_manager, diagnostics_controller_.get());
    calibration_screen.create();
    confirm_screen.create();
    purge_confirm_screen.create();
    autotune_screen.create();
    ota_screen.create();
    ota_update_failed_screen.create();
#if HW_DISPLAY_NATIVE_LAYOUT
    if (dashboard_controller_) {
        dashboard_controller_->build();  // before the grind buttons, which sit on top of it
    }
#endif
    
    if (ready_controller_) {
        ready_controller_->rebuild_profiles();
    }

    if (grinding_controller_) {
        grinding_controller_->build_controls();
    }

    if (status_indicator_controller_) {
        status_indicator_controller_->build();
    }
    
    // Set up initial state
    ready_screen.hide();
    edit_screen.hide();
    grinding_screen.hide();
    menu_screen.hide();
    calibration_screen.hide();
    confirm_screen.hide();
    autotune_screen.hide();
    ota_screen.hide();
    ota_update_failed_screen.hide();
    
    // Initialize UI to current state (set by state_machine during boot)
    switch_to_state(state_machine->get_current_state());
}

void UIManager::update() {
    if (!initialized) return;

    // Update diagnostics controller
    if (diagnostics_controller_) {
        diagnostics_controller_->update(hardware_manager, grind_controller, millis());
    }

    if (screen_timeout_controller_) {
        screen_timeout_controller_->update();
    }

    check_missing_load_cell();
    check_interrupted_grind();

    bool ota_cycle_consumed = false;
    if (ota_data_export_controller_) {
        ota_cycle_consumed = ota_data_export_controller_->update();
    }

    if (ota_cycle_consumed) {
        return;
    }
    
    // Live values, noise check and noise-diagnostic reset while a calibration runs
    if (calibration_flow_) {
        calibration_flow_->update();
    }

    // Update based on current state
    UIState current = state_machine->get_current_state();
    
    switch (current) {
        case UIState::GRINDING:
            // Event-driven updates - no polling needed
            break;
            
        case UIState::MENU:
            if (menu_controller_) {
                menu_controller_->update();
            }
            break;

#if HW_DISPLAY_NATIVE_LAYOUT
        case UIState::SETTINGS:
            if (settings_controller_) {
                settings_controller_->update();
            }
            break;

        case UIState::SCALE:
            if (scale_controller_) {
                scale_controller_->update();
            }
            break;
#endif

        case UIState::CALIBRATION:
            if (calibration_controller_) {
                calibration_controller_->update();
            }
            break;

        case UIState::AUTOTUNING:
            if (autotune_controller_) {
                autotune_controller_->update();
            }
            break;

        case UIState::READY:
            // Ready state - no special handling needed
            break;
            
        default:
            break;
    }

    update_auto_actions();

    if (grinding_controller_) {
        grinding_controller_->update(current);
    }
#if HW_DISPLAY_NATIVE_LAYOUT
    if (dashboard_controller_) {
        dashboard_controller_->update(current);
    }
#endif

    if (status_indicator_controller_) {
        status_indicator_controller_->update();
    }
}

void UIManager::switch_to_state(UIState new_state) {
    const UIState previous_state = state_machine->get_current_state();
    state_machine->transition_to(new_state);

    // Leaving the calibration screen any other way than its buttons (OTA,
    // data export, a dialog) ends its run like Cancel; a tare or calibration
    // still in progress then no longer moves it on.
    // The same holds for the landscape Scale page, which runs the flow itself.
    const bool left_calibration_screen = previous_state == UIState::CALIBRATION && new_state != UIState::CALIBRATION;
    const bool left_scale_page = previous_state == UIState::SCALE && new_state != UIState::SCALE;
    if ((left_calibration_screen || left_scale_page) && calibration_flow_) {
        calibration_flow_->cancel();
    }

    // Back on the main screen, from a grind, a page or a dialog: only a cup put on from now
    // on may start a grind. The weight change of one that is already there stays in the
    // trigger window for some seconds, so Start on Cup waits until it has left the window.
    if (new_state == UIState::READY && previous_state != UIState::READY) {
        auto_actions_.wait_for_whole_window = true;
        auto_actions_.last_auto_start_ms = millis();
    }

    // Hide all screens before showing the requested one
    ready_screen.hide();
    edit_screen.hide();
    grinding_screen.hide();
    menu_screen.hide();
    calibration_screen.hide();
    confirm_screen.hide();
    purge_confirm_screen.hide();
    autotune_screen.hide();
    ota_screen.hide();
    ota_update_failed_screen.hide();

    switch (new_state) {
        case UIState::READY:
            ready_screen.show();
            ready_screen.set_active_tab(current_tab);
            grinding_screen.set_mode(current_mode);
            if (ready_controller_) {
                ready_controller_->refresh_profiles();
            }
            break;

        case UIState::EDIT:
            edit_screen.show();
            edit_screen.update_profile_name(profile_controller->get_profile_name(edit_profile_index));
            edit_screen.set_mode(edit_mode);
            edit_screen.update_target(edit_target);
            break;

        case UIState::GRINDING:
            LOG_UI_DEBUG("[%lums UI_SCREEN_VISIBLE] GRINDING screen showing\n", millis());
            grinding_screen.show();
            break;

        case UIState::GRIND_COMPLETE:
            grinding_screen.show();
            log_internal_heap("grind complete");
            break;

        case UIState::GRIND_TIMEOUT:
            grinding_screen.show();
            log_internal_heap("grind timeout");
            break;

        case UIState::MENU:
            menu_screen.show();
            if (profile_editor_controller_) {
                profile_editor_controller_->refresh_visible_page();
            }
            break;

        case UIState::SETTINGS:
            // SettingsUIController builds its page (below); every screen above stays hidden.
            break;

        case UIState::PROFILES:
            // ProfilesUIController builds its page (below); every screen above stays hidden.
            break;

        case UIState::SCALE:
            // ScaleUIController builds its page (below; it reads scale_entrance());
            // every screen above stays hidden.
            break;

        case UIState::CALIBRATION: {
            float saved_cal_weight = hardware_manager->get_weight_sensor()->get_saved_calibration_weight();
            calibration_screen.show();
            // A new run, starting from the known weight used last time
            calibration_flow_->start(saved_cal_weight);
            if (calibration_controller_) {
                calibration_controller_->redraw();
            }
            break;
        }

        case UIState::CONFIRM:
            confirm_screen.show();
            break;

        case UIState::PURGE_CONFIRM: {
            // Calculate and set dynamic message based on elapsed time
            char message_buffer[128];
            if (grind_controller && hardware_manager) {
                if (!grind_controller->get_grinder_purged_since_boot()) {
                    // First grind since boot
                    snprintf(message_buffer, sizeof(message_buffer),
                             "Previous grind time unknown. Remove the purge grinds if desired.");
                } else {
                    // Calculate elapsed time
                    uint64_t current_ms = esp_timer_get_time() / 1000;
                    uint64_t last_purge_ms = grind_controller->get_last_purge_runtime_ms();
                    uint64_t elapsed_ms = current_ms - last_purge_ms;
                    float elapsed_hours = elapsed_ms / 3600000.0f;
                    int hours = (int)elapsed_hours;

                    snprintf(message_buffer, sizeof(message_buffer),
                             "Last grind >%dh ago. Remove the purge grinds if desired.", hours);
                }
            } else {
                // Fallback message
                snprintf(message_buffer, sizeof(message_buffer),
                         "Remove the purge grinds if desired.");
            }

            purge_confirm_screen.set_message(message_buffer);
            purge_confirm_screen.show();
            break;
        }

        case UIState::AUTOTUNING:
            autotune_screen.show();
            break;

        case UIState::OTA_UPDATE:
            ota_screen.show();
            ota_screen.update_progress(0);
            break;

        case UIState::OTA_UPDATE_FAILED:
            if (ota_data_export_controller_) {
                ota_data_export_controller_->show_failure_screen();
            }
            break;
    }

#if HW_DISPLAY_NATIVE_LAYOUT
    // Before the grinding controller places its buttons: the dashboard decides where they go.
    if (dashboard_controller_) {
        dashboard_controller_->on_state_changed(new_state);
    }
    update_landscape_pages(new_state);
#endif

    if (grinding_controller_) {
        grinding_controller_->on_state_changed(new_state);
        grinding_controller_->update_grind_button_icon();
    }

    update_screen_background();
}

#if HW_DISPLAY_NATIVE_LAYOUT
// The settings, profiles and scale pages exist only while their state shows.
// The page being left is deleted before the next one is built, so two of them
// never take internal RAM at the same time. Each controller hears every state
// change once: the others first (they delete their page), new_state's last.
void UIManager::update_landscape_pages(UIState new_state) {
    if (!settings_controller_ || !profiles_controller_ || !scale_controller_) {
        return;
    }
    if (new_state != UIState::SETTINGS) {
        settings_controller_->on_state_changed(new_state);
    }
    if (new_state != UIState::PROFILES) {
        profiles_controller_->on_state_changed(new_state);
    }
    if (new_state != UIState::SCALE) {
        scale_controller_->on_state_changed(new_state);
    }

    switch (new_state) {
        case UIState::SETTINGS:
            settings_controller_->on_state_changed(new_state);
            break;
        case UIState::PROFILES:
            profiles_controller_->on_state_changed(new_state);
            break;
        case UIState::SCALE:
            scale_controller_->on_state_changed(new_state);
            break;
        default:
            break;
    }
}
#endif

void UIManager::open_scale_page(ScaleEntrance entrance) {
    scale_entrance_ = entrance;
    switch_to_state(UIState::SCALE);
}

void UIManager::open_profiles_page(bool from_dashboard) {
    profiles_from_dashboard_ = from_dashboard;
    switch_to_state(UIState::PROFILES);
}

void UIManager::on_calibration_flow_changed() {
    if (state_machine->is_state(UIState::CALIBRATION) && calibration_controller_) {
        calibration_controller_->update();
    }
#if HW_DISPLAY_NATIVE_LAYOUT
    if (state_machine->is_state(UIState::SCALE) && scale_controller_) {
        scale_controller_->update();
    }
#endif
}

bool UIManager::profiles_keyboard_open() const {
#if HW_DISPLAY_NATIVE_LAYOUT
    if (profiles_controller_ && profiles_controller_->keyboard_open()) {
        return true;
    }
#endif
    return menu_screen.get_profile_pages().has_name_page();
}

void UIManager::begin_profile_edit(int profile_index, GrindMode mode, UIState return_state) {
    if (!profile_controller || profile_index < 0 || profile_index >= profile_controller->get_profile_count()) {
        return;
    }

    edit_profile_index = profile_index;
    edit_mode = mode;
    edit_return_state = return_state;
    original_target = get_profile_target(*profile_controller, mode, profile_index);
    edit_target = original_target;
    if (edit_controller_) {
        edit_controller_->update_display();
    }
    switch_to_state(UIState::EDIT);
}

void UIManager::show_confirmation(const char* title, const char* message, 
                                 const char* confirm_text, lv_color_t confirm_color,
                                 std::function<void()> on_confirm,
                                 const char* cancel_text,
                                 std::function<void()> on_cancel) {
    if (confirm_controller_) {
        confirm_controller_->show(title, message, confirm_text, confirm_color,
                                  std::move(on_confirm), cancel_text, std::move(on_cancel));
    }
}

void UIManager::init_controllers() {
    ready_controller_ = std::make_unique<ReadyUIController>(this);
    edit_controller_ = std::make_unique<EditUIController>(this);
    grinding_controller_ = std::make_unique<GrindingUIController>(this);
    settings_actions_ = std::make_unique<SettingsActions>(this);
    menu_controller_ = std::make_unique<MenuUIController>(this);
    profile_editor_controller_ = std::make_unique<ProfileEditorController>(this);
    status_indicator_controller_ = std::make_unique<StatusIndicatorController>(this);
    calibration_flow_ = std::make_unique<CalibrationFlow>(this);
    calibration_controller_ = std::make_unique<CalibrationUIController>(this);
    autotune_controller_ = std::make_unique<AutoTuneUIController>(this);
    confirm_controller_ = std::make_unique<ConfirmUIController>(this);
    ota_data_export_controller_ = std::make_unique<OtaDataExportController>(this);
    screen_timeout_controller_ = std::make_unique<ScreenTimeoutController>(this);
    jog_adjust_controller_ = std::make_unique<JogAdjustController>(this);
    diagnostics_controller_ = std::make_unique<DiagnosticsController>();
#if HW_DISPLAY_NATIVE_LAYOUT
    if (UI_IS_LANDSCAPE()) {
        dashboard_controller_ = std::make_unique<DashboardUIController>(this);
        settings_controller_ = std::make_unique<SettingsUIController>(this);
        profiles_controller_ = std::make_unique<ProfilesUIController>(this);
        scale_controller_ = std::make_unique<ScaleUIController>(this);
    }
#endif

    // Initialize diagnostics controller
    if (diagnostics_controller_) {
        diagnostics_controller_->init(hardware_manager);
    }
}

void UIManager::register_controller_events() {
    EventBridgeLVGL::set_ui_manager(this);
    if (ready_controller_) ready_controller_->register_events();
    if (edit_controller_) edit_controller_->register_events();
    if (grinding_controller_) grinding_controller_->register_events();
    if (menu_controller_) menu_controller_->register_events();
    if (profile_editor_controller_) profile_editor_controller_->register_events();
    if (calibration_controller_) calibration_controller_->register_events();
    if (autotune_controller_) autotune_controller_->register_events();
    if (confirm_controller_) confirm_controller_->register_events();
    if (ota_data_export_controller_) ota_data_export_controller_->register_events();
    if (screen_timeout_controller_) screen_timeout_controller_->register_events();
    if (jog_adjust_controller_) jog_adjust_controller_->register_events();
}

void UIManager::set_motor_test_running(bool running) {
    motor_test_running_ = running;
    update_screen_background();
}

void UIManager::set_motor_indicator(bool motor_on) {
    motor_indicator_on_ = motor_on;
    update_screen_background();
}

// Dark green from grind start until the UI is back at READY (purge popup,
// completion and timeout included) and while the Motor Test runs; black
// otherwise. It follows the UI state rather than the motor, so correction
// pulses do not make it flicker.
void UIManager::update_screen_background() {
    const bool grinding = state_machine->is_grind_flow();
    uint32_t color = (grinding || motor_test_running_) ? THEME_COLOR_BACKGROUND_GRINDING : THEME_COLOR_BACKGROUND;
#if DEBUG_ENABLE_GRINDER_BACKGROUND_INDICATOR
    if (motor_indicator_on_) {
        color = THEME_COLOR_GRINDER_ACTIVE;
    }
#endif
    if (color == screen_background_color_) {
        return;  // restyling the screen redraws all of it
    }
    screen_background_color_ = color;
    lv_obj_set_style_bg_color(lv_scr_act(), lv_color_hex(color), 0);
}

void UIManager::refresh_auto_action_settings() {
    Preferences prefs;
    prefs.begin("autogrind", true);
    auto_actions_.auto_start_enabled = prefs.getBool("auto_start", false);
    auto_actions_.auto_return_enabled = prefs.getBool("auto_return", false);
    prefs.end();

    uint32_t now = millis();
    auto_actions_.last_auto_start_ms = now;
    auto_actions_.last_auto_return_ms = now;
}

void UIManager::check_missing_load_cell() {
    if (load_cell_check_done_ || !hardware_manager || !state_machine || !hardware_manager->has_load_cell()) {
        return;
    }
    WeightSensor* sensor = hardware_manager->get_weight_sensor();
    if (!sensor) {
        return;
    }

    using HardwareFault = WeightSensor::HardwareFault;
    const HardwareFault fault = sensor->get_hardware_fault();
    if (fault == HardwareFault::NONE) {
        if (sensor->is_data_ready()) {
            load_cell_check_done_ = true;  // the load cell answers
        }
        return;  // hardware setup still running
    }
    if (fault != HardwareFault::NOT_CONNECTED && fault != HardwareFault::NO_DATA) {
        load_cell_check_done_ = true;  // a load cell is there but misconfigured: keep its warning
        return;
    }
    // Wait for a screen the dialog can return to.
    if (!state_machine->is_state(UIState::READY) && !state_machine->is_state(UIState::CALIBRATION) &&
        !state_machine->is_state(UIState::SCALE)) {
        return;
    }

    load_cell_check_done_ = true;
    LOG_BLE("[LOAD_CELL] No load cell found at boot (fault %d): offering time-only mode\n", static_cast<int>(fault));
    show_confirmation(
        "NO LOAD CELL",
        "No load cell was found.\n\nSwitch to time-only mode? The grinder then grinds by time only."
        "\n\nThe grinder restarts.",
        "SWITCH",
        lv_color_hex(THEME_COLOR_ACCENT),
        [this]() {
            if (!hardware_manager->save_load_cell_installed(false)) {
                return;  // not saved: the dialog closes, nothing changes
            }
            LOG_BLE("[LOAD_CELL] Switched to time-only mode from the boot check, restarting\n");
            delay(100);
            esp_restart();
        },
        "KEEP");
}

void UIManager::check_interrupted_grind() {
    if (interrupted_grind_check_done_ || !grind_controller || !state_machine) {
        return;
    }
    // Wait for the ready screen (the load cell boot check may show its dialog first).
    if (!state_machine->is_state(UIState::READY)) {
        return;
    }
    interrupted_grind_check_done_ = true;
    if (!grind_controller->take_interrupted_grind_notice()) {
        return;
    }
    show_confirmation(
        "INTERRUPTED",
        "The grinder restarted during the last grind.\n\n"
        "If this happens when the motor starts, the power supply may be cutting out: "
        "check the motor and the supply.",
        "OK",
        lv_color_hex(THEME_COLOR_WARNING),
        nullptr,
        nullptr);
}

void UIManager::update_auto_actions() {
    if ((!auto_actions_.auto_start_enabled && !auto_actions_.auto_return_enabled) ||
        !hardware_manager || !state_machine) {
        return;
    }
    if (!hardware_manager->has_load_cell()) {
        return;  // Start on Cup / Return on Removal need the scale
    }

    auto* sensor = hardware_manager->get_weight_sensor();
    if (!sensor || !sensor->data_ready() || sensor->is_tare_in_progress()) {
        return;
    }

    const UIState current_state = state_machine->get_current_state();
    if (current_state == UIState::GRINDING || current_state == UIState::CALIBRATION ||
        current_state == UIState::SCALE) {
        return;
    }

    const uint32_t now = millis();
    const bool grinder_active = (grind_controller && grind_controller->is_active());
    const bool on_ready_tab = state_machine->is_state(UIState::READY) && !is_menu_tab_active();

    if (auto_actions_.auto_start_enabled && on_ready_tab && !grinder_active && grinding_controller_) {
        auto* filter = sensor->get_raw_filter();

        // Extended window = settling period + trigger window
        constexpr uint32_t kExtendedWindow = USER_AUTO_GRIND_TRIGGER_SETTLING_MS + USER_AUTO_GRIND_TRIGGER_WINDOW_MS;

        if (filter && filter->get_buffer_time_span_ms() >= kExtendedWindow) {
            constexpr int kBaseSampleRequirement =
                (HW_LOADCELL_SAMPLE_RATE_SPS * kExtendedWindow) / 1000;
            constexpr int kMinSamplesForWindow = (kBaseSampleRequirement > 2) ? kBaseSampleRequirement : 2;

            if (sensor->get_sample_count() >= kMinSamplesForWindow) {
                // Check settled state first (cheap) to short-circuit expensive delta calculation
                if (sensor->is_settled()) {
                    float delta_g = 0.0f;
                    int samples_used = 0;
                    uint32_t span_ms = 0;

                    // Weight is settled - now check delta over extended window
                    if (sensor->get_weight_delta(kExtendedWindow, &delta_g, &samples_used, &span_ms) &&
                        samples_used >= kMinSamplesForWindow &&
                        span_ms <= kExtendedWindow &&
                        delta_g >= USER_AUTO_GRIND_TRIGGER_DELTA_G) {

                        const uint32_t rearm_delay_ms =
                            auto_actions_.wait_for_whole_window ? kExtendedWindow : USER_AUTO_GRIND_REARM_DELAY_MS;
                        const bool rearm_ready = (now - auto_actions_.last_auto_start_ms) >= rearm_delay_ms;

                        if (rearm_ready) {
                            LOG_BLE("[AUTO ACTION] Trigger confirmed: %.1fg over %lums with settled weight - auto-starting grind\n",
                                    static_cast<double>(delta_g),
                                    static_cast<unsigned long>(span_ms));
                            auto_actions_.last_auto_start_ms = now;
                            auto_actions_.wait_for_whole_window = false;
                            grinding_controller_->handle_grind_button();
                        }
                    }
                }
            }
        }
    }

    if (!auto_actions_.auto_return_enabled) {
        return;
    }

    if (state_machine->is_state(UIState::GRIND_COMPLETE) ||
        state_machine->is_state(UIState::GRIND_TIMEOUT)) {
        constexpr float kCompleteExitThresholdG = 2.0f;  // Treat scale as empty once weight drops below this point
        const float live_weight = sensor->get_weight_low_latency();
        const bool rearm_ready =
            (now - auto_actions_.last_auto_return_ms) >= USER_AUTO_GRIND_REARM_DELAY_MS;

        GrindController::GrindSessionResult session_result =
            grind_controller ? grind_controller->get_last_session_result()
                             : GrindController::GrindSessionResult::UNKNOWN;
        const bool successful_result =
            session_result == GrindController::GrindSessionResult::SUCCESS;

        if (successful_result && live_weight <= kCompleteExitThresholdG && rearm_ready) {
            LOG_BLE("[AUTO ACTION] Detected near-empty scale - returning to ready screen\n");
            auto_actions_.last_auto_return_ms = now;
            if (grind_controller) {
                grind_controller->return_to_idle();
            }
        }
    }
}
