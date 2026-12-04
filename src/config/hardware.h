#pragma once

//==============================================================================
// HARDWARE CONFIGURATION CONSTANTS
//==============================================================================
// This file contains hardware-specific configuration values that define the
// physical characteristics and constraints of the ESP32-S3 coffee grinder system.
// These values are tied to the specific hardware implementation and should only
// be modified when changing hardware components.

//------------------------------------------------------------------------------
// BOARD SELECTION
//------------------------------------------------------------------------------
// Default board: Waveshare ESP32-S3 Touch AMOLED 1.64 (values below).
// -DHW_BOARD_GUITION_JC8048W550 selects the Guition 5" board, whose pins and
// display specifications live in boards/guition_jc8048w550.h.
#if defined(HW_BOARD_GUITION_JC8048W550)
#include "boards/guition_jc8048w550.h"
#else
//------------------------------------------------------------------------------
// GPIO PIN ASSIGNMENTS
//------------------------------------------------------------------------------
// Touch Controller (I2C)
#define HW_TOUCH_I2C_SDA_PIN 47                                                // I2C data pin for capacitive touch controller
#define HW_TOUCH_I2C_SCL_PIN 48                                                // I2C clock pin for capacitive touch controller
#define HW_TOUCH_I2C_ADDRESS 0x38                                              // I2C address of FT3168 touch controller

// Display Controller (QSPI)
#define HW_DISPLAY_CS_PIN 9                                                    // SPI chip select for display controller
#define HW_DISPLAY_SCK_PIN 10                                                  // SPI clock for display controller
#define HW_DISPLAY_D0_PIN 11                                                   // SPI data line 0 (QSPI mode)
#define HW_DISPLAY_D1_PIN 12                                                   // SPI data line 1 (QSPI mode)
#define HW_DISPLAY_D2_PIN 13                                                   // SPI data line 2 (QSPI mode)
#define HW_DISPLAY_D3_PIN 14                                                   // SPI data line 3 (QSPI mode)
#define HW_DISPLAY_RESET_PIN 21                                                // Display reset pin

// Load Cell ADC Pins
#define HW_LOADCELL_DOUT_PIN 3                                                 // HX711 data output pin
#define HW_LOADCELL_SCK_PIN 2                                                  // HX711 serial clock pin

// Motor Control
#define HW_MOTOR_RELAY_PIN 18                                                  // GPIO pin for grinder motor control relay
#endif // HW_BOARD_GUITION_JC8048W550

// Motor startup
#define HW_GRINDER_SETTLING_TIME_MS 500                                        // Startup transient immunity (tune based on mechanical rigidity, 0 to disable)

//------------------------------------------------------------------------------
// MOTOR DRIVE (LEDC PWM on HW_MOTOR_RELAY_PIN)
//------------------------------------------------------------------------------
// HW_MOTOR_RELAY_PIN switches the motor: a relay/SSR input, or the PWM input of an
// H-bridge. With an H-bridge (e.g. DFRobot DRI0042) HW_MOTOR_IN1_PIN/IN2_PIN select
// the direction: IN1 high + IN2 low = forward, both low = brake.
// -1 = no H-bridge (the motor pin alone switches the motor).
#ifndef HW_MOTOR_IN1_PIN
#define HW_MOTOR_IN1_PIN -1                                                    // H-bridge IN1 (-1 = none)
#endif
#ifndef HW_MOTOR_IN2_PIN
#define HW_MOTOR_IN2_PIN -1                                                    // H-bridge IN2 (-1 = none)
#endif

// Identifies the motor drive. The stored Tune Pulses latency is reset to the
// default when it changes, because a new drive (soft start, braking or coasting
// stop) changes the motor's response.
#ifndef HW_MOTOR_DRIVE_ID
#define HW_MOTOR_DRIVE_ID 0                                                    // 0 = on/off switch (relay, SSR)
#endif

// Coast after the motor stops, relative to the measured start latency (weight
// mode predicts when to stop with it). A braking H-bridge stops the burrs faster
// than a motor that is switched off or left to coast (HW_MOTOR_STOP_COAST_MS).
#ifndef HW_MOTOR_LATENCY_TO_COAST_RATIO
#define HW_MOTOR_LATENCY_TO_COAST_RATIO 1.0f
#endif

// A normal stop (the end of a grind or of a pulse, the STOP button) can let the motor coast instead
// of braking it: the duty goes to 0 with the direction input kept, and the brake
// (IN1 = IN2 = low) follows HW_MOTOR_STOP_COAST_MS later. 0 = brake at once.
// Automatic safety stops (timeout, no flow, errors) always brake at once. Needs an H-bridge
// that lets the motor coast at 0 % duty, as the DRI0042 does.
#ifndef HW_MOTOR_STOP_COAST_MS
#define HW_MOTOR_STOP_COAST_MS 0                                               // Coast time before the brake; 0 = no coasting stop
#endif

