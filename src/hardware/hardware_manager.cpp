#include "hardware_manager.h"
#include "../controllers/grind_controller.h"
#include <Arduino.h>
#include "../config/constants.h"

namespace {
// Shares the namespace of the load cell's calibration flag.
constexpr char kLoadCellPrefsNamespace[] = "load_cell";
constexpr char kLoadCellInstalledKey[] = "installed";
}  // namespace

void HardwareManager::init() {
    Preferences load_cell_prefs;
    // A missing namespace or key means "installed" (every device before this setting).
    if (load_cell_prefs.begin(kLoadCellPrefsNamespace, true)) {
        load_cell_installed = load_cell_prefs.getBool(kLoadCellInstalledKey, true);
        load_cell_prefs.end();
    }
    LOG_BLE("[LOAD_CELL] %s\n", load_cell_installed ? "installed" : "not installed: time-only mode");

    preferences.begin("grinder", false);
    display_manager.init();
    weight_sensor.init(&preferences);
    grinder.init(HW_MOTOR_RELAY_PIN);

    grind_controller = nullptr; // Will be set later

    initialized = true;
}

bool HardwareManager::save_load_cell_installed(bool installed) {
    Preferences load_cell_prefs;
    if (!load_cell_prefs.begin(kLoadCellPrefsNamespace, false)) {
        LOG_BLE("[LOAD_CELL] ERROR: cannot open preferences\n");
        return false;
    }
    const bool saved = load_cell_prefs.putBool(kLoadCellInstalledKey, installed) == sizeof(uint8_t);
    load_cell_prefs.end();
    if (!saved) {
        LOG_BLE("[LOAD_CELL] ERROR: saving the setting failed\n");
    }
    return saved;
}

void HardwareManager::update() {
    if (!initialized) return;
    
    // All hardware components now updated independently by TaskScheduler:
    // - weight_sensor.update() in "weight_sensor" task (10ms)  
    // - display_manager.update() in "ui_display" task (16ms)
    // No need for grinding mode switching - load cell runs at constant high speed
}


