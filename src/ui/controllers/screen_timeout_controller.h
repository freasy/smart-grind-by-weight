#pragma once

#include <cstdint>
#include "../screens/screensaver.h"

class UIManager;
class WeightSensor;

// Idle handling based on touch/weight activity:
// - the screensaver after USER_SCREENSAVER_TIMEOUT_MS on the ready screen or a menu
//   (never during a grind, calibration, Tune Pulses, the Motor Test, OTA or a dialog);
// - automatic dimming after USER_SCREEN_AUTO_DIM_TIMEOUT_MS (also dims the screensaver).

class ScreenTimeoutController {
public:
    explicit ScreenTimeoutController(UIManager* manager);

    void register_events();
    void update();
    bool screensaver_visible() const { return screensaver_.is_visible(); }

private:
    bool screensaver_allowed() const;
    void update_screensaver(uint32_t ms_since_touch, const WeightSensor* sensor);

    UIManager* ui_manager_;
    bool screen_dimmed_;
    Screensaver screensaver_;
};
