#pragma once
#include <Arduino.h>

#include "stm32yyxx_ll_utils.h"

// WeAct STM32G431 core board <-> DFRobot DRI0042. The three motor pins exist on
// every board variant (CBU6/CBT6, short/long), are 5 V tolerant and stay high
// impedance while the MCU is in reset or in the ROM bootloader. README.md lists
// the pins that were ruled out and why.
namespace board_pins {

constexpr PinName kMotorPwm = PB_7_ALT1;  // TIM4_CH2 -> DRI0042 PWM
constexpr PinName kMotorIn1 = PB_9;       // -> DRI0042 IN1 (high = forward)
constexpr PinName kMotorIn2 = PB_5;       // -> DRI0042 IN2 (high = reverse)
constexpr PinName kKey = PC_13;           // KEY button to 3V3: pressed = high

// The user LED (active high) is on PC6 on the QFN board (STM32G431CBU6) and on
// PA8 on the LQFP board (CBT6); the package code tells them apart.
inline PinName led() {
    return LL_GetPackageType() == LL_UTILS_PACKAGETYPE_LQFP48 ? PA_8 : PC_6;
}

}  // namespace board_pins
