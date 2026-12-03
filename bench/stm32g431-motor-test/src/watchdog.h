#pragma once
#include <cstdint>

// Independent watchdog (IWDG, clocked by the LSI oscillator). If the main loop
// stops calling reload(), the MCU resets: its pins go high impedance, the
// DRI0042's PWM input falls low and the motor stops.
namespace watchdog {

// Starts the watchdog. False: it could not be set to the timeout (it may still
// be running with another one).
bool begin(uint32_t timeout_ms);

void reload();

// True if the watchdog caused the last reset. Clears the reset flags.
bool caused_last_reset();

}  // namespace watchdog
