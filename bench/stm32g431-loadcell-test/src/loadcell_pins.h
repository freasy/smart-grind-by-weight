#pragma once
#include <Arduino.h>

// HX711 board <-> WeAct STM32G431 core board. LED and KEY are in the motor jig's
// board_pins.h. README.md says why these two pins.
namespace loadcell_pins {

constexpr PinName kClock = PB_10;  // -> HX711 SCK
constexpr PinName kData = PB_11;   // <- HX711 DT; 3.3 V only: power the HX711 from 3V3

}  // namespace loadcell_pins
