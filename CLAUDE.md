## Project Overview

ESP32-S3 intelligent coffee scale with grind-by-weight functionality. Features predictive grinding system, LVGL touch UI, and BLE OTA updates. Automatically grinds coffee beans to precise target weights using flow prediction and pulse correction algorithms.

## Essential Commands

All development tasks use the unified cross-platform Python tool:

```bash
# Build and upload
python3 tools/grinder.py build-upload

# Data analysis (exports data and launches Streamlit report)  
python3 tools/grinder.py analyze
```

**Common Commands:**
- `python3 tools/grinder.py build` - Build firmware only
- `python3 tools/grinder.py upload` - Upload latest firmware via BLE
- `python3 tools/grinder.py export` - Export grind data to database
- `python3 tools/grinder.py report` - Launch Streamlit report from existing data
- `python3 tools/grinder.py scan` - Scan for BLE devices
- `python3 tools/grinder.py info` - Get device system information
- `python3 tools/grinder.py clean` - Clean build artifacts

## Architecture

**4-Layer Architecture:**
1. **Hardware Layer** (`src/hardware/`): ESP32-S3 peripheral abstraction
2. **Control Layer** (`src/controllers/`): Business logic and algorithms  
3. **System Layer** (`src/system/`): State management
4. **UI Layer** (`src/ui/`): LVGL touchscreen interface

**Key Components:**
- **HardwareManager**: Central hardware coordinator
- **GrindController**: 9-phase state machine with predictive flow control, 10 pulse corrections, mechanical instability detection, and time mode additional pulses
- **LoadCell (HX711)**: Multi-mode precision weight measurement (instant, smoothed, filtered), calibration flag, noise diagnostics
- **DiagnosticsController**: System health monitoring (calibration status, sustained noise, mechanical instability), state persistence, hysteresis, priority-based warnings
- **UIManager**: 7 screens with LVGL integration; menu page surfaces quick Tools (Scale view, Calibrate, Tune Pulses, Motor Test) followed by Settings (Profiles, Bluetooth, Display: brightness + orientation on boards with `HW_DISPLAY_SUPPORTS_ORIENTATION`, Grind Settings) and Info sections (Diagnostics, System Info, Logs & Data, Lifetime Stats), warning icon indicator, split-button layout for time mode pulses; on the Guition in landscape a three-column dashboard (`DashboardScreen` / `DashboardUIController`) replaces the ready and grinding screens (docs/DEVELOPMENT.md); its Settings button opens a one-page settings screen instead of the menu list (`SettingsScreen` / `SettingsUIController`, `UIState::SETTINGS` = `UIManager::settings_home_state()` in landscape, preference writes shared with the menu through `SettingsActions`); its Scale and Calibrate buttons open one Scale page (`ScaleScreen` / `ScaleUIController`, `UIState::SCALE`: live weight, Tare and load-cell health left, calibration steps right; calibration logic shared with the portrait `CalibrationScreen` through `CalibrationFlow`)
- **StateMachine**: Central state coordination (READY → GRINDING → GRIND_COMPLETE)
- **Screensaver** (`Screensaver`, `src/ui/screens/screensaver.*`, driven by `ScreenTimeoutController`): after `USER_SCREENSAVER_TIMEOUT_MS` (2 min) without touch or weight change on READY/MENU/SETTINGS/PROFILES/SCALE/EDIT (SCALE only while no calibration runs) (not during the Motor Test or a blocking overlay), coffee grounds fall into a cup on black. It lives on `lv_layer_top` (covers every screen, the landscape dashboard included); its objects exist only while it shows (`[HEAP]` logs around show/hide). 10 fps, only small objects move (partial redraws). Every hide calls `lv_indev_wait_release()` on the pointer input, so the waking touch never reaches a widget, also when `ScreenTimeoutController` sees the touch timestamp before LVGL reads the press; not shown over the profile name keyboard (portrait page or landscape Profiles keyboard, `UIManager::profiles_keyboard_open()`); a weight change within `USER_SCREENSAVER_WEIGHT_WAKE_WINDOW_MS` or a state change closes it too. The 5-min auto-dim is unchanged and dims it

**Update Intervals:** 20ms grind control, 25ms load cell (active), 50ms UI/hardware

