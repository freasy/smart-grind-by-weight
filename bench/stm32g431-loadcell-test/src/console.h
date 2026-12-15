#pragma once
#include <cstdint>

// Serial console on the USB CDC port: commands in, weights and test results out.
// The command list is in README.md and behind the `help` command.
namespace console {

// watchdog_ok: false if the watchdog could not be started (shown in `status`).
// watchdog_reset: the watchdog caused the last reset.
void begin(bool watchdog_ok, bool watchdog_reset);

// Call from loop(): reads input, runs commands, ends measurements.
void poll();

// Every new HX711 reading.
void on_reading(int32_t counts);

// KEY button: `tare`; during `live` the display goes on afterwards.
void on_key();

}  // namespace console
