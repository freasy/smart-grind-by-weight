#pragma once
#include <cstdint>

// HX711 at gain 128, channel A. Nothing here waits for the chip.
namespace hx711 {

enum class Signal : uint8_t {
    Ok,
    NoData,     // DT stays high: no finished conversion
    StuckLow,   // DT stays low although the reading was clocked out
};

// Restarts the HX711; readings arrive about half a second later.
void begin();

// Call from loop(). True: `counts` is a new, settled reading.
bool poll(int32_t& counts);

// Looks at the time since the last reading.
Signal signal();

// Measured output rate (10 or 80, set by the board's RATE pin), 0 before the second reading.
double samples_per_second();

}  // namespace hx711