**Grind → UI events** (`GrindController::emit_ui_event`, drained by `process_queued_ui_events` on the UI task):
- **State events** (phase changes, COMPLETED, TIMEOUT, STOPPED, pulses) use their own 10-slot queue; progress can never push them out
- **Progress** goes into a 16-deep queue of compact `GrindProgressSample`s (one per 20 ms control cycle, the chart needs each one); when the UI is more than 320 ms behind, the oldest sample is dropped and the drop count is logged (`UI behind`)
- The UI task delivers both in emit order (global sequence number); progress older than the last applied state is skipped
- **Resync**: a state event that cannot be queued, or a gap in the state-event numbers, makes the UI rebuild its state from the controller's current phase (`make_phase_event`), once per loss, logged as `Resync to phase`; a resync to IDLE is ignored once the UI has left the grind screens (`StateMachine::is_grind_flow()`)
- Stress-test flags (debug builds only): `DEBUG_UI_STALL_MS` (slows every UI cycle), `DEBUG_UI_DROP_STATE_EVENT_EVERY` (treats every Nth state event as lost), `DEBUG_SIMULATE_BROWNOUT_BOOT` (every boot acts as after a brownout), `DEBUG_CLEAR_CALIBRATION_ON_BOOT` (clears the calibrated flag once at boot, bench aid for the uncalibrated boot path; never on in a normal build)
- **Brownout-safe backlight (Guition):** after a brownout reset (`ESP_RST_BROWNOUT`) the backlight stays at 100 %, steady with no PWM switching, for that session (`DisplayManager::init()` / `set_brightness()`), because the 200 Hz switch-on spikes brown out a weak 5 V supply (DRI0042 5VO, 500 mA) and a saved dimmed brightness would boot-loop; the Guition needs a 5 V supply of at least 1 A

**Motor drive** (`Grinder`, plans: docs/superpowers/plans/2026-12-01-motor-soft-start.md, 2026-12-03-motor-coast-stop.md):
- The motor pin is an LEDC PWM output on both boards; every start ramps the duty from `HW_MOTOR_SOFT_START_DUTY_PERCENT` (40) to 100 % over `HW_MOTOR_SOFT_START_MS` (software ramp: periodic `esp_timer`, one duty count per step, `HW_MOTOR_PWM_FREQ_HZ` 10 kHz), then stays high. Waveshare: 0 ms = plain on/off on its relay pin (relays/SSRs must never get PWM); Guition (K6 station, PG42-775 on a DFRobot DRI0042 H-bridge): 300 ms. `HW_MOTOR_SOFT_START_PULSES 0` makes pulses start at full duty
- H-bridge (`HW_MOTOR_IN1_PIN`/`IN2_PIN`, Guition PWM 12, IN1 11, IN2 13 on the SD slot): start = IN1 high, IN2 low; `stop()` = both low (brake) + duty 0, at once. Duty and bridge change only under `motor_lock_`, so a late ramp step cannot restart a stopped motor. `start_pulse()` ends on a one-shot `esp_timer` (`is_pulse_complete()` reads its flag, no pin read)
- **Two stops:** `stop()` brakes at once and is for automatic safety stops only (timeout, no flow, negative weight, errors, Motor Test time limit). `coast_stop()` is the normal end of a run (end of the predictive phase, of a time grind, of the prime run) and the user's STOP button (`GrindController::stop_grind()`), and every pulse ends the same way: with `HW_MOTOR_STOP_COAST_MS` > 0 (Guition 2000, needs an H-bridge) the duty goes to 0 with IN1 kept high, the DRI0042 lets the motor coast, and a one-shot `esp_timer` sets the bridge to brake after that time (a start or a `stop()` in between cancels it). With 0 (Waveshare) it is `stop()`. Never call `stop()` for a normal end on the Guition: the brake stops the gear motor abruptly
- A change of `HW_MOTOR_DRIVE_ID` resets the stored Tune Pulses latency (pref `motor_drv`); Guition: 2 = coasting stop. `HW_MOTOR_LATENCY_TO_COAST_RATIO` is the board's coast ratio. Re-run Tune Pulses after a motor or drive change
- **Stall guard** (weight mode): less than `GRIND_NO_FLOW_MIN_GAIN_G` (0.3 g) gained within `GRIND_NO_FLOW_TIMEOUT_MS` (5 s) of the PREDICTIVE start stops the motor with "Err: no flow" (TIMEOUT)
- **Interrupted grind:** pref `grind_running` (namespace `grinder`) is true from `start_grind` until COMPLETED/TIMEOUT/IDLE (one NVS write each); if it is set at boot, `UIManager::check_interrupted_grind()` shows an "INTERRUPTED" notice once (one-button confirm: `cancel_text` nullptr)

