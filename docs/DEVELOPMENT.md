# Development Guide

This guide is for developers who want to build the Smart Grind-by-Weight firmware from source, contribute to the project, or modify the code for their own use.

**End users:** If you just want to use the device, download pre-built firmware from [Releases](https://github.com/jaapp/smart-grind-by-weight/releases) instead.

---

## 🛠️ Development Setup

### Prerequisites

- **Python 3.8+** with pip
- **Git** for version control
- **USB cable** for initial firmware flashing
- **Hardware** (ESP32-S3 board, HX711, load cell) for testing

### Initial Setup

1. **Clone the repository:**
   ```bash
   git clone https://github.com/jaapp/smart-grind-by-weight.git
   cd smart-grind-by-weight
   ```

2. **Install development dependencies:**
   ```bash
   python3 tools/grinder.py install
   ```

This automatically creates a virtual environment and installs all required dependencies including PlatformIO.

---

## 🔧 Build Targets

The project has three build targets for the Waveshare board, plus two experimental targets for the Guition JC8048W550 test bench (see [below](#-experimental-guition-jc8048w550-test-bench)):

### Production Target: `waveshare-esp32s3-touch-amoled-164`
- **Use case:** Real hardware with load cell and grinder connected
- **Hardware:** Full ESP32-S3 + HX711 + load cell + grinder motor relay
- **Features:** All functionality enabled
- **Optimizations:** `-Ofast` optimization level for performance

### Debug Target: `waveshare-esp32s3-touch-amoled-164-debug`
- **Use case:** Development and debugging with real hardware
- **Hardware:** Full ESP32-S3 + HX711 + load cell + grinder motor relay
- **Features:**
  - All functionality enabled
  - Debug symbols included
  - 2-second UI serial delay for easier debugging
  - Serial monitor filters to suppress harmless touch driver errors

### Mock/Development Target: `waveshare-esp32s3-touch-amoled-164-mock`
- **Use cases:**
  - Development without connected load cell or grinder
  - Testing with device installed in grinder without wasting beans or taxing the motor
- **Hardware:** Can run on just the ESP32-S3 Waveshare board (without HX711 or grinder) OR with full hardware installed
- **Features:**
  - Simulated load cell readings
  - Mock grinder motor (no relay activation)
  - The grind time (from motor start) shows top left during a grind; it marks a mock build
  - Optional debug flag `DEBUG_ENABLE_GRINDER_BACKGROUND_INDICATOR=1`: the background turns dark yellow while the motor runs (off by default)
  - Debug features enabled

**Mock mode benefits:**
- Develop UI changes without affecting the actual grinder
- Bring your waveshare board with you for coding and testing on the road :)
- Work on new features without hardware setup or bean waste
- Capture USB serial messages for debugging

### Stress-Testing the Grind → UI Events

State events (phase changes, completion, timeout, stop) and progress samples reach the UI task through separate queues, and a lost state event makes the UI resync to the grind's current phase. Two build flags exercise this path (both off by default; never ship them):

| Flag | Effect | Expected log |
|---|---|---|
| `DEBUG_UI_STALL_MS=300` | Every UI task cycle waits 300 ms, like a very slow redraw | `UI behind: N oldest progress samples dropped`; no state event lost, the completion screen shows |
| `DEBUG_SIMULATE_BROWNOUT_BOOT=1` | Every boot acts as if the last reset was a brownout (Guition): the backlight stays at 100 % whatever the brightness settings say | `[DISPLAY] Last reset was a brownout: backlight held at 100% for this session` |
| `DEBUG_CLEAR_CALIBRATION_ON_BOOT=1` | Clears the stored "calibrated" flag (`load_cell/calibrated`) once at boot, before the boot decision, so the uncalibrated boot path can be tested (landscape: the Scale page opens at step 1); never in a normal build | `[DEBUG] DEBUG_CLEAR_CALIBRATION_ON_BOOT: calibrated flag cleared` |
| `DEBUG_UI_DROP_STATE_EVENT_EVERY=3` | Every 3rd state event is treated as not queued | `could not be queued` followed by one `Resync to phase ...` per loss; the screens still follow the grind |

Example (Guition mock): `PLATFORMIO_BUILD_FLAGS="-DDEBUG_UI_STALL_MS=300" pio run -e guition-jc8048w550-mock -t upload`

### Screensaver

After `USER_SCREENSAVER_TIMEOUT_MS` (2 min, `src/config/user.h`) without touch or weight change on the ready screen, a menu or the value editor, `ScreenTimeoutController` shows the `Screensaver` (`src/ui/screens/screensaver.*`): falling coffee grounds on LVGL's top layer, created on show and deleted on hide (`[HEAP]` log lines around both). Rules when changing it:
- **The waking touch must never reach a widget.** Every `Screensaver::hide()` calls `lv_indev_wait_release()` on the pointer input: the controller sees a touch through the touch driver's timestamp, which can be one UI cycle before LVGL reads the press, so the overlay is not always there to take it.
- **Idle only:** not during the grind flow, calibration, Tune Pulses, the Motor Test, an update, a dialog, a blocking overlay or the profile name keyboard (largest page; Waveshare internal RAM).
- **Cheap frames:** 10 fps and small moving objects only, so each frame redraws a few small areas (a full frame takes ~150 ms on the Guition).

Test builds can shorten the wait: `PLATFORMIO_BUILD_FLAGS="-DUSER_SCREENSAVER_TIMEOUT_MS=10000"`.

---

## 🧪 Experimental: Guition JC8048W550 Test Bench

The firmware also runs on the **Guition JC8048W550** (ESP32-S3 N16R8, 5" 800x480 RGB panel, GT911 capacitive touch). It is meant as a bigger-screen **test bench** for UI and touch work with the simulated load cell. It is not wired to a grinder, and the release workflow and web flasher still publish Waveshare firmware only.

### Build Targets

| Env | Use |
|---|---|
| `guition-jc8048w550-mock` | Test bench: simulated load cell and motor (grind time shown top left). **Use this one.** |
| `guition-jc8048w550` | Real-hardware build with the pin map below: on the K6 station the DRI0042 motor driver and the HX711 are wired to it. Also safe to flash on the bare board. |

Board selection is compile-time: the Guition envs set `-DHW_BOARD_GUITION_JC8048W550`, which makes `src/config/hardware.h` pull in `src/config/boards/guition_jc8048w550.h` and compiles `display_manager_rgb.cpp` + `rgb_panel_driver.cpp` / `touch_driver_gt911.cpp` instead of the Waveshare drivers. The Waveshare envs are unchanged.

### What You See

The UI renders at the panel's **native resolution**: 800x480 when the panel lies (landscape) and 480x800 when it stands (portrait). Text, buttons and spacing keep the 280x456 Waveshare design size; elements that span the full width (rows, buttons, lists, sliders) stretch with the screen width (`UI_WIDTH()` in `src/ui/ui_metrics.h`, `HW_DISPLAY_NATIVE_LAYOUT`). The rest of the panel is free for future content. On the Waveshare these macros are compile-time identities, so its layout and code are unchanged.

**Landscape dashboard:** in landscape the ready and grinding screens are replaced by one three-column screen (`DashboardScreen` + `DashboardUIController`, created at boot only when the display is landscape; portrait and the Waveshare keep their screens):
- *Left:* selected profile, target and grinder setting (a long press on either opens the Profiles page, `UIManager::open_profiles_page(true)`, whose back button then reads "Home"; the EDIT screen is only used in portrait), Weight | Time switch, and the grind/pulse buttons of `GrindingUIController` at the bottom (`set_buttons_center_x()` moves them there; they return to the centre for full-screen popups such as the purge confirmation).
- *Middle:* Profiles | Graph tabs. Tapping a profile selects it. The graph is the grind chart of `GrindingScreen`, embedded once at boot (`embed_chart()`); it opens when a grind starts and the list returns when the grind is acknowledged.
- *Right:* live data and a Settings button (opens the landscape settings page, below). At rest: scale weight, mode, last result (weight and its difference to the target, or the time). While grinding: weight, flow, grind time (from motor start; a time grind shows at most its target), phase, pulses.
- Grind events reach `GrindingUIController` first, then the dashboard (`DashboardUIController::dispatch_event`). On this panel a chart redraw costs far more than a grind sample: the chart adds one point per 5+ samples (at most ~10 chart updates/s, ~120 points per grind), re-applying an unchanged weight/time mode does not redraw it, and the data rows update at 10 Hz. Measured during a grind: ~30 UI cycles/s at ~28 ms average (longest ~0.3 s), no dropped grind events. Redrawing the chart per sample made the UI fall behind and drop grind events.
- Time-only mode (no load cell, #8): `show_scale_data_` follows `HardwareManager::has_load_cell()`. The middle column is the profile list only (no tab switch, no graph), the Weight | Time switch is greyed on Time and `select_mode()` ignores changes, and the right column shows "Last" (+ "Pulses") at rest and "Time" (motor time / target, from `GrindEventData::grind_time_ms`), "Phase" and "Pulses" while grinding. With a load cell the dashboard is unchanged.

**Landscape settings page:** while the dashboard is active, `UIManager::settings_home_state()` is `UIState::SETTINGS` (MENU everywhere else), and everything that used to return to the menu list returns there: the end of the portrait calibration screen, Tune Pulses and the Motor Test (the motor test only when the UI is still where it started), the root Back of a menu page and the cancel of a restart dialog.
- `SettingsScreen` (view) + `SettingsUIController` build the page when SETTINGS is entered and delete it when it is left. A state switch from the page's own buttons runs one LVGL cycle later, so the page is never deleted inside its own event.
- Four columns (Grind + Automation, Purge, Display, Bluetooth) and a bottom bar. The bar's menu pages open with `MenuScreen::open_page(MenuPage)` and their root Back leads to SETTINGS; Profiles opens the landscape Profiles page, Scale and Calibrate the landscape Scale page (below); Tune Pulses and Motor Test use the menu's entry points. Profile editing keeps the menu flow (EDIT returns to the profile page).
- Preference writes go through `SettingsActions`, shared with `MenuUIController` (which keeps its own widgets), including the Fresh-for steps and the purge amount slider conversion. Values are read on every open (`SettingsActions::read()`); the Bluetooth status line is redrawn only when its text changes. Restart dialogs (load cell, orientation) leave the page; a cancel rebuilds it from the stored preferences.
- SETTINGS counts as an idle screen for the screensaver and is treated like MENU for auto actions. Time-only mode greys what the menu greys, with one "Needs a load cell" hint in the top bar.
- Internal RAM: on the Guition every allocation of 32 B or less stays in internal RAM (`HW_MALLOC_INTERNAL_BELOW_BYTES`), and LVGL's per-object local styles, style lists, label texts and event descriptors are exactly that. The page therefore takes its look from shared constant styles (`settings_screen_styles.*`), sets fixed label texts with `lv_label_set_text_static` and handles every control in one event callback on its root: opening it costs ~3.2 KB of internal RAM (measured). With per-object styles it cost 14.5 KB, which left under 1 KB with Bluetooth on and made a Bluetooth toggle crash.

**Landscape Profiles page:** the settings page's Profiles button opens `UIState::PROFILES` (`ProfilesScreen` + `ProfilesUIController`, same pattern as the settings page; `UIState::PROFILES` exists only while the dashboard is active). The list of profiles sits on the left, the profile being edited on the right (name with Rename, Weight, Time and Grinder with − / +, Delete); the name keyboard covers the page while it is open. Portrait and the Waveshare keep `ProfileEditorPages`.
- A row tap only selects the profile to edit; the dashboard's active profile does not change. The page opens on the active profile, and on the edited one after a cancelled Delete.
- − / + step on `LV_EVENT_SHORT_CLICKED` (`fine_increment`, `clamp_profile_target`), a hold drives `JogAdjustController` through a `JogStepFn` callback. The value changes at once (`set_profile_weight/time(..., persist=false)`) and is written to NVS by a one-shot timer `USER_PROFILE_AUTOSAVE_DELAY_MS` (1 s) after the last change, or at once on a row switch, Rename, Add, Delete and when PROFILES is left (jog stopped first).
- Three value rows fit because the shared stepper gets a lower look here (`kLowStepper*`, 78 px instead of 112); the Scale page keeps the tall one. The grinder row is not a grind mode: the controller steps a local `Value` (weight, time, grinder), and a hold moves the grinder by one click per jog tick (about 16 per second after 2 s).
- Add copies the edited profile (`ProfileController::add_profile(source_index)`) and opens the keyboard; the hidden ready-screen tabs are rebuilt once when the page is left, if profiles were added, renamed or deleted.
- Shared with the portrait editor: `ProfileEditorItem` / `make_profile_editor_item`, the key maps and key handling in `name_keyboard` (landscape variant: OK in the keyboard's top bar). Generic page helpers and styles: `landscape_page.*` (also used by the settings page and the dashboard). Its flex styles (`LANDSCAPE_FLEX`) set the track place to CENTER, so a label sits in the vertical middle of a taller button or row; with START a non-wrapping row keeps its content at the top of the box, even with cross place CENTER.
- Memory: one event callback on the page root (the keyboard is a child and bubbles to it), shared constant styles (`profiles_screen_styles.*`), static texts; `[HEAP]` lines when the page and the keyboard open and close. UIManager deletes the page being left before it builds the next one. The screensaver may show on the page but not over the keyboard (`UIManager::profiles_keyboard_open()`).

**Number pad** (`NumberPad`, `src/ui/screens/number_pad.*`; plan: docs/superpowers/plans/2026-12-15-number-entry.md): a tap on a number between − and + opens it over the Profiles page (weight, time, grinder) or the Scale page (known weight).
- The page's controller owns the pad. While `is_open()`, it passes every event to `handle_event()`; on `Result::OK`, `value()` is within the limits. The pad lies on the page's root and gets its input through the page's one event registration; close it before the root is deleted.
- What can be typed is decided in `NumberEntry` (`src/ui/number_entry.*`, no LVGL). PC test: `test/number_entry/number_entry_test.cpp` (build command in its header).
- The pad's OK covers "+ Add", its Cancel the back button and its keys the numbers: after the pad or the name keyboard opens or closes, `landscape_page::drop_double_tap()` makes `forward_input()` drop a tap that begins within 400 ms in the same place (40 px). Other taps count, so a quick first digit arrives.
- A value that can be tapped gets `landscape_page::kTapValue` (thin frame); the touch area is the whole space between − and + (`landscape_page::stepper_value_area()`).

**Grinder setting per profile** (plan: docs/superpowers/plans/2026-12-15-grinder-setting-per-profile.md): clicks from zero, 1 to `USER_GRINDER_SETTING_MAX`, 0 = not set. Stored on every board, shown and edited only in landscape.
- Dashboard: one label under the target (`DashboardScreen::show_grinder_setting`).
- Popup: `GrindingUIController::ask_for_grinder_setting()` runs before every start (button and Start on Cup) and shows the confirm dialog when `ProfileController::is_grinder_change_needed()`: the selected profile's id **and** setting differ from the last grind's. That pair is the NVS key `grinder_last` (id in the high byte, setting in the low byte), written at a grind start and only when it changed. GRIND leaves the dialog before it starts the grind, because `ConfirmUIController` otherwise returns to READY afterwards.
- Start on Cup must only react to a cup put on while the main screen shows. Whenever the UI comes back to READY from another state (`UIManager::switch_to_state()`: STOP, OK, the end screen's 60 s timer, Return on Removal, every page and dialog, CANCEL in this popup), it therefore waits for the whole trigger window (6 s). The weight change of a cup that is already there has left the window by then. This holds on every board.
- Stored as the last byte of each profile entry. The size check in `profile_store::load_list()` must keep accepting the 20-byte entries from before (`kMinEntrySize`), or an update replaces the user's profiles with the factory list. PC test: `test/profile_store/profile_store_test.cpp` (build command in its header); run it after every change to the profile storage.

**Landscape Scale page:** the settings page's Scale and Calibrate buttons open `UIState::SCALE` (`ScaleScreen` + `ScaleUIController`, same pattern; `ScaleEntrance` AT_REST / CALIBRATE / BOOT via `UIManager::open_scale_page`). Left: live weight, TARE and the load-cell health (calibrated, noise std dev + `noise_level_diagnostic()`, raw ADC, factor); right: the calibration (Start at rest; while running a step bar Empty → Known weight → Settle → Done with the step's controls, Cancel and action). Portrait and the Waveshare keep the menu's Scale page and `CalibrationScreen`.
- `CalibrationFlow` (`src/ui/controllers/calibration_flow.*`, owned by `UIManager`) holds the calibration logic for both screens: step, baseline, weight detection (`HW_LOADCELL_CAL_MIN_ADC_VALUE`), noise check (3 s / 5 s / 15 s), noise-diagnostic reset, tare/calibrate/`set_calibrated`. A run counter drops a tare or calibrate completion that belongs to a cancelled or restarted run. When Calibrate stored a new factor and the run is cancelled (Cancel, leaving the page, a restart) before step 3's Next, the flow restores the previous factor and stored known weight (`WeightSensor::restore_calibration`, log `Calibration restored`), also when the calibrate operation itself runs after the cancel; `revision()` tells the views when to redraw; `UIManager::on_calibration_flow_changed()` redraws right after a completion. Leaving CALIBRATION or SCALE while a calibration runs cancels it.
- Entrances: Scale opens the page at rest and tares once (as the menu's Scale page); Calibrate starts the flow with the last used weight (`get_saved_calibration_weight()`); an uncalibrated scale at boot in landscape opens the page with step 1 running (redirect at the end of `UIManager::init`), its back button then reads "Home", and Finish, Cancel or Back lead to READY.
- Live values: weight and raw ADC at 10 Hz, std dev, noise, calibrated flag and factor at 1 Hz; `WeightSensor::get_display_weight()` is read at most once per cycle (it advances its filter; the only extra reads are one at the step 3 → 4 change and one right after a tare). TARE is disabled and the screensaver is off while a calibration runs; − / + act only in the Known weight step (hold = jog).
- Memory: `landscape_page` helpers shared with the Profiles page (back button, stepper, text/event helpers), page styles in `scale_screen_styles.*`, static texts, one root event callback, `[HEAP]` lines on open/close.

**Orientation:** Menu → Display → Orientation sets how the panel is mounted: *Landscape*, *Portrait* (panel standing, picture turned 90°), *Landscape 180°* or *Portrait 180°*. A 180° flip applies immediately (drawing and touch are turned in `RgbPanelDriver`). Switching between portrait and landscape changes the UI size, which is fixed at boot: the grinder asks to restart and saves the choice first. The setting lives in the `display` preferences namespace (`orientation`, 0-3) and is read before the LVGL display is created. The option only exists on boards that set `HW_DISPLAY_SUPPORTS_ORIENTATION`; the Waveshare build does not compile it.

**Rendering limits (measured):** a full-screen redraw takes about 150 ms of LVGL drawing plus ~45 ms to turn the picture for portrait, so menu scrolling reaches ~3-5 redraws per second; profile tabs therefore change in one step per swipe instead of following the finger. Drawing on core 0 (flicker: PSRAM contention with the bounce-buffer ISR on core 1) and LVGL parallel draw threads (no gain, internal RAM down to 7.7 KB) were tried and rejected. Large fonts are costly too: a 96 px font made the first grind after boot show line artifacts (first-time glyph decoding into PSRAM).

### Building (separate PlatformIO core)

The Guition envs use a display-tuned framework build (`custom_sdkconfig` in `platformio.ini`): the RGB panel interrupt and its DMA run from IRAM and code executes from PSRAM, so flash writes no longer stall the panel. pioarduino compiles those settings **into the PlatformIO core's shared framework libraries**, which would break or slow every other env. The Guition envs therefore build in their **own PlatformIO core**; `tools/build-scripts/guition_core_dir_guard.py` aborts a Guition build in the default `~/.platformio`.

One-time setup (ESP-IDF's Python tools do not support Python 3.14, and pioarduino 55.03.32 needs PlatformIO 6.1.x):

```bash
uv venv --python python3.12 ~/.platformio-guition-pio
VIRTUAL_ENV=~/.platformio-guition-pio uv pip install "platformio<6.2"
```

Build, flash and monitor (the first build downloads its own toolchain and ESP-IDF and compiles the framework, ~3-4 GB):

Set `PLATFORMIO_CORE_DIR` per command, not with `export`: a Waveshare build (or `tools/grinder.py build`) in a shell that still has it set would run in the Guition core and force a framework reinstall there.

```bash
alias pio-guition='PLATFORMIO_CORE_DIR=~/.platformio-guition ~/.platformio-guition-pio/bin/pio'

# First flash only: wipe the factory firmware (erases everything on the board)
pio-guition run -e guition-jc8048w550-mock -t erase --upload-port /dev/ttyUSB0

# Build and upload over the on-board CH340 (Linux: /dev/ttyUSB0, macOS: /dev/cu.wchusbserial*)
pio-guition run -e guition-jc8048w550-mock -t upload --upload-port /dev/ttyUSB0

# Serial monitor (logs go to the CH340, ARDUINO_USB_CDC_ON_BOOT=0)
pio-guition device monitor -e guition-jc8048w550-mock --port /dev/ttyUSB0
```

The hybrid build writes `sdkconfig.defaults`, `sdkconfig.<env>`, `CMakeLists.txt` and `.dummy/` into the project root (git-ignored). When `custom_sdkconfig` changes, the guard deletes the stale `sdkconfig.<env>`, because ESP-IDF would otherwise keep the old values.

**Note:** opening the serial port can reset the board (the CH340 auto-reset circuit pulses EN), so the screen goes black and the firmware reboots. That is expected, not a display fault.

### Display Pipeline

- Two 800x480 RGB565 framebuffers in PSRAM (`rgb_panel_driver.cpp`). LVGL renders the native-resolution UI in partial mode into a 22.4 KB draw buffer in **internal RAM** (`HW_DISPLAY_DRAW_BUFFER_BYTES`: 23 rows in portrait, 14 in landscape); each flush is copied (byte-swapped: `LV_COLOR_16_SWAP`) into the hidden back buffer, turned for portrait, and the last flush of a frame switches the panel to it. Redraw areas are rounded to even widths so LVGL never pads rows.
- Copy-back: after a switch the previous frame's changes are copied into the new back buffer, so both buffers match outside the next frame's changes. The areas come from LVGL's invalidate event (the rounder); only events outside rendering count (LVGL also sends a probe area while it renders). Areas the next frame redraws anyway are skipped, which saves a full-frame PSRAM copy on scrolls and screen changes. Duplicate and contained areas are dropped, and once the list would copy as much as the bounding box, the bounding box is copied once instead: extra PSRAM copies starve the panel's scan-out and show up as lines or a picture shifted by a few rows.
- A 10-line internal-RAM **bounce buffer** feeds the panel: the CPU copies from the PSRAM framebuffer in the LCD interrupt (core 1). Streaming straight from PSRAM by DMA tore under load.
- From display init on, `malloc()` requests larger than 32 bytes prefer PSRAM (`HW_MALLOC_INTERNAL_BELOW_BYTES`), so LVGL objects do not fill internal RAM; task stacks, the NimBLE host and DMA buffers keep allocating internal RAM explicitly (the BLE controller's plain allocations now land in PSRAM too).
- Pixel clock 22 MHz (~53.7 Hz): 16 MHz (~39 Hz) flickered visibly, 24 MHz underran the bounce copies on full redraws (lines and a shifted picture at grind start).

### Bluetooth Next to the Grinder

The Guition builds advertise as **`GrindByWeight-5in`**, so the BLE tools never pick the bench by accident:

```bash
python3 tools/grinder.py info --device GrindByWeight-5in
```

`grinder.py upload` without a file uploads the newest `firmware.bin` from **any** env. When you have built both boards, always pass the file explicitly (`python3 tools/grinder.py upload .pio/build/waveshare-esp32s3-touch-amoled-164/firmware.bin`).

### Board Pin Map

| Function | GPIO |
|---|---|
| RGB DE / VSYNC / HSYNC / PCLK | 40 / 41 / 39 / 42 |
| R0..R4 | 45, 48, 47, 21, 14 |
| G0..G5 | 5, 6, 7, 15, 16, 4 |
| B0..B4 | 8, 3, 46, 9, 1 |
| Panel timing | 22 MHz pixel clock (~53.7 Hz), falling edge, porches 8/4/8 (H and V) |
| Backlight | GPIO2, LEDC PWM 200 Hz, linear; after a brownout reset held at 100 % (steady, no PWM) for that session |
| GT911 touch (I2C0) | SDA 19, SCL 20, RST 38, address 0x5D (0x14 also probed) |
| UART0 / CH340 (header P5) | TX 43, RX 44 |
| Header P3 (printed UART1 / USB) | GPIO17, GPIO18, GPIO19, GPIO20; no 3V3 or GND. 19 and 20 are the touch I2C bus: connect nothing else there |
| Header P4 | GND, 3V3, GPIO17, GPIO18 (the same two pins as on P3) |
| SD card slot | CS 10, MOSI/CMD 11, SCK 12, MISO/DAT0 13 |

**Backlight and weak 5 V supplies:** below 100 % the backlight driver is switched at 200 Hz, and every switch-on draws a current spike. On a weak 5 V supply (the DRI0042's 5VO, an LM2575 rated 500 mA) those spikes brown the chip out; a saved dimmed brightness then reset it again at every boot. `DisplayManager::init()` reads `esp_reset_reason()`: after `ESP_RST_BROWNOUT` the backlight stays fully on (steady high, no switching) for that session, also for the 5-min dim, the screensaver and slider previews; the saved values still change and apply again at the next normal start. The real fix is a 5 V supply of at least 1 A for the Guition.

### Load Cell / Motor Pins

| Signal | GPIO | Where |
|---|---|---|
| HX711 SCK | 17 | Header P3 or P4; on the K6 station soldered to P3 |
| HX711 DOUT | 18 | Header P3 or P4; on the K6 station soldered to P3 (input with pull-down) |
| Motor PWM (DFRobot DRI0042) | 12 | SD slot CLK (microSD contact 5); wires soldered to the socket contacts, or a micro-SD breakout adapter |
| Motor IN1 | 11 | SD slot CMD (contact 3) |
| Motor IN2 | 13 | SD slot DAT0 (contact 7) |

On the K6 station both are wired and confirmed (2026-12-03): the HX711 (SCK 17, DOUT 18, 3.3 V supply, GND) answers, and the three motor lines were checked by pulse count per line with the wiring check below. Only GPIO17 and GPIO18 are free on a header, so the motor signals come from the SD slot (GPIO19/20 on header P3 are the touch I2C bus). Pulls measured at boot (internal pulls off): **GPIO10, 11, 13 and 18 have external pull-ups, GPIO12 and 17 none.** The motor PWM is therefore on GPIO12: the DRI0042 pulls its PWM input low, so the motor cannot run while the board boots, resets or is flashed; IN1/IN2 sit high/high (driver idle) until the firmware sets them low (brake). Before wiring anything:
- The vendor's IO table labels the SD lines IO11 `TF(MISO)` and IO13 `TF(MOSI)`. Measured on the board it is the other way round (GPIO11 = CMD/MOSI, GPIO13 = DAT0/MISO), which is also what the ESP32-S3 names in the same table say (SPID, SPIQ).
- GPIO18 is not the GT911 INT line. The vendor's IO table lists IO18 as I2S LRCLK, IO17 as I2S DIN and IO0 as I2S BCLK (inputs of the on-board audio amp) and gives the touch controller no INT pin. The external pull-up on GPIO18 does not disturb the HX711's push-pull DOUT. Touching the screen does not disturb the HX711 either (bench, build 48: 11.0 to 11.5 readings per second, steady while the screen is touched).
- GPIO17/18 also reach the on-board audio amp inputs (harmless without a speaker); using GPIO10 rules out the SD card.
- Power the HX711 with 3.3 V, not 5 V. P4 has a 3V3 and a GND pin, P3 has neither. The motor signals are 3.3 V logic; the DRI0042 accepts 3.3 V (high ≥ 2.0 V). Wire IN2 even though it stays low (forward only), so reverse stays possible later.
- The DRI0042's MOSFET body diodes carry the motor's turn-off current, so no extra flyback diode is needed (inferred; DFRobot does not say).
- GPIO18 is the **motor relay pin on the Waveshare**. It is only an input in the Guition build, so a Guition image uploaded to the grinder by mistake cannot switch the motor on.

### Motor Drive (Soft Start)

The motor pin is an LEDC PWM output on every board (`Grinder`, `src/hardware/grinder.cpp`). Every start (grind, correction pulse, time-mode PULSE, Motor Test, Tune Pulses) ramps the duty from `HW_MOTOR_SOFT_START_DUTY_PERCENT` to 100 % over `HW_MOTOR_SOFT_START_MS` (a periodic `esp_timer` raises the duty one count per step; PWM at `HW_MOTOR_PWM_FREQ_HZ`), then the output stays high. With an H-bridge (`HW_MOTOR_IN1_PIN`/`IN2_PIN`) a start sets IN1 high and IN2 low. A pulse ends on a one-shot `esp_timer`. The stored Tune Pulses latency resets when `HW_MOTOR_DRIVE_ID` changes (a braking or coasting stop changes the motor's response); `HW_MOTOR_LATENCY_TO_COAST_RATIO` is the board's coast ratio.

There are two stops. An **automatic safety stop** (`Grinder::stop()`: timeout, "no flow", negative weight, errors, the Motor Test's time limit) sets IN1 and IN2 low (brake) and the duty to 0 at once. A **normal stop** (`Grinder::coast_stop()`: the end of the predictive phase, of a time grind, of the prime run, the end of every pulse, and the STOP button) lets the motor coast when `HW_MOTOR_STOP_COAST_MS` is set: the duty goes to 0 with IN1 kept high (the DRI0042 switches its outputs off at 0 % duty), and the brake follows after that time, unless the motor was started or braked in between. The brake stops the gear motor abruptly; coasting lets it run out (more than 1 s unloaded, much shorter with beans). With `HW_MOTOR_STOP_COAST_MS` 0 a normal stop is the brake.

| Setting (`src/config/hardware.h`, board header may override) | Waveshare | Guition (K6 station) |
|---|---|---|
| `HW_MOTOR_SOFT_START_MS` | 0 (plain on/off for relays and SSRs) | 300 |
| `HW_MOTOR_SOFT_START_DUTY_PERCENT` | 40 | 40 |
| `HW_MOTOR_PWM_FREQ_HZ` | 10000 | 10000 (DRI0042: maximum not published, 200 ns minimum pulse) |
| `HW_MOTOR_IN1_PIN` / `HW_MOTOR_IN2_PIN` | -1 / -1 (no H-bridge) | 11 / 13 |
| `HW_MOTOR_STOP_COAST_MS` | 0 (the relay switches off; needs an H-bridge) | 2000 (coast, then brake; set on the real motor) |
| `HW_MOTOR_DRIVE_ID` | 0 (on/off switch) | 2 (H-bridge, soft start, coasting stop; 1 was the braking stop) |
| `HW_MOTOR_LATENCY_TO_COAST_RATIO` | 1.0 | 1.0 (tune on the real motor) |
| `HW_MOTOR_SOFT_START_PULSES` | 1 | 1 (0 = pulses start at full duty, to try once the motor is there) |

Why 40 %: the supply mainly delivers current while the output is on, roughly duty² × stall current at standstill (PG42-775: ~14 A stalled, so ~2.2 A at 40 %, ~5 A at 60 %, below the 6.5 A of the LRS-150-24). The ramp must end before `HW_GRINDER_SETTLING_TIME_MS` (checked at compile time). Ramp time and start duty still need tuning on the real motor, with the current measured.

**Wiring check before the driver is connected:** build the real Guition env with `PLATFORMIO_BUILD_FLAGS="-DDEBUG_MOTOR_PIN_IDENTIFY=1"` (H-bridge boards only: a relay board's motor pin would run the motor, so the build refuses the flag there). In that build the motor is never driven; the three motor pins send slow pulses (1.5 s high, 1.5 s low), one pin at a time while the others stay low: PWM (GPIO12) 1 pulse, IN1 (GPIO11) 2 pulses, IN2 (GPIO13) 3 pulses, then 4 s pause. Count the pulses with a multimeter or an LED on each SD-slot contact or wire end to find and confirm the three lines; the serial log names the pin that is pulsing (`[PIN-ID] GPIO 12 (PWM): 1 pulse(s)`). With one pin high at a time the DRI0042 cannot run the motor. Flash the normal build afterwards.

**Scope check without a motor:** build the real env with the motor on header P4, `PLATFORMIO_BUILD_FLAGS="-DHW_MOTOR_RELAY_PIN=17" pio run -e guition-jc8048w550 -t upload`, switch the grinder to time-only mode (so the HX711 driver leaves GPIO17 alone) and probe GPIO17 during a time grind, STOP, PULSE and the Motor Test (IN1/IN2 stay on the SD slot). The boot log line `[MOTOR] GPIO 17, PWM 10000 Hz: soft start 40% -> 100% in 299 ms` confirms the settings. The mock envs never drive the motor pins. The same probe covers the Waveshare's plain on/off drive: add `-DHW_MOTOR_SOFT_START_MS=0 -DHW_MOTOR_IN1_PIN=-1 -DHW_MOTOR_IN2_PIN=-1 -DHW_MOTOR_DRIVE_ID=0 -DHW_MOTOR_STOP_COAST_MS=0` and the output must stay high (no PWM edges) for the whole run and drop at once on STOP.

For the coasting stop, probe IN1 (GPIO11, SD slot) next to the PWM: at the end of a time grind and of a PULSE the PWM goes low while IN1 stays high for `HW_MOTOR_STOP_COAST_MS`, then IN1 goes low; STOP during a grind does the same: PWM low at once, IN1 low after the coast time. The boot log shows `stop: coast 2000 ms, then brake`.

### Known Limits

- **Internal RAM.** About 23 KB of internal heap stays free at runtime. LVGL fills internal RAM first unless allocations are steered to PSRAM, and FreeRTOS objects (task stacks, the mutex `fopen()` creates) need internal RAM: without the PSRAM rule, the end of a grind crashed in `fopen()`.
- **Refresh rate vs. bandwidth.** The pixel clock sits between flicker (too low) and bounce-buffer underruns (too high); change `HW_RGB_PCLK_HZ` only with a grind test.
- **UI timing.** The bounce copies share core 1 with the UI: the UI loop runs at the panel's frame rate (~18 ms at 22 MHz) and slower during heavy redraws.
- **Separate toolchain.** Guition builds need `PLATFORMIO_CORE_DIR` set (see above); the Waveshare envs keep using the normal `~/.platformio`.
- **Library versions are not pinned** in `platformio.ini` (the version numbers sit in comments). At the time of writing the Guition build was tested with Arduino_GFX 1.7.0 (unused on this board) and LVGL 9.6.0.

---

## 🔩 Motor Test Jig (STM32G431)

`bench/stm32g431-motor-test/` is a separate PlatformIO project for a WeAct STM32G431 core board: it drives the K6 station motor through the DFRobot DRI0042 with the grinder firmware's sequence (soft start; brake or coast at the stop), and lets you change start duty, ramp time, PWM frequency, direction and the kind of stop from a USB serial console. Use it to find the ramp values a motor and power supply need before they go onto the Guition. The grinder firmware does not use it, and it builds in the normal `~/.platformio`.

```bash
cd bench/stm32g431-motor-test
pio run -t upload        # USB DFU; first flash: hold BOOT0, tap NRST, release BOOT0
pio device monitor       # console: run, stop, pulse <ms>, start <%>, ramp <ms>, ...
pio test -e native       # host tests
```

Wiring (PWM → B7, IN1 → B9, IN2 → B5, COM → GND), the command list and the safety behaviour are in [its README](../bench/stm32g431-motor-test/README.md).

---

## ⚖️ Load Cell Test (STM32G431)

`bench/stm32g431-loadcell-test/` is a separate PlatformIO project for the same STM32G431 board, with an HX711 and the station's load cell. From a USB serial console it tares, calibrates, compares known weights and measures the noise against the grinder's settling limit (0.010 g), to find out whether a load cell is good enough before it goes into the station. It uses board support files of the motor test jig; either firmware can be flashed over the other without pressing a button.

```bash
cd bench/stm32g431-loadcell-test
pio run -t upload
pio device monitor       # console: status, tare, cal <g>, live, check <g>, noise, ...
pio test -e native       # host tests
```

Wiring (HX711 DT → B11, SCK → B10, VCC → 3V3, GND → G), the test sequence and how to read the results are in [its README](../bench/stm32g431-loadcell-test/README.md).

---

## 🚀 Building & Flashing

### Development Platform

This project uses the **pioarduino ESP32 platform** (a community fork) instead of the standard Espressif ESP32 platform. This ensures proper support for the Waveshare ESP32-S3 AMOLED display.

**Platform Details:**
- **Platform**: [pioarduino/platform-espressif32](https://github.com/pioarduino/platform-espressif32) (stable release)
- **Framework**: Arduino ESP32 Core 3.x
- **Target**: ESP32-S3 with AMOLED touch display

The platform dependency is automatically handled by PlatformIO via the `platformio.ini` configuration.

### Build Commands

**Build production firmware:**
```bash
python3 tools/grinder.py build
```

**Build debug firmware:**
```bash
python3 tools/venv/bin/python -m platformio run -e waveshare-esp32s3-touch-amoled-164-debug
```

**Build mock/development firmware:**
```bash
python3 tools/venv/bin/python -m platformio run -e waveshare-esp32s3-touch-amoled-164-mock
```

**Clean build artifacts:**
```bash
python3 tools/grinder.py clean
```

### Initial USB Flashing

For the first-time setup or when BLE isn't working:

```bash
# Build and upload via USB (production)
python3 tools/grinder.py build
python3 tools/venv/bin/python -m platformio run --target upload -e waveshare-esp32s3-touch-amoled-164

# Or for debug target
python3 tools/venv/bin/python -m platformio run --target upload -e waveshare-esp32s3-touch-amoled-164-debug

# Or for mock target
python3 tools/venv/bin/python -m platformio run --target upload -e waveshare-esp32s3-touch-amoled-164-mock
```

### BLE OTA Updates (After Initial Setup)

Once the device is running and connected to Bluetooth:

```bash
# Build and upload wirelessly (production)
python3 tools/grinder.py build-upload

# Upload specific firmware file
python3 tools/grinder.py upload path/to/smart-grind-by-weight-vX.X.X.bin

# Force full firmware update (skip delta patching)
python3 tools/grinder.py build-upload --force-full

# Scan for BLE devices
python3 tools/grinder.py scan

# Get device system info
python3 tools/grinder.py info
```

---

## 📦 Release Process

For maintainers creating releases, see **[RELEASES.md](RELEASES.md)** for detailed release workflow documentation.

---

## 🐛 Debugging

### Serial Monitor

```bash
# Monitor serial output via PlatformIO
python3 tools/venv/bin/python -m platformio device monitor
```

### BLE Debug Monitoring

```bash
# Live debug monitoring via BLE
python3 tools/grinder.py debug
```

**⚠️ BLE Monitoring Limitations:**
- **Boot messages are missed** - BLE connection establishes after device boot
- **Kernel panics not captured** - System-level crashes bypass BLE and go directly to serial
- **Framework messages missing** - Low-level Arduino/ESP-IDF messages don't route through BLE
- **Best for application debug** - Primarily receives debug messages from the smart-grind-by-weight firmware itself

For complete debugging (including boot sequence and system messages), use USB serial monitoring.

---

## 📚 Additional Documentation

- **[DOC.md](DOC.md)** - Complete build instructions and parts list
- **[TROUBLESHOOTING.md](TROUBLESHOOTING.md)** - Common issues and solutions
- **[GRINDER_COMPATIBILITY.md](GRINDER_COMPATIBILITY.md)** - Adapting to different grinder models
- **[RELEASES.md](RELEASES.md)** - Release process and versioning