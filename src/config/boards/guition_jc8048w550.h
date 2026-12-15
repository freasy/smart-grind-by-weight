#pragma once

//==============================================================================
// GUITION JC8048W550 BOARD CONFIGURATION
//==============================================================================
// ESP32-S3 (N16R8) with a 5" 800x480 ST7262 RGB-parallel panel and a GT911
// capacitive touch controller. Selected with -DHW_BOARD_GUITION_JC8048W550.
//
// Do not include this file directly: it is pulled in by hardware.h, which is
// reached through constants.h.
//
// The UI renders at the panel's native resolution: 800x480 when the panel is
// mounted lying (landscape), 480x800 when standing (portrait). Sizes keep the
// 280x456 design values; full-width elements stretch (src/ui/ui_metrics.h).

//------------------------------------------------------------------------------
// PANEL AND UI VIEWPORT
//------------------------------------------------------------------------------
#define HW_PANEL_WIDTH_PX 800                                                  // Physical panel width
#define HW_PANEL_HEIGHT_PX 480                                                 // Physical panel height

#define HW_DISPLAY_MINIMAL_BRIGHTNESS_PERCENT 15                               // Minimum brightness percentage (to avoid too dim to see)
#define HW_DISPLAY_SUPPORTS_ORIENTATION 1                                      // Landscape/portrait (+180°) selectable in Menu → Display
#ifndef HW_MAX_PROFILES
#define HW_MAX_PROFILES 8                                                      // LVGL objects live in PSRAM here, so all stored profiles fit as tabs
#endif
#define HW_DISPLAY_NATIVE_LAYOUT 1                                             // UI laid out for the panel size (src/ui/ui_metrics.h)
#define HW_DISPLAY_SLOW_FULL_REDRAW 1                                          // A full-screen frame takes ~150 ms here (PSRAM framebuffers)
#define HW_DISPLAY_DRAW_BUFFER_BYTES (280 * 40 * 2)                            // LVGL draw buffer in internal RAM (as before: 40 rows of the old 280 px UI); rows = bytes / (2 x width)

//------------------------------------------------------------------------------
// RGB PARALLEL PANEL (ST7262)
//------------------------------------------------------------------------------
#define HW_RGB_PIN_DE 40                                                       // Data enable
#define HW_RGB_PIN_VSYNC 41                                                    // Vertical sync
#define HW_RGB_PIN_HSYNC 39                                                    // Horizontal sync
#define HW_RGB_PIN_PCLK 42                                                     // Pixel clock

#define HW_RGB_PIN_R0 45                                                       // Red data lines (LSB first)
#define HW_RGB_PIN_R1 48
#define HW_RGB_PIN_R2 47
#define HW_RGB_PIN_R3 21
#define HW_RGB_PIN_R4 14

#define HW_RGB_PIN_G0 5                                                        // Green data lines (LSB first)
#define HW_RGB_PIN_G1 6
#define HW_RGB_PIN_G2 7
#define HW_RGB_PIN_G3 15
#define HW_RGB_PIN_G4 16
#define HW_RGB_PIN_G5 4

#define HW_RGB_PIN_B0 8                                                        // Blue data lines (LSB first)
#define HW_RGB_PIN_B1 3
#define HW_RGB_PIN_B2 46
#define HW_RGB_PIN_B3 9
#define HW_RGB_PIN_B4 1

#define HW_RGB_PCLK_HZ 22000000                                                // Pixel clock: ~53.7 Hz refresh (16 MHz flickered, 24 MHz underran on full redraws)
#define HW_RGB_PCLK_ACTIVE_NEG 1                                               // Sample data on the falling clock edge
#define HW_RGB_HSYNC_POLARITY 0
#define HW_RGB_HSYNC_FRONT_PORCH 8
#define HW_RGB_HSYNC_PULSE_WIDTH 4
#define HW_RGB_HSYNC_BACK_PORCH 8
#define HW_RGB_VSYNC_POLARITY 0
#define HW_RGB_VSYNC_FRONT_PORCH 8
#define HW_RGB_VSYNC_PULSE_WIDTH 4
#define HW_RGB_VSYNC_BACK_PORCH 8
#define HW_RGB_BOUNCE_BUFFER_PX (HW_PANEL_WIDTH_PX * 10)                       // Internal-RAM bounce buffer (2 x 16 KB): CPU feeds the panel, no PSRAM-DMA tearing
#define HW_RGB_ISR_CORE 1                                                      // Core running the panel ISR + bounce copies (core 0 is shared with the BT controller ISRs: picture jumped)
#define HW_RGB_INIT_TASK_STACK_BYTES 4096                                      // Stack of the one-shot task that creates the panel on HW_RGB_ISR_CORE

