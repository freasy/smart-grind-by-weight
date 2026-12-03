#include "settings_actions.h"

#include <Arduino.h>
#include <Preferences.h>
#include <esp_system.h>
#include <algorithm>
#include <cmath>
#include "../../bluetooth/manager.h"
#include "../../controllers/grind_controller.h"
#include "../../controllers/grind_mode_traits.h"
#include "../../hardware/display_orientation.h"
#include "../components/blocking_overlay.h"
#include "../ui_manager.h"

namespace {
constexpr float kMinBrightness = 0.15f;

constexpr float kFreshnessStepHours[SettingsActions::kFreshnessStepCount] = {
    0.5f, 1.0f, 2.0f, 3.0f, 4.0f, 8.0f, 12.0f, 24.0f, 48.0f};
constexpr int kFreshnessFallbackStep = 5;  // 8 h
}  // namespace

SettingsActions::SettingsActions(UIManager* ui)
    : ui_manager_(ui) {}

SettingsSnapshot SettingsActions::read() const {
    SettingsSnapshot snapshot;
    if (!ui_manager_) {
        return snapshot;
    }

    auto* hardware = ui_manager_->hardware_manager;

    if (ui_manager_->bluetooth_manager) {
        snapshot.ble_enabled = ui_manager_->bluetooth_manager->is_enabled();
    }

    Preferences prefs;
    prefs.begin("bluetooth", true);
    snapshot.ble_startup = prefs.getBool("startup", true);
    prefs.end();

    prefs.begin("swipe", true);
    snapshot.swipe = prefs.getBool("enabled", false);
    prefs.end();

    prefs.begin("autogrind", true);
    snapshot.auto_start = prefs.getBool("auto_start", false);
    snapshot.auto_return = prefs.getBool("auto_return", false);
    prefs.end();

    if (hardware) {
        snapshot.load_cell_installed = hardware->has_load_cell();

        Preferences* main_prefs = hardware->get_preferences();
        if (main_prefs) {
            const int stored_mode = main_prefs->getInt("grind_mode", static_cast<int>(GrindMode::WEIGHT));
            snapshot.grind_mode = (stored_mode == static_cast<int>(GrindMode::TIME)) ? GrindMode::TIME : GrindMode::WEIGHT;
            snapshot.purge_mode = main_prefs->getInt(GrindController::PREF_KEY_GRINDER_MODE, GRIND_PURGE_MODE_DEFAULT);
            snapshot.purge_amount_g = std::clamp(
                main_prefs->getFloat(GrindController::PREF_KEY_GRINDER_AMOUNT_G, GRIND_PURGE_AMOUNT_DEFAULT_G),
                GRIND_PURGE_AMOUNT_MIN_G, GRIND_PURGE_AMOUNT_MAX_G);
            snapshot.freshness_hours = main_prefs->getFloat(
                GrindController::PREF_KEY_GRIND_FRESHNESS_HOURS, GRIND_FRESHNESS_DEFAULT_HOURS);
        }

#if HW_DISPLAY_SUPPORTS_ORIENTATION
        // The display holds the applied state (loaded from preferences at boot).
        snapshot.orientation = static_cast<int>(hardware->get_display()->get_orientation());
#endif
    }

    if (ui_manager_->profile_controller && ui_manager_->profile_controller->is_time_only()) {
        snapshot.grind_mode = GrindMode::TIME;  // the stored choice is kept for the load cell's return
    }

    snapshot.brightness_normal = normal_brightness();
    snapshot.brightness_dimmed = dimmed_brightness();
    return snapshot;
}

void SettingsActions::set_ble_enabled(bool enabled, std::function<void()> on_done) {
    if (!ui_manager_ || !ui_manager_->bluetooth_manager) return;

    auto* ble = ui_manager_->bluetooth_manager;
    if (ble->is_enabled() == enabled) {
        if (on_done) on_done();
        return;
    }

    if (!enabled) {
        ble->disable();
        LOG_DEBUG_PRINTLN("Bluetooth disabled by user");
        if (on_done) on_done();
        return;
    }

    auto operation = [ble]() {
        ble->enable();
        LOG_DEBUG_PRINTLN("Bluetooth enabled by user (30 minute timeout)");
    };

    auto& overlay = BlockingOperationOverlay::getInstance();
    overlay.show_and_execute(BlockingOperation::BLE_ENABLING, operation, std::move(on_done));
}

void SettingsActions::set_ble_startup(bool enabled) {
    Preferences prefs;
    prefs.begin("bluetooth", false);
    prefs.putBool("startup", enabled);
    prefs.end();

    LOG_DEBUG_PRINTLN(enabled ? "Bluetooth startup enabled" : "Bluetooth startup disabled");
}

void SettingsActions::set_swipe(bool enabled) {
    Preferences prefs;
    prefs.begin("swipe", false);
    prefs.putBool("enabled", enabled);
    prefs.end();

    LOG_DEBUG_PRINTLN(enabled ? "Grind mode swipe gestures enabled" : "Grind mode swipe gestures disabled");
}

