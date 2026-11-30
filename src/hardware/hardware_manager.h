#pragma once
#include <Preferences.h>
#include "display_manager.h"
#include "WeightSensor.h"
#include "grinder.h"
#include "../controllers/autotune_controller.h"

class GrindController; // Forward declaration

class HardwareManager {
private:
    DisplayManager display_manager;
    WeightSensor weight_sensor;
    Grinder grinder;
    Preferences preferences;
    AutoTuneController autotune_controller;
    bool initialized;
    bool load_cell_installed = true;
    GrindController* grind_controller; // Reference to get grinding state
    
public:
    void init();

    // "Load cell installed" setting (Menu → Grind Settings). Read once at boot:
    // without a load cell the firmware runs in time-only mode, does not start
    // the weight sampling task and skips calibration and load-cell diagnostics.
    bool has_load_cell() const { return load_cell_installed; }
    // Stores the setting; it takes effect after the next restart.
    bool save_load_cell_installed(bool installed);
    void update();
    void set_grind_controller(GrindController* gc) {
        grind_controller = gc;
        // Initialize autotune controller with grind controller reference
        autotune_controller.init(&weight_sensor, &grinder, gc);
    }
    
    DisplayManager* get_display() { return &display_manager; }
    WeightSensor* get_weight_sensor() { return &weight_sensor; }
    WeightSensor* get_load_cell() { return &weight_sensor; } // Legacy compatibility
    Grinder* get_grinder() { return &grinder; }
    Preferences* get_preferences() { return &preferences; }
    AutoTuneController* get_autotune_controller() { return &autotune_controller; }
    
    bool is_initialized() const { return initialized; }
};
