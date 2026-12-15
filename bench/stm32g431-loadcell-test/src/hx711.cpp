#include "hx711.h"

#include <Arduino.h>

#include "loadcell_pins.h"
#include "scale_math.h"

namespace hx711 {
namespace {

using loadcell_pins::kClock;
using loadcell_pins::kData;

constexpr int kDataBits = 24;
constexpr uint32_t kNoDataMs = 500;      // at 10 SPS a reading is due every 100 ms
constexpr uint32_t kSettlingMs = 400;    // datasheet: after power-up at 10 SPS
constexpr uint32_t kPowerDownUs = 100;   // SCK high for more than 60 us switches the chip off

bool has_reading = false;
uint32_t last_reading_ms = 0;
uint32_t last_reading_us = 0;
uint32_t data_since_ms = 0;  // start of the current uninterrupted run of readings
double mean_interval_us = 0;

// One clock pulse; returns the bit the HX711 put on DT. An interrupt while SCK is
// high could last long enough to switch the chip off, one while it is low does no harm.
bool clock_bit() {
    noInterrupts();
    digitalWriteFast(kClock, HIGH);
    delayMicroseconds(1);
    const bool bit = digitalReadFast(kData) != 0;
    digitalWriteFast(kClock, LOW);
    interrupts();
    delayMicroseconds(1);
    return bit;
}

uint32_t clock_out_reading() {
    uint32_t raw = 0;
    for (int i = 0; i < kDataBits; ++i) {
        raw = (raw << 1) | (clock_bit() ? 1u : 0u);
    }
    clock_bit();  // 25th pulse: the next conversion is channel A, gain 128
    return raw;
}

void track_timing() {
    const uint32_t now_ms = millis();
    const uint32_t now_us = micros();
    if (!has_reading || now_ms - last_reading_ms > kNoDataMs) {
        data_since_ms = now_ms;
        mean_interval_us = 0;
    } else {
        const double interval_us = now_us - last_reading_us;
        mean_interval_us = mean_interval_us == 0 ? interval_us : mean_interval_us + (interval_us - mean_interval_us) / 8;
    }
    has_reading = true;
    last_reading_ms = now_ms;
    last_reading_us = now_us;
}

}  // namespace

void begin() {
    digitalWriteFast(kClock, LOW);
    pinMode(pinNametoDigitalPin(kClock), OUTPUT);
    pinMode(pinNametoDigitalPin(kData), INPUT_PULLUP);  // an open line reads as "no data"
    digitalWriteFast(kClock, HIGH);
    delayMicroseconds(kPowerDownUs);
    digitalWriteFast(kClock, LOW);
}

bool poll(int32_t& counts) {
    if (digitalReadFast(kData)) {
        return false;  // conversion still running
    }
    const uint32_t raw = clock_out_reading();
    if (!digitalReadFast(kData)) {
        return false;  // a real HX711 releases DT after the 25th pulse
    }
    track_timing();
    counts = scale_math::decode_24bit(raw);
    return millis() - data_since_ms >= kSettlingMs;
}

Signal signal() {
    if (has_reading && millis() - last_reading_ms <= kNoDataMs) {
        return Signal::Ok;
    }
    return digitalReadFast(kData) ? Signal::NoData : Signal::StuckLow;
}

double samples_per_second() {
    return mean_interval_us > 0 ? 1e6 / mean_interval_us : 0;
}

}  // namespace hx711