void SettingsActions::set_grind_mode(GrindMode mode) {
    if (!ui_manager_ || !ui_manager_->profile_controller) return;
    if (ui_manager_->profile_controller->is_time_only()) {
        return;  // no load cell: the choice is shown greyed on Time
    }

    ui_manager_->profile_controller->set_grind_mode(mode);
    ui_manager_->current_mode = mode;
    if (ui_manager_->ready_controller_) {
        ui_manager_->ready_controller_->refresh_profiles();
    }
    ui_manager_->edit_target = get_current_profile_target(*ui_manager_->profile_controller, mode);
    if (ui_manager_->state_machine->is_state(UIState::EDIT)) {
        if (ui_manager_->edit_controller_) {
            ui_manager_->edit_controller_->update_display();
        }
    }

    LOG_DEBUG_PRINTLN(mode == GrindMode::WEIGHT ? "Grind mode set to WEIGHT via radio button" : "Grind mode set to TIME via radio button");
}

void SettingsActions::request_load_cell_installed(bool installed, std::function<void()> on_cancel) {
    if (!ui_manager_ || !ui_manager_->hardware_manager) return;

    if (installed == ui_manager_->hardware_manager->has_load_cell()) {
        return;  // back to the setting in effect
    }

    const char* message = installed
        ? "Use the load cell again?\n\nGrinding by weight, calibration and the scale features come back."
          "\n\nThe grinder restarts."
        : "Switch to time-only mode?\n\nFor a grinder without a load cell: it grinds by time only, "
          "and the scale features are turned off.\n\nThe grinder restarts.";
    ui_manager_->show_confirmation(
        "LOAD CELL",
        message,
        "RESTART",
        lv_color_hex(THEME_COLOR_ACCENT),
        [this, installed, on_cancel]() {
            if (!ui_manager_->hardware_manager->save_load_cell_installed(installed)) {
                if (on_cancel) on_cancel();  // not saved: the caller shows the setting in effect again
                return;
            }
            LOG_BLE("[LOAD_CELL] Setting changed to %s, restarting\n", installed ? "installed" : "not installed");
            delay(100);
            esp_restart();
        },
        "CANCEL",
        on_cancel);
}

void SettingsActions::set_auto_start(bool enabled) {
    Preferences prefs;
    prefs.begin("autogrind", false);
    prefs.putBool("auto_start", enabled);
    prefs.end();

    if (ui_manager_) {
        ui_manager_->refresh_auto_action_settings();
    }

    LOG_DEBUG_PRINTLN(enabled ? "Auto-start on cup enabled" : "Auto-start on cup disabled");
}

void SettingsActions::set_auto_return(bool enabled) {
    Preferences prefs;
    prefs.begin("autogrind", false);
    prefs.putBool("auto_return", enabled);
    prefs.end();

    if (ui_manager_) {
        ui_manager_->refresh_auto_action_settings();
    }

    LOG_DEBUG_PRINTLN(enabled ? "Auto return on cup removal enabled" : "Auto return on cup removal disabled");
}

void SettingsActions::set_purge_mode(int mode) {
    if (!ui_manager_) return;

    auto* hardware = ui_manager_->get_hardware_manager();
    Preferences* prefs = hardware ? hardware->get_preferences() : nullptr;
    if (prefs) {
        prefs->putInt(GrindController::PREF_KEY_GRINDER_MODE, mode);
    }

    LOG_DEBUG_PRINTLN(mode == 0 ? "Grinder purge mode: Prime (keep coffee)" : "Grinder purge mode: Purge (discard grinds)");
}

void SettingsActions::set_purge_amount(float amount_g, bool persist) {
    if (!persist || !ui_manager_) return;

    amount_g = std::clamp(amount_g, GRIND_PURGE_AMOUNT_MIN_G, GRIND_PURGE_AMOUNT_MAX_G);

    auto* hardware = ui_manager_->get_hardware_manager();
    Preferences* prefs = hardware ? hardware->get_preferences() : nullptr;
    if (prefs) {
        prefs->putFloat(GrindController::PREF_KEY_GRINDER_AMOUNT_G, amount_g);
    }

    LOG_DEBUG_PRINT("Grinder purge amount set to: ");
    LOG_DEBUG_PRINT(amount_g);
    LOG_DEBUG_PRINTLN("g");
}

void SettingsActions::set_freshness_hours(float hours, bool persist) {
    if (!persist || !ui_manager_) return;

    auto* hardware = ui_manager_->get_hardware_manager();
    Preferences* prefs = hardware ? hardware->get_preferences() : nullptr;
    if (prefs) {
        prefs->putFloat(GrindController::PREF_KEY_GRIND_FRESHNESS_HOURS, hours);
    }

    LOG_DEBUG_PRINT("Grind freshness hours set to: ");
    LOG_DEBUG_PRINT(hours);
    LOG_DEBUG_PRINTLN("h");
}

