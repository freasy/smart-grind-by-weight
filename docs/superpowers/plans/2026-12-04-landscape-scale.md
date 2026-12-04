# Landscape Scale + Calibrate Page Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** On the Guition in landscape, one 800×480 Scale page (layout A): live weight, Tare and load-cell health on the left, the calibration steps in place on the right.

**Architecture:** The calibration flow moves out of `CalibrationUIController` / `CalibrationScreen` into a widget-free `CalibrationFlow` owned by `UIManager`; the portrait calibration screen and a new landscape `ScaleScreen` + `ScaleUIController` (`UIState::SCALE`) both drive it. Built like #20 part 1 (`ProfilesScreen` / `ProfilesUIController`, `landscape_page.*`).

**Tech Stack:** ESP32-S3, Arduino core 3.3.2 / IDF 5.5.1, LVGL 9.6, PlatformIO.

**Spec:** `docs/superpowers/specs/2026-12-04-landscape-scale-design.md` (approved 2026-12-04). Mockup: option A in `.superpowers/brainstorm/4173598-1796394758/content/scale-calibrate-layouts.html` (main checkout).

## Global Constraints

- Landscape Guition only for the page (`HW_DISPLAY_NATIVE_LAYOUT` + `UIManager::is_dashboard_active()`); the Waveshare and portrait keep today's Scale page, calibration screen and boot calibration in look and behaviour.
- One copy of the calibration logic (steps, baseline, `HW_LOADCELL_CAL_MIN_ADC_VALUE` detection, noise timings 3 s / 5 s / 15 s, noise-diagnostic reset, `execute_tare` / `execute_calibration` / `set_calibrated`).
- Real-pixel sizes with `UI_PX`; `landscape_page` helpers and generic styles; text ≥ 15 px (no new font sizes); touch ≥ 44 px, − / + ≥ 76 px; no scrolling; top bar's right ~80 px free.
- Internal RAM: shared constant styles, `lv_label_set_text_static` for fixed texts, one event callback on the page root, `[HEAP]` on open/close; < 3 KB internal per open; page and timers freed on every exit.
- Waveshare binary: no change beyond the moved calibration logic (delta reported).
- Implementers never commit or flash; the controller commits each reviewed task to `feature/landscape-scale` (user away: "dont ask me, just start to implement it"); nothing merged or pushed without the user and fullstack's review.

## Review Focus

1. A tare/calibrate completion arriving after Cancel or after the page closed (OTA, BLE export) must not restart or advance a calibration: Task 1 run counter + Task 5 bench.
2. Leaving the page mid-calibration by any path counts as Cancel; the next open starts at rest (or at step 1 via Calibrate): Task 4 + Task 5.
3. Portrait calibration must behave exactly as before (texts, buttons, Cancel visibility, jog, return to `settings_home_state()`): Task 1 review + Task 5 (rotate to portrait on the bench if time allows).
4. Boot with an uncalibrated scale in landscape opens SCALE with step 1 running, and Finish/Cancel lead to READY; portrait boot unchanged: Task 2 + Task 4 + Task 5 (mock: clear the calibrated flag).
5. Live values must not rewrite unchanged labels (10 Hz weight/ADC, 1 Hz std dev) and RAM stays under target with BLE on: Task 3/4 + Task 5 `[HEAP]`.

---

### Task 1: CalibrationFlow (portrait behaviour unchanged)

**Files:**
- Create: `src/ui/controllers/calibration_flow.{h,cpp}`
- Modify: `src/ui/controllers/calibration_controller.{h,cpp}`, `src/ui/screens/calibration_screen.{h,cpp}` (step no longer stored in the view), `src/ui/controllers/jog_adjust_controller.cpp` (CALIBRATION branch through the flow), `src/ui/ui_manager.{h,cpp}` (owns the flow; CALIBRATION entry seeds the known weight from `get_saved_calibration_weight()` through the flow)