//------------------------------------------------------------------------------
// MEMORY
//------------------------------------------------------------------------------
// LVGL allocates its objects with plain malloc; by default allocations below
// 4 KB fill internal RAM first, which starves FreeRTOS objects and the panel's
// bounce buffer. From display init on, malloc() requests of this size or more
// prefer PSRAM. Explicit-caps allocations (task stacks, NimBLE, DMA) are unaffected.
#define HW_MALLOC_INTERNAL_BELOW_BYTES 32

//------------------------------------------------------------------------------
// BACKLIGHT (LEDC PWM)
//------------------------------------------------------------------------------
#define HW_BACKLIGHT_PIN 2                                                     // Backlight enable, active high
#define HW_BACKLIGHT_PWM_FREQ_HZ 200                                           // PWM frequency (backlight driver swallows short pulses at 1 kHz+)
#define HW_BACKLIGHT_PWM_RESOLUTION_BITS 10                                    // PWM duty resolution
#define HW_BACKLIGHT_GAMMA 1.0f                                                // Curve: duty = brightness^gamma (1.0 keeps 15% minimum visible)

//------------------------------------------------------------------------------
// TOUCH CONTROLLER (GT911, I2C)
//------------------------------------------------------------------------------
#define HW_TOUCH_I2C_SDA_PIN 19                                                // I2C data (also the S3 native USB D- pad)
#define HW_TOUCH_I2C_SCL_PIN 20                                                // I2C clock (also the S3 native USB D+ pad)
#define HW_TOUCH_RESET_PIN 38                                                  // GT911 reset, active low
#define HW_TOUCH_I2C_ADDRESS 0x5D                                              // GT911 primary address
#define HW_TOUCH_I2C_ADDRESS_ALT 0x14                                          // GT911 alternate address (INT high at reset)

//------------------------------------------------------------------------------
// LOAD CELL AND MOTOR (see docs/DEVELOPMENT.md)
//------------------------------------------------------------------------------
// GPIO17/18 are on header P3 and on header P4; on the K6 station the HX711 is
// soldered to P3. GPIO18 is the Waveshare motor relay pin, so it is only ever an
// input here: a Guition image flashed onto the grinder by mistake cannot switch
// the motor on.
#define HW_LOADCELL_SCK_PIN 17                                                 // HX711 serial clock (header P3 or P4)
#define HW_LOADCELL_DOUT_PIN 18                                                // HX711 data output (header P3 or P4; external pull-up; the audio amp's LRCLK input, not the GT911 INT)

// K6 station motor: Aslong PG42-775 (~14 A at start) on a DFRobot DRI0042 H-bridge,
// 6.5 A supply. The three signals use the micro-SD slot (breakout adapter). Measured
// at boot: GPIO11/13 have external pull-ups (IN1/IN2 high/high = driver idle during
// reset), GPIO12 has none and the DRI0042 pulls its PWM input low, so the motor
// cannot run while the board boots, resets or is flashed.
#ifndef HW_MOTOR_RELAY_PIN
#define HW_MOTOR_RELAY_PIN 12                                                  // DRI0042 PWM (SD CLK, microSD contact 5)
#endif
#ifndef HW_MOTOR_IN1_PIN  // a test build may override the drive settings (docs/DEVELOPMENT.md)
#define HW_MOTOR_IN1_PIN 11                                                    // DRI0042 IN1 (SD CMD, contact 3)
#endif
#ifndef HW_MOTOR_IN2_PIN
#define HW_MOTOR_IN2_PIN 13                                                    // DRI0042 IN2 (SD DAT0, contact 7); low = forward only, reverse unused
#endif
#ifndef HW_MOTOR_DRIVE_ID
#define HW_MOTOR_DRIVE_ID 2                                                    // H-bridge, soft start, coasting stop (1 = braking stop)
#endif
#define HW_MOTOR_LATENCY_TO_COAST_RATIO 1.0f                                   // Coasting stop: tune on the real motor
#ifndef HW_MOTOR_STOP_COAST_MS
#define HW_MOTOR_STOP_COAST_MS 2000                                            // Unloaded, the PG42-775 runs out for more than 1 s
#endif
#ifndef HW_MOTOR_SOFT_START_MS
#define HW_MOTOR_SOFT_START_MS 300                                             // Ramp 40 % -> 100 % duty
#endif