void SettingsActions::set_brightness_normal(float brightness, bool persist) {
    if (!ui_manager_) return;

    if (!persist) {
        ui_manager_->get_hardware_manager()->get_display()->set_brightness(brightness);
        LOG_DEBUG_PRINTF("Normal brightness set to %d%% (%.2f)\n", static_cast<int>(brightness * 100.0f + 0.5f), brightness);
        return;
    }

    Preferences prefs;
    prefs.begin("brightness", false);
    prefs.putFloat("normal", brightness);
    prefs.end();
}

void SettingsActions::set_brightness_dimmed(float brightness, bool persist) {
    if (!ui_manager_) return;

    if (!persist) {
        ui_manager_->get_hardware_manager()->get_display()->set_brightness(brightness);
        LOG_DEBUG_PRINTF("Screensaver brightness set to %d%% (%.2f)\n", static_cast<int>(brightness * 100.0f + 0.5f), brightness);
        return;
    }

    Preferences prefs;
    prefs.begin("brightness", false);
    prefs.putFloat("screensaver", brightness);
    prefs.end();

    // The preview showed the dimmed level: go back to the normal one.
    const float normal = normal_brightness();
    ui_manager_->get_hardware_manager()->get_display()->set_brightness(normal);
    LOG_DEBUG_PRINTF("Touch released - restored normal brightness to %.2f\n", normal);
}

float SettingsActions::normal_brightness() const {
    return load_brightness("normal", USER_SCREEN_BRIGHTNESS_NORMAL);
}

float SettingsActions::dimmed_brightness() const {
    return load_brightness("screensaver", USER_SCREEN_BRIGHTNESS_DIMMED);
}

BluetoothStatus SettingsActions::bluetooth_status(const BluetoothManager* ble) {
    BluetoothStatus status;
    if (!ble || !ble->is_enabled()) {
        return status;
    }
    constexpr unsigned long kMsPerMinute = 60UL * 1000UL;
    status.enabled = true;
    status.link = ble->is_connected() ? "Connected" : "Advertising";
    status.minutes_left = ble->get_bluetooth_timeout_remaining_ms() / kMsPerMinute;
    return status;
}

float SettingsActions::load_brightness(const char* key, float default_value) const {
    if (!ui_manager_ || !ui_manager_->hardware_manager) {
        return default_value;
    }

    Preferences prefs;
    prefs.begin("brightness", true);
    float brightness = prefs.getFloat(key, default_value);
    prefs.end();

    return std::max(brightness, kMinBrightness);
}

float SettingsActions::freshness_hours_at_step(int step) {
    return kFreshnessStepHours[std::clamp(step, 0, kFreshnessStepCount - 1)];
}

int SettingsActions::freshness_step_for_hours(float hours) {
    for (int step = 0; step < kFreshnessStepCount; ++step) {
        if (std::fabs(hours - kFreshnessStepHours[step]) < 0.1f) {
            return step;
        }
    }
    return kFreshnessFallbackStep;
}

int SettingsActions::purge_amount_to_slider(float amount_g) {
    amount_g = std::clamp(amount_g, GRIND_PURGE_AMOUNT_MIN_G, GRIND_PURGE_AMOUNT_MAX_G);
    const int value = static_cast<int>(amount_g * kPurgeSliderScale + 0.5f);
    return std::clamp(value, kPurgeSliderMin, kPurgeSliderMax);
}

float SettingsActions::purge_amount_from_slider(int value) {
    return std::clamp(value / kPurgeSliderScale, GRIND_PURGE_AMOUNT_MIN_G, GRIND_PURGE_AMOUNT_MAX_G);
}

void SettingsActions::request_orientation(int orientation_value, std::function<void()> on_cancel) {
#if HW_DISPLAY_SUPPORTS_ORIENTATION
    if (!ui_manager_) return;

    auto* hardware = ui_manager_->get_hardware_manager();
    if (!hardware) return;
    if (orientation_value < 0 || orientation_value >= kDisplayOrientationCount) return;

    const DisplayOrientation orientation = static_cast<DisplayOrientation>(orientation_value);
    DisplayManager* display = hardware->get_display();

    if (!display->orientation_change_needs_restart(orientation)) {
        // 180° flip: same layout, applied immediately.
        save_display_orientation(orientation);
        display->set_orientation(orientation);
        return;
    }

    // Portrait <-> landscape changes the UI size, which is fixed at boot.
    ui_manager_->show_confirmation(
        "Restart",
        "Switching between portrait and landscape restarts the grinder.",
        "RESTART",
        lv_color_hex(THEME_COLOR_ACCENT),
        [orientation]() {
            save_display_orientation(orientation);
            LOG_BLE("[DISPLAY] Restarting to apply orientation %u\n", static_cast<unsigned>(orientation));
            delay(100);
            esp_restart();
        },
        "CANCEL",
        std::move(on_cancel));
#else
    (void)orientation_value;
    (void)on_cancel;
#endif
}
