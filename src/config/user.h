#pragma once

//==============================================================================
// USER CONFIGURATION PARAMETERS
//==============================================================================
// This file contains user-configurable parameters that affect coffee grinding
// behavior, UI responsiveness, and device operation. These are the primary
// settings that users might want to modify to customize their grinder.

//------------------------------------------------------------------------------
// COFFEE PROFILES
//------------------------------------------------------------------------------
#define USER_PROFILE_MAX_COUNT 8                                               // Profiles the stored list can hold (NVS blob, same on every board); the board limit HW_MAX_PROFILES caps how many can be created
#define USER_PROFILE_NAME_MAX_CHARS 10                                         // Maximum visible characters in a profile name
#define USER_PROFILE_NAME_MAX_LENGTH (USER_PROFILE_NAME_MAX_CHARS + 1)         // Name buffer size including the terminating NUL
#define USER_DEFAULT_PROFILE_INDEX 1                                           // Profile selected on a fresh device (DOUBLE)

// Factory default profiles (also used to migrate the legacy 3-slot layout)
#define USER_SINGLE_ESPRESSO_WEIGHT_G 9.0f                                     // Single espresso default weight
#define USER_DOUBLE_ESPRESSO_WEIGHT_G 18.0f                                    // Double espresso default weight  
#define USER_CUSTOM_PROFILE_WEIGHT_G 21.5f                                     // Custom profile default weight
#define USER_MOKA4_PROFILE_WEIGHT_G 21.2f                                      // Moka pot (4 cups) default weight

#define USER_SINGLE_ESPRESSO_TIME_S 5.0f                                       // Single espresso default grind time
#define USER_DOUBLE_ESPRESSO_TIME_S 10.0f                                      // Double espresso default grind time
#define USER_CUSTOM_PROFILE_TIME_S 12.0f                                       // Custom profile default grind time
#define USER_MOKA4_PROFILE_TIME_S 32.0f                                        // Moka pot (4 cups) default grind time

// Grinder setting: clicks from zero (burrs closed), a hint shown to the user; 0 = not set
#define USER_SINGLE_ESPRESSO_GRINDER_SETTING 30                                // Single espresso default grinder setting
#define USER_DOUBLE_ESPRESSO_GRINDER_SETTING 30                                // Double espresso default grinder setting
#define USER_CUSTOM_PROFILE_GRINDER_SETTING 0                                  // Custom profile: not set
#define USER_MOKA4_PROFILE_GRINDER_SETTING 80                                  // Moka pot (4 cups) default grinder setting
#define USER_GRINDER_SETTING_START 30                                          // First value when + is tapped on a profile without a setting
#define USER_GRINDER_SETTING_MAX 240                                           // Highest setting (KINGrinder K6: 4 turns of 60 clicks)

// Weight limits
#define USER_MIN_TARGET_WEIGHT_G 5.0f                                          // Minimum allowed target weight
#define USER_MAX_TARGET_WEIGHT_G 1000.0f                                        // Maximum allowed target weight

#define USER_MIN_TARGET_TIME_S 0.5f                                            // Minimum allowed target time
#define USER_MAX_TARGET_TIME_S 60.0f                                           // Maximum allowed target time (time-mode timeout = target + GRIND_TIMEOUT_TIME_MODE_MARGIN_SEC)

//------------------------------------------------------------------------------
// WEIGHT/TIME ADJUSTMENTS
//------------------------------------------------------------------------------
#define USER_FINE_WEIGHT_ADJUSTMENT_G 0.1f                                     // Small weight increment for fine tuning
#define USER_FINE_TIME_ADJUSTMENT_S 0.1f                                       // Fine adjustment step for time editing

// USER_JOG parameters moved to system.h to be near SYS_JOG parameters

//------------------------------------------------------------------------------
// SCALE CALIBRATION
//------------------------------------------------------------------------------
#define USER_CALIBRATION_REFERENCE_WEIGHT_G 100.0f                             // Default reference weight for calibration
#define USER_DEFAULT_CALIBRATION_FACTOR -7050.0f                               // Default load cell calibration factor

//------------------------------------------------------------------------------
// SCREEN AUTO-DIMMING
//------------------------------------------------------------------------------
#define USER_SCREEN_AUTO_DIM_TIMEOUT_MS 300000                                 // Time before screen dims due to inactivity
#define USER_SCREEN_BRIGHTNESS_NORMAL 1.0f                                     // Normal screen brightness
#define USER_SCREEN_BRIGHTNESS_DIMMED 0.35f                                    // Dimmed screen brightness
#define USER_WEIGHT_ACTIVITY_THRESHOLD_G 1.0f                                  // Weight change threshold for screen timeout reset (grams)

// Screensaver: falling coffee grounds on black, at normal brightness; the auto-dim
// above still dims it later. Only on the ready screen and the menus.
#ifndef USER_SCREENSAVER_TIMEOUT_MS  // a test build may shorten it
#define USER_SCREENSAVER_TIMEOUT_MS 120000                                     // Idle time (no touch, no weight change) before the screensaver starts
#endif
#define USER_SCREENSAVER_WEIGHT_WAKE_WINDOW_MS 1000                            // A weight change within this window wakes the screen

//------------------------------------------------------------------------------
// AUTO ACTIONS
//------------------------------------------------------------------------------
#define USER_AUTO_GRIND_TRIGGER_DELTA_G 50.0f                                   // Weight change threshold used for auto actions (grams)
#define USER_AUTO_GRIND_TRIGGER_WINDOW_MS 5000                                  // Time window for delta detection (milliseconds)
#define USER_AUTO_GRIND_TRIGGER_SETTLING_MS 1000                                // Settling period after trigger detection before confirmation (milliseconds)
#define USER_AUTO_GRIND_REARM_DELAY_MS 1500                                     // Minimum delay between auto actions (milliseconds)