**Grind Phases:**
- Standard phases: IDLE, INITIALIZING, SETUP, TARING, TARE_CONFIRM, PRIME, PRIME_SETTLING, PREDICTIVE, PULSE_DECISION, PULSE_EXECUTE, PULSE_SETTLING, FINAL_SETTLING, TIME_GRINDING, COMPLETED, TIMEOUT
- `TIME_ADDITIONAL_PULSE` - Dedicated phase for post-completion additional grinding pulses in time mode
- `PURGE_CONFIRM` - Pauses after chute operation (in Purge mode) to allow user to discard grinds before continuing to main grind
- **Timeout** (from grind start, includes taring, paused during PURGE_CONFIRM): weight mode 60 s (`GRIND_TIMEOUT_WEIGHT_MODE_SEC`), time mode target + 15 s (`GRIND_TIMEOUT_TIME_MODE_MARGIN_SEC`); `GRIND_TIMEOUT_SEC` (75 s) is the longest possible timeout and sizes the log buffers. Auto-stops and requires user acknowledgment

**Grinder Purge/Prime:**
- **Always runs** before weight-mode grinding to saturate the grinder for accurate latency detection
- **Prime mode**: Keeps coffee, continues immediately to PREDICTIVE phase
- **Purge mode** (default): Shows confirmation popup, waits for user to discard stale grinds, then continues
- **Configurable amount**: 0.1g-5.0g (default 1.0g), replaces old hardcoded `GRIND_PRIME_TARGET_WEIGHT_G`
- **Purge popup**: "Keep purge grinds from now on" checkbox switches mode from Purge → Prime in preferences
- **Logging disabled** during PURGE_CONFIRM phase to avoid capturing data while paused
- **Preferences**: `chute_mode` (int: 0=Prime, 1=Purge, default=1), `chute_amount_g` (float: 0.1-5.0, default=1.0)

**Time Mode Pulses:** Split-button completion screen (OK + PULSE), `TIME_ADDITIONAL_PULSE` phase, 100ms duration. `start_additional_pulse()` (UI task) starts the motor pulse before switching to that phase, so the grind task never polls a pulse that has not started

**Grind Settings:** Configurable through Menu → Grind Settings page
- **Mode Selection**: Radio buttons for Weight/Time mode selection
- **Swipe Gestures Toggle**: Enable/disable vertical swipe gestures for mode switching (default: disabled)
- **Automation**: Start on Cup and Return on Removal toggles
- **Purging**: Radio buttons (Prime/Purge) and Amount slider (0.1g-5.0g)
- **Preferences**: `swipe.enabled` (boolean), `grind_mode` (0=Weight, 1=Time), `chute_mode` (0=Prime, 1=Purge), `chute_amount_g` (float)
- **Behavior**: Swipe gestures only work when enabled; direct mode selection always works

