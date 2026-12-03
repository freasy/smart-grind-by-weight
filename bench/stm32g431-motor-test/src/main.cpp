// Motor test jig: WeAct STM32G431 core board + DFRobot DRI0042 + DC motor.
// Wiring, commands and flashing: README.md.
#include <Arduino.h>

#include "board_pins.h"
#include "console.h"
#include "motor_drive.h"
#include "watchdog.h"

namespace {

constexpr uint32_t kWatchdogTimeoutMs = 2000;
constexpr uint32_t kKeyDebounceMs = 30;

const char* fault = nullptr;  // why the motor must stay off, or nullptr
PinName led = NC;

// KEY starts a run. Stopping with KEY happens in the motor drive's interrupt.
void poll_key() {
    static bool pressed = false;
    static bool last_reading = false;
    static uint32_t last_change_ms = 0;

    const bool reading = digitalReadFast(board_pins::kKey) != 0;
    const uint32_t now = millis();
    if (reading != last_reading) {
        last_reading = reading;
        last_change_ms = now;
    }
    if (reading == pressed || now - last_change_ms < kKeyDebounceMs) {
        return;
    }
    pressed = reading;
    if (pressed && !motor_drive::is_running() && !motor_drive::key_stopped_run()) {
        console::start_run();
    }
}

// Motor on: lit. Motor off: a short flash every second. Fault: fast blinking.
void update_led() {
    const uint32_t now = millis();
    bool lit = false;
    if (fault != nullptr) {
        lit = (now / 100) % 2 == 0;
    } else if (motor_drive::is_running()) {
        lit = true;
    } else {
        lit = now % 1000 < 50;
    }
    digitalWriteFast(led, lit ? HIGH : LOW);
}

}  // namespace

void setup() {
    const bool motor_ready = motor_drive::begin();  // first: bridge braked, PWM low

    led = board_pins::led();
    pinMode(pinNametoDigitalPin(led), OUTPUT);

    const bool reset_by_watchdog = watchdog::caused_last_reset();
    if (!motor_ready) {
        fault = "PWM timer setup failed";
    } else if (!watchdog::begin(kWatchdogTimeoutMs)) {
        fault = "watchdog did not start";
    }
    console::begin(fault, reset_by_watchdog);
}

void loop() {
    watchdog::reload();
    console::poll();
    poll_key();
    update_led();
}