// Soft start for a DC gear motor: every start ramps the duty from
// HW_MOTOR_SOFT_START_DUTY_PERCENT to 100 % over HW_MOTOR_SOFT_START_MS, which
// keeps the start current within the power supply. 0 = switch fully on at once,
// as before (relays and SSRs must never get PWM). A stop has no ramp.
#ifndef HW_MOTOR_SOFT_START_MS
#define HW_MOTOR_SOFT_START_MS 0                                               // Ramp time; 0 = no soft start (relay/SSR)
#endif
#ifndef HW_MOTOR_SOFT_START_DUTY_PERCENT
#define HW_MOTOR_SOFT_START_DUTY_PERCENT 40                                    // Duty the ramp starts from
#endif
#ifndef HW_MOTOR_SOFT_START_PULSES
#define HW_MOTOR_SOFT_START_PULSES 1                                           // 0 = pulses (corrections, PULSE, motor test, autotune) start at full duty
#endif
#ifndef HW_MOTOR_PWM_FREQ_HZ
#define HW_MOTOR_PWM_FREQ_HZ 10000                                             // PWM frequency during the ramp
#endif
#define HW_MOTOR_PWM_RESOLUTION_BITS 10                                        // Duty resolution
#define HW_MOTOR_LEDC_CHANNEL 7                                                // Fixed LEDC channel; automatic channels (backlight) start at 0

#if HW_MOTOR_SOFT_START_DUTY_PERCENT < 1 || HW_MOTOR_SOFT_START_DUTY_PERCENT > 99
#error "HW_MOTOR_SOFT_START_DUTY_PERCENT must be 1-99"
#endif
#if HW_MOTOR_STOP_COAST_MS > 0 && (HW_MOTOR_IN1_PIN < 0 || HW_MOTOR_IN2_PIN < 0)
#error "HW_MOTOR_STOP_COAST_MS needs an H-bridge (HW_MOTOR_IN1_PIN and HW_MOTOR_IN2_PIN)"
#endif
#if HW_MOTOR_SOFT_START_MS >= HW_GRINDER_SETTLING_TIME_MS
#error "The motor ramp must end before HW_GRINDER_SETTLING_TIME_MS, or the stop decision sees the ramp"
#endif

//------------------------------------------------------------------------------
// LOAD CELL ADC SPECIFICATIONS
//------------------------------------------------------------------------------
// Sample rate configuration
#define HW_LOADCELL_SAMPLE_RATE_SPS 10                                         // Current sample rate setting
#define HW_LOADCELL_SAMPLE_INTERVAL_MS (1000 / HW_LOADCELL_SAMPLE_RATE_SPS)   // Calculated sample interval

// Calibration validation
#define HW_LOADCELL_CAL_MIN_ADC_VALUE 1000                                    // Minimum ADC value to confirm weight placed on scale

#if !defined(HW_BOARD_GUITION_JC8048W550)
//------------------------------------------------------------------------------
// DISPLAY SPECIFICATIONS  
//------------------------------------------------------------------------------
#define HW_DISPLAY_WIDTH_PX 280                                                // LCD width in pixels
#define HW_DISPLAY_HEIGHT_PX 456                                               // LCD height in pixels
#define HW_DISPLAY_OFFSET_X_PX 0                                               // X offset for display positioning
#define HW_DISPLAY_ROTATION_DEG 0                                              // Display rotation angle
#define HW_DISPLAY_IPS_INVERT_X 180                                            // IPS X-axis inversion setting
#define HW_DISPLAY_IPS_INVERT_Y 24                                             // IPS Y-axis inversion setting
#define HW_DISPLAY_COLOR_ORDER 20                                              // Color channel ordering
#define HW_DISPLAY_MINIMAL_BRIGHTNESS_PERCENT 15                               // Minimum brightness percentage (to avoid too dim to see)
#endif // !HW_BOARD_GUITION_JC8048W550

// Display capabilities (a board header may enable them)
#ifndef HW_DISPLAY_SUPPORTS_ORIENTATION
#define HW_DISPLAY_SUPPORTS_ORIENTATION 0                                      // 1 = mounting orientation selectable at runtime (Menu → Display)
#endif
#ifndef HW_DISPLAY_NATIVE_LAYOUT
#define HW_DISPLAY_NATIVE_LAYOUT 0                                             // 1 = UI laid out for the display size (full-width elements stretch); 0 = fixed 280x456 layout
#endif
#ifndef HW_DISPLAY_SLOW_FULL_REDRAW
#define HW_DISPLAY_SLOW_FULL_REDRAW 0                                          // 1 = a full-screen redraw takes long: tabs change in one step, no needless restyling
#endif

// Profiles shown on the ready screen. Every profile tab is built at boot from
// internal RAM, before the FreeRTOS task stacks are allocated, so the board's
// free internal RAM sets this limit (a board header may raise it; a build flag
// -DHW_MAX_PROFILES=<n> overrides it for testing). The stored list can hold up
// to USER_PROFILE_MAX_COUNT profiles on every board.
#ifndef HW_MAX_PROFILES
#define HW_MAX_PROFILES 5                                                      // Waveshare: profiles that can be created and shown as tabs
#endif

//------------------------------------------------------------------------------
// SERIAL COMMUNICATION
//------------------------------------------------------------------------------
#define HW_SERIAL_BAUD_RATE 115200                                             // UART baud rate for debug/logging output