**Profiles:** Editable list in Menu → Settings → Profiles (`ProfileController` + `profile_store`, UI in `ProfileEditorPages` / `ProfileEditorController`); on the Guition in landscape one page instead (`ProfilesScreen` / `ProfilesUIController`, `UIState::PROFILES`: list left, editor with − / + right, a tap on a number opens the number pad (`NumberPad`, also for the Scale page's known weight), values saved 1 s after the last change; also opened by a long press on the dashboard's target, docs/DEVELOPMENT.md)
- **List**: 1 to `HW_MAX_PROFILES` profiles (board config: Waveshare 5, Guition 8; each profile is a ready-screen tab built at boot from internal RAM before the task stacks); add (copies the selected profile's targets, opens the keyboard), rename, edit weight/time (shared EDIT screen via `UIManager::begin_profile_edit`), delete (confirmation; the last profile cannot be deleted)
- **Above the limit**: the stored list holds up to `USER_PROFILE_MAX_COUNT` (8) on every board. A list saved by a build with a higher limit is kept as it is: only the first `HW_MAX_PROFILES` get ready-screen tabs (`ProfileController::get_home_profile_count()`), the rest stay in the Profiles list (dimmed, editable, deletable), adding is blocked until the count is under the limit, and a selection past the limit falls back to the first profile
- **Defaults**: SINGLE 9 g / 5 s, DOUBLE 18 g / 10 s, CUSTOM 21.5 g / 12 s, MOKA 4 21.2 g / 32 s
- **Names**: up to 10 characters (A-Z, a-z, 0-9, space), entered with a phone-style keyboard (number row, QWERTY, shift, backspace, space, OK; key popovers)
- **Limits**: weight 5-1000 g, time 0.5-60 s (`USER_MAX_TARGET_TIME_S` + time-mode margin must fit `GRIND_TIMEOUT_SEC`, enforced by a static_assert)
- **Grinder setting** (clicks from zero, 0 = not set, max `USER_GRINDER_SETTING_MAX`): a hint per profile, stored on every board, shown and edited only on the Guition in landscape: label under the dashboard's target, third − / + row on the Profiles page, and a popup before a grind (`GrindingUIController::ask_for_grinder_setting()`) when profile and setting both differ from the last grind (`grinder_last`). Defaults 30 / 30 / none / 80
- **Stable ids**: each profile has a uint8 `id` that grind logs store as `profile_id` (factory ids SINGLE=0, DOUBLE=1, CUSTOM=2, MOKA 4=3; new profiles get the next free id). BLE `info` lists id → name; Streamlit shows unknown ids as "Profile <id>"
- **Ready screen**: one tab per profile in list order (at most `HW_MAX_PROFILES`), MENU tab last, page dots at the bottom; the MENU tab index equals the number of profile tabs (`UIManager::menu_tab_index()`)
- **Storage** (NVS namespace `grinder`, see `profile_store.h`): `profiles` = self-describing blob (header: version, header size, entry size, count; readers skip unknown appended fields and must accept the 20-byte entries from before the grinder setting; run the PC test `test/profile_store/` after storage changes), `prof_sel` = selected index (own key, so a swipe does not rewrite the list), `prof_next` = next id (survives a list rebuild so logged ids are not reused). A blob this firmware cannot parse is copied to `profiles_bak` before the list is rebuilt. The legacy keys `profile`, `weight0-2`, `time0-2` are migrated once on first boot and left untouched (an older firmware still reads them, but does not see edits made in the new firmware)
- **Memory**: on the Waveshare board LVGL objects use internal RAM. The profile list rows exist only while the list is shown; the profile page and the name page (text field + keyboard) are created when opened and deleted after leaving. `[HEAP]` log lines (`log_internal_heap`) report free internal RAM before and after task creation, around the editor pages and at the end of a grind
- **Lifetime stats**: the Single/Double/Custom shot counters are weight buckets (≤10 g / ≤22 g / more), not profile-based; time-only grinds are counted apart (see below)

**Time-only mode (no load cell):** for grinders built without an HX711 (plan: docs/superpowers/plans/2026-11-30-time-only-mode.md)
- **Setting**: Menu → Grind Settings → Load Cell "Installed" (pref namespace `load_cell`, key `installed`, bool, default true). A change asks for a restart; `HardwareManager::has_load_cell()` is read once at boot and is the single source for every layer
- **Boot**: no weight sampling task (the health check expects none), no CALIBRATION boot state, no load-cell diagnostics (`DiagnosticsController::update` returns early)
- **Mode**: `ProfileController::set_time_only()` makes the effective grind mode TIME; the stored `grind_mode` and the profiles' weights are kept for when the load cell is switched back on. Swipe and radio mode changes are ignored
- **Grind**: `GrindController::set_load_cell_installed(false)`: SETUP starts the motor and goes straight to TIME_GRINDING, FINAL_SETTLING goes straight to COMPLETED; no tare, settling, weight reads, negative-weight failsafe, instability check or load-cell fault guard. Timeout (target + 15 s), STOP and PULSE unchanged. `GrindEventData::grind_time_ms` carries the motor time
- **UI**: load-cell features greyed with `style_as_unavailable()` (ui_helpers) plus "Needs a load cell" hints, which exist only in time-only mode. The grinding screen is forced to the arc layout: elapsed time, "/ target" or "+N pulses", ring = time progress. Auto actions are off. On the Guition landscape dashboard: profile list only, W|T greyed on Time, right column Last/Pulses at rest and Time (motor/target), Phase, Pulses while grinding
- **Logs/stats**: `GrindSession::flags` bit `GRIND_SESSION_FLAG_NO_LOAD_CELL` (was `reserved[0]`, same layout), weights 0, no measurement time series; statistics count `time_only_grinds` (was snapshot `reserved0`) instead of weight buckets, kg and accuracy. BLE info/session dump and the export tool (`load_cell` column, NULL weights) show n/a
- **Boot check**: load cell set to installed but the HX711 reports NOT_CONNECTED or NO_DATA → once per boot a popup offers time-only mode (SWITCH restarts, KEEP stays)
- **Testing**: the Guition (K6 station) has its HX711 on SCK 17 and DOUT 18 (header P3 or P4, on the station soldered to P3); with Load Cell set to not installed its real (non-mock) env is a no-load-cell rig

**Color Scheme (RGB565):**
- `COLOR_PRIMARY`: 0xFF0000 (Red) - Primary theme color
- `COLOR_ACCENT`: 0x00AAFF (Blue) - Highlights and accents
- `COLOR_SUCCESS`: 0x00AA00 (Green) - Success states
- `COLOR_WARNING`: 0xCC8800 (Orange) - Warning states
- `COLOR_BACKGROUND`: 0x000000 (Black) - Background at rest
- `THEME_COLOR_BACKGROUND_GRINDING`: 0x023A02 (Dark green) - Screen background from grind start until the UI is back at READY (purge popup, completion, timeout and time-mode pulses included) and during the Motor Test, on every build. It follows the UI state (`UIManager::update_screen_background()`), not the motor, so pulses do not flicker it. `DEBUG_ENABLE_GRINDER_BACKGROUND_INDICATOR=1` adds the old dark-yellow motor-on flash (`THEME_COLOR_GRINDER_ACTIVE`, debug only). Mock builds show the grind time top left (`GrindClock`)
- `COLOR_TEXT_PRIMARY`: 0xFFFFFF (White) - Primary text

**Font Usage Hierarchy:**
- `lv_font_montserrat_24`: Standard text and button labels
- `lv_font_montserrat_32`: Button symbols (OK, CLOSE, PLUS, MINUS)
- `lv_font_montserrat_36`: Screen titles
- `lv_font_montserrat_56`: Large weight displays

## Development Notes

* When modifying this codebase, follow the existing architectural patterns, maintain the clean separation between layers, and ensure any timing-critical code respects the established update intervals.
* use macos compatible commands. macos uses python3
* after making a test build let me know the build number
* Always read entire files. Otherwise, you don’t know what you don’t know, and will end up making mistakes, duplicating code that already exists, or misunderstanding the architecture.  
* Commit early and often. When working on large tasks, your task could be broken down into multiple logical milestones. After a certain milestone is completed and confirmed to be ok by the user, you should commit it. If you do not, if something goes wrong in further steps, we would need to end up throwing away all the code, which is expensive and time consuming.  
* Your internal knowledgebase of libraries might not be up to date. When working with any external library, unless you are 100% sure that the library has a super stable interface, you will look up the latest syntax and usage via either Perplexity (first preference) or web search (less preferred, only use if Perplexity is not available)  
* Do not say things like: “x library isn’t working so I will skip it”. Generally, it isn’t working because you are using the incorrect syntax or patterns. This applies doubly when the user has explicitly asked you to use a specific library, if the user wanted to use another library they wouldn’t have asked you to use a specific one in the first place.  
* Always run linting after making major changes. Otherwise, you won’t know if you’ve corrupted a file or made syntax errors, or are using the wrong methods, or using methods in the wrong way.   
* Please organise code into separate files wherever appropriate, and follow general coding best practices about variable naming, modularity, function complexity, file sizes, commenting, etc.  
* Code is read more often than it is written, make sure your code is always optimised for readability  
* Unless explicitly asked otherwise, the user never wants you to do a “dummy” implementation of any given task. Never do an implementation where you tell the user: “This is how it *would* look like”. Just implement the thing.  
* Whenever you are starting a new task, it is of utmost importance that you have clarity about the task. You should ask the user follow up questions if you do not, rather than making incorrect assumptions.  
* Do not carry out large refactors unless explicitly instructed to do so.  
* When starting on a new task, you should first understand the current architecture, identify the files you will need to modify, and come up with a Plan. In the Plan, you will think through architectural aspects related to the changes you will be making, consider edge cases, and identify the best approach for the given task. Get your Plan approved by the user before writing a single line of code.   
* If you are running into repeated issues with a given task, figure out the root cause instead of throwing random things at the wall and seeing what sticks, or throwing in the towel by saying “I’ll just use another library / do a dummy implementation”.   
* You are an incredibly talented and experienced polyglot with decades of experience in diverse areas such as software architecture, system design, development, UI & UX, copywriting, and more.  
* When doing UI & UX work, make sure your designs are both aesthetically pleasing, easy to use, and follow UI / UX best practices. You pay attention to interaction patterns, micro-interactions, and are proactive about creating smooth, engaging user interfaces that delight users.   
* When you receive a task that is very large in scope or too vague, you will first try to break it down into smaller subtasks. If that feels difficult or still leaves you with too many open questions, push back to the user and ask them to consider breaking down the task for you, or guide them through that process. This is important because the larger the task, the more likely it is that things go wrong, wasting time and energy for everyone involved.
- Touch polling now uses the IDF I2C master driver with ACK checking disabled so idle NACKs don't spam logs. Toggle `DEBUG_SUPPRESS_TOUCH_I2C_ERRORS` to 0 if you need the raw driver output for troubleshooting.
- Use the src/config/constants.h aggregation file to include constants / settings - dont refer to config files directly.
- Two boards: Waveshare ESP32-S3 Touch AMOLED 1.64 (default) and the experimental Guition JC8048W550 test bench (`guition-jc8048w550[-mock]` envs, `-DHW_BOARD_GUITION_JC8048W550`). Board values live in `src/config/boards/`, the Guition display/touch backends in `display_manager_rgb.cpp` + `rgb_panel_driver.cpp` / `touch_driver_gt911.cpp`. Keep board `#if`s inside the hardware layer and config. Guition envs use `custom_sdkconfig` and must build with `PLATFORMIO_CORE_DIR=~/.platformio-guition` (PlatformIO 6.1.x on Python 3.12); never build them in the default `~/.platformio`. See docs/DEVELOPMENT.md.
- Motor test jig: `bench/stm32g431-motor-test/` is a standalone PlatformIO project (WeAct STM32G431 + DRI0042, Arduino STM32 core, `platformio/ststm32`), not part of the grinder firmware and not built by `tools/grinder.py`. Build, flash (USB DFU) and test it from its own directory; see its README and docs/superpowers/plans/2026-12-03-stm32g431-motor-test.md. Its default ramp values mirror `HW_MOTOR_SOFT_START_*`.
- Load cell test: `bench/stm32g431-loadcell-test/` is a second standalone PlatformIO project for the same STM32G431 board (HX711 DT B11, SCK B10, 3V3): tare, calibration, check weights and noise against `GRIND_SCALE_SETTLING_TOLERANCE_G`. It compiles `rom_bootloader`, `system_clock`, `watchdog` and uses `board_pins.h` and `flash.py` from the motor test jig, so changes there affect both. See its README.
- Guition internal RAM: allocations of 32 B or less stay in internal RAM, so LVGL objects with many local styles fill it (the settings page once cost 14.5 KB and crashed a Bluetooth toggle). Build new Guition pages with shared constant styles, `lv_label_set_text_static` for fixed texts and few event registrations (see `SettingsScreen`), and check the `[HEAP]` lines on the bench.
- UI sizes: write layout sizes for the 280x456 design. Elements spanning the full width use `UI_WIDTH(n)` / `UI_WIDTH_HALF(n)` (`src/ui/ui_metrics.h`): identities on the Waveshare, stretched with the screen on the Guition (native 480x800 / 800x480, `HW_DISPLAY_NATIVE_LAYOUT`). `UI_PX(n)` / `UI_FONT(n)` are optional markers for design sizes (no effect on either board). Never wrap `LV_PCT()` or `LV_SIZE_CONTENT`. `HW_DISPLAY_SLOW_FULL_REDRAW` (Guition) switches to one-step tab changes and avoids restyling unchanged objects, because a full-screen frame takes ~150 ms there.
- When new features have been added and tested always update the docs as well
- when making a commit, only focus on the end result not the process we went through to get to the end result
