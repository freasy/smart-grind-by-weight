#pragma once
#include <functional>
#include "../../config/constants.h"
#include "../../controllers/grind_mode.h"

class UIManager;
class BluetoothManager;

// Bluetooth state behind the status texts of the menu and the settings page.
struct BluetoothStatus {
    bool enabled = false;
    const char* link = "";  // "Connected" or "Advertising" while enabled
    unsigned long minutes_left = 0;  // until the automatic switch-off
};

// Everything a setting does besides moving a widget: the preference it writes
// and its side effects (BLE timer, brightness preview, restart dialogs,
// auto-action refresh). The menu and the landscape settings page read their
// own widgets and call these, so both behave the same.
struct SettingsSnapshot {
    bool ble_enabled = false;
    bool ble_startup = true;
    bool swipe = false;
    bool load_cell_installed = true;  // the setting in effect (a change applies after a restart)
    bool auto_start = false;
    bool auto_return = false;
    GrindMode grind_mode = GrindMode::WEIGHT;  // TIME without a load cell
    int purge_mode = GRIND_PURGE_MODE_DEFAULT;
    float purge_amount_g = GRIND_PURGE_AMOUNT_DEFAULT_G;
    float freshness_hours = GRIND_FRESHNESS_DEFAULT_HOURS;
    float brightness_normal = USER_SCREEN_BRIGHTNESS_NORMAL;
    float brightness_dimmed = USER_SCREEN_BRIGHTNESS_DIMMED;
    int orientation = 0;  // DisplayOrientation value
};

class SettingsActions {
public:
    explicit SettingsActions(UIManager* ui);

    SettingsSnapshot read() const;

    // Turns Bluetooth on (30 minute timer, behind a blocking overlay) or off.
    // on_done runs once the change is applied (immediately when switching off).
    void set_ble_enabled(bool enabled, std::function<void()> on_done = nullptr);
    void set_ble_startup(bool enabled);
    void set_swipe(bool enabled);
    void set_grind_mode(GrindMode mode);
    // Asks for the restart a load cell change needs. Does nothing when the value
    // is already in effect; on_cancel runs when the user cancels or the setting
    // cannot be saved, so the caller can restore its widget.
    void request_load_cell_installed(bool installed, std::function<void()> on_cancel);
    void set_auto_start(bool enabled);
    void set_auto_return(bool enabled);
    void set_purge_mode(int mode);
    // persist = false changes nothing (the caller only previews); true saves.
    void set_purge_amount(float amount_g, bool persist);
    void set_freshness_hours(float hours, bool persist);
    // persist = false previews the brightness on the display; true saves it.
    void set_brightness_normal(float brightness, bool persist);
    void set_brightness_dimmed(float brightness, bool persist);
    // A 180 degree flip applies at once; portrait <-> landscape asks for a restart.
    // on_cancel runs when the user cancels that dialog.
    void request_orientation(int orientation, std::function<void()> on_cancel);

    // Saved brightness (never below the minimum), defaults without hardware.
    float normal_brightness() const;
    float dimmed_brightness() const;

    // Link state and switch-off timer; disabled without a manager.
    static BluetoothStatus bluetooth_status(const BluetoothManager* ble);

    // Slider positions, shared by the menu and the settings page.
    // Fresh for: one step each for 0.5, 1, 2, 3, 4, 8, 12, 24 and 48 hours.
    static constexpr int kFreshnessStepCount = 9;
    // Hours at a slider step (the step is clamped to the slider range).
    static float freshness_hours_at_step(int step);
    // Step that shows `hours`; hours between the steps show the 8 h step.
    static int freshness_step_for_hours(float hours);

    // Purge amount: the slider counts tenths of a gram.
    static constexpr float kPurgeSliderScale = 10.0f;
    static constexpr int kPurgeSliderMin = static_cast<int>(GRIND_PURGE_AMOUNT_MIN_G * kPurgeSliderScale + 0.5f);
    static constexpr int kPurgeSliderMax = static_cast<int>(GRIND_PURGE_AMOUNT_MAX_G * kPurgeSliderScale + 0.5f);
    // Slider position of an amount (amount and position clamped to their ranges).
    static int purge_amount_to_slider(float amount_g);
    // Amount at a slider position, clamped to GRIND_PURGE_AMOUNT_MIN_G..GRIND_PURGE_AMOUNT_MAX_G.
    static float purge_amount_from_slider(int value);

private:
    UIManager* ui_manager_;

    float load_brightness(const char* key, float default_value) const;
};
