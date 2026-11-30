# Guition JC8048W550 as second board: design

Ticket: #1 Support Guition JC8048W550 (ESP32-S3 5" 800x480) as second board
Branch: `feature/jc8048w550-board-support` (worktree `.worktrees/jc8048w550`)
Date: 2026-11-30

## Intent

Run this firmware on the Guition JC8048W550 (5" 800x480 touch panel, ESP32-S3)
as a second hardware target, next to the existing Waveshare ESP32-S3 Touch AMOLED
1.64. The first goal is a **test bench**: a bigger screen for UI and touch work with
the simulated scale. The Waveshare builds must keep building and behaving exactly as
today.

## Decisions taken by the user (2026-11-30)

| Question | Answer |
|---|---|
| What the board does first | **Test bench first**: mock-scale build for UI/touch work, plus a real-hardware build whose pin map is provisional and documented. No wiring yet. |
| UI on 800x480 | **Centered portrait view**: today's 280x456 UI, unchanged, centered on the landscape panel with black side bars. Native 800x480 layout is a later ticket. |
| First flash | **Flash, no backup**: erase and flash directly. XTouch firmware is not backed up. |

Consequence for the ticket's acceptance criteria: "LVGL UI fills the 800x480 screen"
becomes "the UI is shown as a centered 280x456 view on the 800x480 panel".

## Goals

- New PlatformIO envs `guition-jc8048w550` and `guition-jc8048w550-mock`, both build clean.
- On the device (mock env): boots, the UI shows centered with correct colours, touch works
  on every screen, brightness and screen dimming work, a simulated grind runs.
- All board differences live in the hardware layer and in board config headers reached
  through `src/config/constants.h`.
- Pin map for HX711 and motor documented as provisional, with the known conflicts.

## Non-goals

- Native 800x480 landscape layout (follow-up ticket).
- Wiring the real grinder, SD card, audio amp.
- Pinning the library versions in `platformio.ini` (already unpinned today for Waveshare too:
  the versions sit in comments). Flagged, not changed.

## Anti-goals (failure even if it "works")

- Any behaviour change on the Waveshare builds.
- Edits to UI screens, UI controllers, `ProfileController`, ready screen or profile edit UI
  (ticket #2 is editing those in parallel).
- Board `#if`s scattered through controllers or UI code.

## Board facts (from vendor-community sources, three agree)

Sources: Arduino_GFX discussion #532, umeiko/KlipperScreen-esp `bsp_jc8048w550.c`,
agillis/esphome-modular-lvgl-buttons `guition-esp32-jc8048w550.yaml`,
MaxGramser/homeassistant_espscreen `docs/JC8048W550.md`, Arduino forum thread
"ESP32S3 JC8048W550 pinout question". Verified on the device by esptool: ESP32-S3 rev v0.2,
16 MB quad flash, 8 MB octal PSRAM, CH340 USB-serial on `/dev/ttyUSB0`. The XTouch boot log
read over serial confirms a 16 MHz pixel clock and 16 MB flash; it does not name the touch chip.

| Function | GPIO |
|---|---|
| RGB DE / VSYNC / HSYNC / PCLK | 40 / 41 / 39 / 42 |
| R0..R4 | 45, 48, 47, 21, 14 |
| G0..G5 | 5, 6, 7, 15, 16, 4 |
| B0..B4 | 8, 3, 46, 9, 1 |
| Timing | 16 MHz pclk, falling edge (`pclk_active_neg = 1`), H: front 8 / pulse 4 / back 8, V: front 8 / pulse 4 / back 8, sync polarity 0 |
| Backlight | GPIO2, PWM (LEDC), active high |
| Touch GT911 (I2C0) | SDA 19, SCL 20, RST 38, address 0x5D (or 0x14), INT not confirmed (maybe 18), polled |
| UART0 (CH340, header P5) | TX 43, RX 44 |
| Header P4 | GND, 3V3, GPIO17, GPIO18 (both also wired to the on-board I2S amp) |
| SD slot (no header) | CS 10, MISO 11, SCK 12, MOSI 13 |
| Taken internally | GPIO35-37 (octal PSRAM), GPIO0 (BOOT, also I2S BCLK) |

## Approaches considered

**UI on 800x480** (user picked A)
- A. Centered 280x456 view: LVGL runs at the same logical resolution as today; the display
  backend offsets every flush by (260, 12) and subtracts the offset from touch points.
  Zero UI file changes. Black side bars.
- B. Native 800x480 re-layout: every screen rewritten, collides with ticket #2.
- C. Portrait mount 480x800 with ~1.7x scaling: software rotation costs CPU and PSRAM
  bandwidth; every hardcoded size and font must be rescaled.

**Display driver** (my call: A)
- A. Arduino_GFX `Arduino_ESP32RGBPanel` + `Arduino_RGB_Display` (already a dependency;
  1.6.x supports the RGB panel on arduino-esp32 3.x through `esp_lcd` and exposes a bounce
  buffer parameter). Single framebuffer in PSRAM, LVGL partial rendering copies into it.
- B. Raw `esp_lcd` with double framebuffer and LVGL direct mode: tear-free but more code
  and more PSRAM traffic; a community port reports judder with full-frame modes.

**Touch driver** (my call: A)
- A. Own small GT911 driver on the IDF `i2c_master` API, same pattern as today's FT3168
  `TouchDriver`. No new library.
- B. Third-party GT911 library: another unpinned dependency, different I2C stack (Wire).

**Board selection** (my call: compile-time flag)
- Build flag `-DHW_BOARD_GUITION_JC8048W550` in the Guition envs. No flag = Waveshare.

## Design

### Build configuration (`platformio.ini`)
- Waveshare env sections: untouched. `default_envs` unchanged.
- New `[env:guition-jc8048w550]`, standalone, same platform URL, board
  `esp32-s3-devkitc-1`, 240 MHz, 16 MB flash QIO 80 MHz, `memory_type = qio_opi`,
  same `partitions.csv`, same extra scripts.
- `lib_deps` reuses `${env:waveshare-esp32s3-touch-amoled-164.lib_deps}` so both boards
  always build against the same LVGL / Arduino_GFX / flashz versions.
- `build_flags`: same as Waveshare except `-DARDUINO_USB_CDC_ON_BOOT=0` (Serial goes to
  UART0, i.e. the CH340) and `-DHW_BOARD_GUITION_JC8048W550`.
- Upload: esptool over the CH340, 921600 baud, auto-reset through DTR/RTS. Port is not
  hardcoded (macOS names it `/dev/cu.wchusbserial*`); pass `--upload-port` or let
  PlatformIO detect it. Monitor 115200 with the exception decoder.
- `[env:guition-jc8048w550-mock]` extends it and adds `-DMOCK_BUILD
  -DDEBUG_ENABLE_LOADCELL_MOCK=1 -DDEBUG_ENABLE_GRINDER_BACKGROUND_INDICATOR=1`
  (same flags as the Waveshare mock env). The mock build touches no HX711 or motor GPIO
  (`Grinder::init` and `WeightSensor` skip hardware in mock mode).
- Both Guition envs set `'-DBLE_DEVICE_NAME="GrindByWeight-5in"'` (see "Bench and grinder
  side by side").

### Config (`src/config/`)
- `hardware.h`: the Waveshare pin and display blocks stay where they are, unchanged, inside
  `#if !defined(HW_BOARD_GUITION_JC8048W550)`; the `#else` branch includes
  `boards/guition_jc8048w550.h`. Board-independent constants (load cell sample rate,
  calibration minimum, grinder settling time, serial baud) stay outside the guard. This keeps
  the diff to a few guard lines and avoids merge conflicts with other branches.
- New `boards/guition_jc8048w550.h`: RGB pins and timing, backlight pin and PWM settings,
  GT911 pins and addresses, viewport size and offsets, provisional HX711/motor pins,
  `HW_DISPLAY_MINIMAL_BRIGHTNESS_PERCENT`.
- `bluetooth.h`: `BLE_DEVICE_NAME` wrapped in `#ifndef` so a build flag can override it.
  Waveshare value unchanged.
- Everything stays reachable through `constants.h` → `hardware.h`; nothing includes a
  board header directly.

### Display (`src/hardware/`)
- `display_manager.h`: public API unchanged (`init`, `update`, `set_brightness`,
  `get_width`, `get_height`, `is_initialized`, `get_touch_driver`). Private members that
  differ per board sit under the board flag.
- `display_manager.cpp` (Waveshare): body unchanged, wrapped in
  `#if !defined(HW_BOARD_GUITION_JC8048W550)`.
- New `display_manager_rgb.cpp` (Guition), wrapped in `#if defined(HW_BOARD_GUITION_JC8048W550)`:
  - Creates the RGB panel and `Arduino_RGB_Display` (auto flush on), clears the whole
    800x480 framebuffer to black once.
  - LVGL display created at the viewport size 280x456, partial render mode, 40-row draw
    buffer in PSRAM (same size as today). `get_width/get_height` return 280x456 so any
    caller sees the same logical screen as on Waveshare.
  - Flush copies the area into the framebuffer at (x + 260, y + 12).
  - Touch read: subtract the offset; a touch outside the viewport reads as released.
  - Backlight: `ledcAttach(GPIO2, freq, 10 bit)` with a return-value check, brightness
    0..1 mapped through a gamma curve to duty. Start values 1 kHz / gamma 2.0, tuned on
    the device so the dim and minimum levels are still visible.
  - Every allocation and driver call checked; on failure it logs and leaves
    `initialized = false`, same as the Waveshare path.
- PSRAM bounce buffer size is a config constant, `0` (off) at first.

### Touch (`src/hardware/`)
- `touch_driver.h`: `TouchData` and the public API unchanged; one extra private member for
  the detected I2C address.
- `touch_driver.cpp` (FT3168): body unchanged, wrapped in the Waveshare guard.
- New `touch_driver_gt911.cpp`, wrapped in the Guition guard:
  - I2C0 master bus on SDA 19 / SCL 20, internal pull-ups, same 5 ms transaction timeout.
  - Reset pulse on GPIO38, then probe 0x5D and 0x14 and keep the one that answers. INT is
    left untouched (input) because its wiring is not confirmed.
  - `update()`: read status register 0x814E; if the "buffer ready" bit is set and the
    point count is non-zero, read the first point at 0x8150 (x/y little-endian), then
    write 0 to 0x814E. Panel pixel coordinates, no swap or mirror.
  - Errors: init failure marks the driver disabled and logs once; poll errors read as
    "not pressed", like today.
- Polled from the existing UI task at its current interval; no new task, no interval change.

### Pin map for the real build (provisional, not wired)
- HX711 SCK = GPIO17 (output), DOUT = GPIO18 (input with pull-down), on header P4, powered
  from P4 3V3 (HX711 boards run at 3.3 V).
- Motor output = GPIO10 (SD card CS), only reachable through a micro-SD breakout adapter.
- Why this order: GPIO18 is the **Waveshare motor relay pin**. If a Guition image ever lands
  on the grinder by mistake, GPIO18 is only an input with a pull-down there, so the relay
  stays off; GPIO10 on the Waveshare is the display clock, not a motor. On the bare Guition
  board GPIO18 may be the GT911 INT output, and an input cannot fight it. So the real build is
  safe to flash on the unwired bench board, even though the HX711 driver holds SCK high after
  a failed start (only the amp input sees it).
- Still to confirm before any wiring: whether GPIO18 is the GT911 INT line (if so the HX711
  DOUT needs another pin); GPIO17/18 also reach the audio amp inputs (harmless with no
  speaker); GPIO10 rules out SD card use. The motor output is 3.3 V logic and needs a
  relay/SSR that triggers at 3.3 V (as on Waveshare).

### Bench and grinder side by side
- Both firmwares would advertise as `GrindByWeight` for two minutes after boot, and the BLE
  tools connect to the first device with that exact name. The Guition builds therefore
  advertise as `GrindByWeight-5in`; the tools reach the bench only with
  `--device GrindByWeight-5in`.
- `grinder.py upload` without a path picks the newest `firmware.bin` from any env. With both
  boards built, pass the firmware path explicitly. Documented; `grinder.py` stays unchanged
  (the pin map above keeps a wrong upload from starting the motor, and BLE OTA can put the
  right image back).
- The bench is flashed over the CH340 with `pio run -e guition-jc8048w550-mock -t upload`.

### Scope of the docs
- Treated as an experimental, local second target: a short README section and the details in
  `docs/DEVELOPMENT.md`. The release workflow and web flasher keep publishing Waveshare only.

### Files touched
| File | Change |
|---|---|
| `platformio.ini` | two new env sections appended |
| `src/config/hardware.h` | guard lines around the Waveshare blocks, `#else` includes the Guition header |
| `src/config/bluetooth.h` | `#ifndef` guard around `BLE_DEVICE_NAME` |
| `src/config/boards/guition_jc8048w550.h` | new |
| `src/hardware/display_manager.h` | board-specific private members under the flag |
| `src/hardware/display_manager.cpp` | Waveshare guard lines only |
| `src/hardware/display_manager_rgb.cpp` | new |
| `src/hardware/touch_driver.h` | unchanged (GT911 helpers are file-local) |
| `src/hardware/touch_driver.cpp` | Waveshare guard lines only |
| `src/hardware/touch_driver_gt911.cpp` | new |
| `README.md`, `docs/DEVELOPMENT.md`, `CLAUDE.md` | supported boards, envs, flashing over USB-serial, pin map |

No UI, controller, system, task or #2 files change.

## Risks

1. **Picture jitter on flash writes.** The panel streams from PSRAM; flash writes (grind
   logs, settings) share the memory bus and can shift or flicker the image during a grind.
   Check on the device with a mock grind. Fallback: enable the bounce buffer and, if the
   prebuilt Arduino libraries lack it, set `CONFIG_LCD_RGB_RESTART_IN_VSYNC` through
   pioarduino's `custom_sdkconfig` (slower first build).
2. **Colour order.** One source reports red/blue swapped on some boards; the byte order of
   LVGL's RGB565 output vs the framebuffer may also need swapping. Fixed in the board
   header or flush, verified on the device.
3. **GPIO19/20 are the S3's native USB pins.** Used here for touch I2C (works on the
   community ports). If the I2C bus fails, release the USB pads before creating the bus.
4. **Backlight curve.** The LED driver reportedly shows almost nothing below ~80 % duty at
   5 kHz; frequency and curve are tuned on the device.
5. **Build numbers.** The worktree has its own `.build_number`, so its builds count from 1.

## Verification

1. Before any edit: build `waveshare-esp32s3-touch-amoled-164` in the worktree and record
   flash/RAM section sizes as a baseline. If `main` moves before this merges, rebase and
   take the baseline again on the new base.
2. After the changes: build all three Waveshare envs and both Guition envs. Waveshare
   section sizes must match the baseline (apart from the build-info strings); `git diff`
   on Waveshare driver files shows guard lines only.
3. First flash (mock env): `pio run -e guition-jc8048w550-mock -t erase` then `-t upload`
   over the CH340. Serial log over the same port.
4. User checks on the device: centered UI, correct colours, touch on every screen
   (ready, menu, edit, calibration, confirm), brightness slider and screen dimming, a
   simulated grind with no visible jitter.
5. Report the build number; update docs; commit after the user's OK.

## Left to the builder

Exact gamma curve and PWM frequency, exact bounce-buffer size if needed, log wording,
GT911 register-read chunking.

## Outcome on the device (2026-11-30, build #50)

The display path changed during device testing; the final state supersedes the
"Display" design above (Arduino_GFX is no longer used on this board):
- `RgbPanelDriver` (raw `esp_lcd`): two PSRAM framebuffers, 10-line internal-RAM
  bounce buffer, frame-paced buffer switch (one bounce frame-end event with bounce buffer, 2 VSYNCs without,
  because the DMA-relink switch may resend the old buffer).
- LVGL partial render, 40-row draw buffer in internal RAM, even-width rounder (LVGL's
  legacy `LV_COLOR_16_SWAP` pass ignores row padding), byte swap on copy.
- `heap_caps_malloc_extmem_enable(32)` at display init: LVGL objects in PSRAM, so
  FreeRTOS/newlib internal allocations no longer fail (the end-of-grind `fopen()` abort).
- Framework built with `custom_sdkconfig` (octal PSRAM, `LCD_RGB_ISR_IRAM_SAFE`,
  GDMA IRAM, XIP from PSRAM, 64 KB data cache) in a separate PlatformIO core,
  enforced by `guition_core_dir_guard.py`; selective Arduino libraries and removed
  cloud components keep the hybrid compile working.
- Pixel clock 22 MHz (~53.7 Hz): 16 MHz flickered, 24 MHz underran.
- Backlight 200 Hz linear; GT911 at 0x5D.
- Orientation (added on request): Menu → Display → Landscape / Portrait / Landscape 180° /
  Portrait 180°, applied live in `RgbPanelDriver` (placement, 90° turn, touch inverse),
  saved as `display/orientation`; capability flag `HW_DISPLAY_SUPPORTS_ORIENTATION`.
  Filling the whole panel in portrait is follow-up ticket #3 (native-resolution UI).

What did not work, kept for the next person: single framebuffer with DMA from PSRAM
(tearing/bobbing), double buffer without bounce buffer (tearing from PSRAM DMA),
panel ISR on core 0 (picture jumped; core 0 also serves the BT controller), full-width
rounder plus PSRAM draw buffer (bandwidth underruns).

User checks passed on build #50: centering and colours, touch, brightness, grinds
without tearing, lines, shift, lag or crash; flicker gone/acceptable.
Waveshare release env: ELF sections byte-identical to the pre-change baseline.
