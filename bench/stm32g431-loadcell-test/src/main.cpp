// Load cell test: WeAct STM32G431 core board + HX711 + load cell.
// Wiring, commands and flashing: README.md.
#include <Arduino.h>

#include "board_pins.h"
#include "console.h"
#include "hx711.h"
#include "watchdog.h"

namespace {

constexpr uint32_t kWatchdogTimeoutMs = 2000;
constexpr uint32_t kKeyDebounceMs = 30;

PinName led = NC;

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
    if (pressed) {
        console::on_key();
    }
}

// The LED changes with every reading: it blinks while the HX711 answers.
void toggle_led() {
    static bool lit = false;
    lit = !lit;
    digitalWriteFast(led, lit ? HIGH : LOW);
}

}  // namespace

void setup() {
    led = board_pins::led();
    pinMode(pinNametoDigitalPin(led), OUTPUT);
    pinMode(pinNametoDigitalPin(board_pins::kKey), INPUT_PULLDOWN);

    const bool reset_by_watchdog = watchdog::caused_last_reset();
    const bool watchdog_ok = watchdog::begin(kWatchdogTimeoutMs);
    hx711::begin();
    console::begin(watchdog_ok, reset_by_watchdog);
}

void loop() {
    watchdog::reload();
    int32_t counts = 0;
    if (hx711::poll(counts)) {
        toggle_led();
        console::on_reading(counts);
    }
    poll_key();
    console::poll();
}