**Interfaces:**
- Produces: `enum class CalibrationStep { EMPTY, WEIGHT, NOISE_CHECK, COMPLETE };` (replaces the screen's `CAL_STEP_*`), `enum class NoiseStatus { CHECKING, STABLE_COUNTDOWN, OK, TOO_NOISY_WAITING, TOO_NOISY_FORCED };`
- Produces: `class CalibrationFlow { explicit CalibrationFlow(UIManager*); void start(float known_weight_g); void cancel(); void confirm(); void adjust_weight(int signed_steps); void update(); bool running() const; CalibrationStep step() const; float known_weight() const; int32_t live_reading() const; float display_weight() const; bool action_enabled() const; NoiseStatus noise_status() const; unsigned stable_seconds_left() const; float noise_std_dev() const; uint32_t revision() const; }` — `confirm()` = the current step's action (tare & next / calibrate / next / finish); `adjust_weight` steps by `USER_FINE_WEIGHT_ADJUSTMENT_G` clamped by `clamp_weight`; `revision()` increments on every visible change so views redraw only when it moved; a run counter makes late `execute_tare` / `execute_calibration` completions of a cancelled or restarted run no-ops; `update()` also resets the sustained-noise diagnostic while `running()`.
- `CalibrationUIController` / `CalibrationScreen` render from the flow with today's exact texts ("Status: …", "Std Dev: %.4fg", button visibility per step) and keep returning to `settings_home_state()`.

- [ ] **Step 1:** Move the logic; the portrait screen keeps its widgets and texts.
- [ ] **Step 2: Verify** Waveshare `python3 tools/grinder.py build` (main cc24c71 baseline: report RAM/flash and delta); Guition real + mock (`PLATFORMIO_CORE_DIR=$HOME/.platformio-guition $HOME/.platformio-guition-pio/bin/pio run -e guition-jc8048w550[-mock]`, retry once on "WCharacter.h: No such file").
- [ ] **Step 3:** Commit: "Share the calibration flow between calibration screens".

### Task 2: SCALE state and routing (page still off)

**Files:**
- Modify: `src/system/state_machine.{h,cpp}` (`SCALE` after `PROFILES`, name "SCALE"), `src/ui/ui_manager.{h,cpp}`, `src/ui/controllers/{settings,screen_timeout,grinding}_controller.cpp`

**Interfaces:**
- Produces: `UIState::SCALE`; marked `case UIState::SCALE:` hook in `switch_to_state` / the landscape page update (delete the page being left first, as for SETTINGS/PROFILES); `enum class ScaleEntrance { AT_REST, CALIBRATE, BOOT };` and `void UIManager::open_scale_page(ScaleEntrance)` (stores the entrance, switches to SCALE); `static constexpr bool kLandscapeScalePage = false;` — false keeps the settings bar's Scale → menu page and Calibrate → CALIBRATION, and the boot redirect off.
- Boot redirect (active when the switch is true): after `UIManager::init`, if the state is CALIBRATION and the dashboard is active → `open_scale_page(ScaleEntrance::BOOT)`. `check_missing_load_cell` treats SCALE like CALIBRATION.
- Screensaver: SCALE allowed only when `!calibration_flow().running()`. Grind button hidden and auto actions off on SCALE, like SETTINGS/PROFILES.

- [ ] **Step 1:** State, hooks, switch, boot redirect, screensaver/auto/grind-button rules.
- [ ] **Step 2: Verify** the three builds; with the switch false the device behaves as today.
- [ ] **Step 3:** Commit: "Add a scale state for the landscape layout".

### Task 3: ScaleScreen view

**Files:**
- Create: `src/ui/screens/scale_screen.{h,cpp}`, `src/ui/screens/scale_screen_styles.{h,cpp}` (under `HW_DISPLAY_NATIVE_LAYOUT`)

**Interfaces:**
- Consumes: `landscape_page::*` (create_root, helpers, generic styles, `kUnavailable`), `CalibrationStep`, `NoiseStatus`.
- Produces: `enum class ScaleControl { NONE, BACK, TARE, START, CANCEL, ACTION, MINUS, PLUS };` `class ScaleScreen { void create(lv_event_cb_t on_event, void* user_data); void destroy(); bool is_created() const; ScaleControl control_of(lv_obj_t* target) const; void set_weight(float g); void set_health(bool calibrated, float std_dev_g, bool noise_ok, int32_t raw_adc, float factor); void set_tare_enabled(bool enabled); void show_rest(); void show_step(CalibrationStep step, bool action_enabled); void set_known_weight(float g); void set_reading(int32_t raw); void set_noise(NoiseStatus status, unsigned seconds_left, float std_dev_g); void set_done_weight(float g); }` — every setter skips unchanged values.
- Layout per spec/mockup A: left ~330 px (LIVE WEIGHT, weight in Montserrat 56, TARE ≥ 64 px, four health rows), right: rest (heading "Calibrate the scale", two-line text, large Start) or running (step bar Empty / Known weight / Settle / Done with ticks, instruction, step controls: − / + with known weight + small "Reading …" in step 2, noise status + std dev in step 3, measured weight in step 4; Cancel ghost + action primary: "Tare & next", "Calibrate", "Next", "Finish"; Cancel hidden in step 4).

- [ ] **Step 1:** Build the view with shared constant styles, static texts, one root callback (LV_EVENT_ALL, children bubble).
- [ ] **Step 2: Verify** Guition builds (Waveshare unchanged); nothing scrollable; optional temporary link test reporting the flash cost.
- [ ] **Step 3:** Commit: "Add the landscape Scale page layout".

### Task 4: ScaleUIController (page goes live)

**Files:**
- Create: `src/ui/controllers/scale_controller.{h,cpp}`; Modify: `src/ui/ui_manager.{h,cpp}` (own it when the dashboard is active, fill the SCALE hook, `update()`, remove `kLandscapeScalePage`), `src/ui/controllers/settings_controller.cpp` (Scale → `open_scale_page(AT_REST)`, Calibrate → `open_scale_page(CALIBRATE)`)

**Interfaces:**
- Consumes: `CalibrationFlow` (Task 1), `UIState::SCALE`, `ScaleEntrance`, `open_scale_page` (Task 2), `ScaleScreen` (Task 3), `JogAdjustController::start(dir, JogStepFn, context)`, `UIOperations::execute_tare`.
- Produces: `class ScaleUIController { explicit ScaleUIController(UIManager*); void on_state_changed(UIState new_state); void update(); }`

- [ ] **Step 1:** Enter SCALE: `create`, `[HEAP] scale page opened`; AT_REST → tare once (as today's Scale page) and show rest; CALIBRATE / BOOT → `flow.start(saved weight)` and show step 1. Leave: stop the jog, `flow.cancel()` if running, `destroy`, `[HEAP] scale page closed`.
- [ ] **Step 2:** `update()`: weight + raw ADC at 10 Hz, std dev + noise OK (`noise_level_diagnostic()`) and calibrated/factor at 1 Hz on the left; the right panel redraws when `flow.revision()` changed. TARE enabled only when `!flow.running()`.
- [ ] **Step 3:** Events: TARE → tare; START → `flow.start(...)`; ACTION → `flow.confirm()` (Finish → rest, or READY for the BOOT entrance); CANCEL → `flow.cancel()` → rest (READY for BOOT); − / + SHORT_CLICKED → `flow.adjust_weight(±1)`, LONG_PRESSED → jog with a static `JogStepFn` calling `adjust_weight`, RELEASED/PRESS_LOST → stop; BACK → `settings_home_state()`; state switches deferred via `lv_async_call` like the other landscape controllers.
- [ ] **Step 4:** Remove `kLandscapeScalePage`; settings bar Scale/Calibrate and the boot redirect go to SCALE.
- [ ] **Step 5: Verify** the three builds; Waveshare RAM/flash vs main.
- [ ] **Step 6:** Commit: "Weigh and calibrate on one landscape page on the Guition".

### Task 5: Docs, final review, bench

- [ ] **Step 1:** Docs: `CLAUDE.md` (UIManager line, screensaver states, calibration note), `docs/DEVELOPMENT.md` (Guition section: Scale page + CalibrationFlow), `docs/DOC.md` (user guide). Commit: "Document the landscape Scale page".
- [ ] **Step 2:** Whole-branch review (opus); fix wave if needed; submit to the chief of staff for fullstack's review before any merge.
- [ ] **Step 3: Bench with the user** (Guition mock, BLE on, via the chief of staff): `[HEAP]`; live values; Tare on open and by button, disabled while calibrating; Scale at rest / Calibrate at step 1; all four steps incl. noise texts and timings; Cancel in steps 1–3; Back, screensaver at rest only, leaving mid-calibration; boot with the calibrated flag cleared opens SCALE at step 1 and Finish leads to the dashboard; portrait calibration unchanged.
