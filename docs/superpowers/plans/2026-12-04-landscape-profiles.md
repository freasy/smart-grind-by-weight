# Landscape Profiles Page Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** On the Guition in landscape, replace the portrait Profiles pages with one 800×480 page (layout A: list left, editor with − / + right) and a full-width name keyboard.

**Architecture:** A landscape-only `ProfilesScreen` (view) + `ProfilesUIController` with their own `UIState::PROFILES`, built like #19's `SettingsScreen` / `SettingsUIController` (one root event callback, shared constant styles, page created on state entry and deleted on exit). Profile logic stays in `ProfileController` and `grind_mode_traits`; the keyboard maps, the profile item struct and the jog repeat are shared with the portrait editor and the EDIT screen.

**Tech Stack:** ESP32-S3, Arduino core 3.3.2 / IDF 5.5.1, LVGL 9.6, PlatformIO.

**Spec:** `docs/superpowers/specs/2026-12-04-landscape-profiles-design.md` (approved 2026-12-04). Mockup: option A + keyboard in `.superpowers/brainstorm/196395-1796362709/content/profiles-layouts.html` (main checkout).

## Global Constraints

- Landscape Guition only (`HW_DISPLAY_NATIVE_LAYOUT` and `UIManager::is_dashboard_active()`); the Waveshare and portrait keep today's `ProfileEditorPages` flow.
- Sizes in real pixels with `UI_PX` markers, as `SettingsScreen`; landscape files under `HW_DISPLAY_NATIVE_LAYOUT`; board `#if`s only in hardware/config; settings via `src/config/constants.h`.
- Text ≥ 15 px (fonts 16/24/28/32/36/48 exist); touch targets ≥ 44 px; − / + ≥ 76 px; no scrolling anywhere; top bar's right ~80 px free for the status icons.
- Internal RAM: shared constant styles, `lv_label_set_text_static` for fixed texts, one event callback on the page root, `[HEAP]` lines on page and keyboard open/close; target < 3 KB internal per page open, < 2 KB more for the keyboard.
- Page and keyboard deleted on every exit from PROFILES; no full-screen restyle per tap.
- Saving: value changes at once, NVS write 1 s after the last change, immediate write on row switch / Rename / Add / Delete / leaving.
- Commit only with the user's OK; bench via the chief of staff; implementers never commit or flash.

## Review Focus

1. A − / + change followed by leaving the page within 1 s (Back, BLE export overlay, OTA) must still be stored: Task 4 flush-on-leave + Task 5 bench step.
2. Holding − / + while something else takes over the screen (export overlay, OTA, confirm dialog) must stop the repeat; no timer may touch deleted labels: Task 1 jog `stop()` + Task 4 + Task 5.
3. Deleting the profile that is active on the dashboard, or the one being edited, must leave the dashboard and the page on a valid profile: Task 4 + Task 5.
4. A rename to an empty or all-space name keeps the keyboard open with a red border; Cancel leaves the name unchanged: Task 4 + Task 5.
5. With Bluetooth on, opening the page and the keyboard must leave internal RAM well above 0 (the #19 crash): Task 5 `[HEAP]` check with BLE on.

---

### Task 1: Shared pieces (portrait behaviour unchanged)

**Files:**
- Create: `src/ui/screens/profile_editor_item.h` (move `ProfileEditorItem` out of `profile_editor_pages.h`), `src/ui/screens/name_keyboard_maps.{h,cpp}` (move the key maps, control maps and accepted characters out of `profile_editor_pages.cpp`)
- Modify: `src/ui/screens/profile_editor_pages.{h,cpp}`, `src/controllers/profile_controller.{h,cpp}`, `src/ui/controllers/jog_adjust_controller.{h,cpp}`, `src/config/` (one new constant)

**Interfaces:**
- Produces: `struct ProfileEditorItem` (unchanged fields) in `profile_editor_item.h`.
- Produces: `namespace name_keyboard { enum class LastRow { SPACE_AND_OK, SPACE_ONLY }; const char* const* map(bool upper_case, LastRow row); const lv_buttonmatrix_ctrl_t* ctrl_map(bool upper_case, LastRow row); extern const char kAcceptedChars[]; constexpr const char* kSpaceKeyLabel = "space"; }` — portrait uses `SPACE_AND_OK` (today's maps byte for byte), landscape `SPACE_ONLY` (OK in the top bar).
- Produces: `int ProfileController::add_profile(int source_index)` (copies that profile's targets); the existing `add_profile()` calls it with the current index.
- Produces: `void ProfileController::set_profile_weight(int index, float weight, bool persist = true)` and the same for `set_profile_time`; `persist = false` changes the value without `save_profiles()`.
- Produces: `void JogAdjustController::start(int direction, std::function<void(int signed_steps)> on_steps = nullptr)`: with `on_steps` set, each timer tick calls `on_steps(direction * multiplier)` instead of the EDIT/CALIBRATION branches; `stop()` pauses the timer and clears `on_steps`.
- Produces: `USER_PROFILE_AUTOSAVE_DELAY_MS 1000` in `src/config/system.h` (next to the jog timings).

- [ ] **Step 1:** Move the struct and the maps; `ProfileEditorPages` uses `name_keyboard::map(..., LastRow::SPACE_AND_OK)`; its `kSpaceKeyLabel` refers to the shared one.
- [ ] **Step 2:** Add the `ProfileController` overload and the `persist` parameter; the `JogAdjustController` callback.
- [ ] **Step 3: Verify** `python3 tools/grinder.py build` → SUCCESS, RAM/flash vs main 9084288 (Waveshare build #40: RAM 67,032 B, flash 2,234,155 B; expect a few bytes); Guition real + mock (`PLATFORMIO_CORE_DIR=$HOME/.platformio-guition $HOME/.platformio-guition-pio/bin/pio run -e guition-jc8048w550[-mock]`, retry once on "WCharacter.h: No such file").
- [ ] **Step 4:** Commit with the user's OK: "Share the profile item, name keyboard maps and jog repeat".

### Task 2: PROFILES state and routing (page still off)

**Files:**
- Modify: `src/system/state_machine.{h,cpp}` (add `PROFILES` after `SETTINGS`, name "PROFILES"), `src/ui/ui_manager.{h,cpp}`, `src/ui/controllers/{settings,screen_timeout,grinding}_controller.cpp`, auto-action code in `ui_manager.cpp`

**Interfaces:**
- Produces: `UIState::PROFILES`; an empty, marked `case UIState::PROFILES:` hook in `UIManager::switch_to_state` (hides the other screens; Task 4 creates the page there); `static constexpr bool kLandscapeProfilesPage = false;` in `ui_manager.h`, read by the settings page's Profiles button: false → today's `open_menu_page(MenuPage::PROFILES)`, true → `switch_to_state(UIState::PROFILES)` (deferred like the other bar buttons).

- [ ] **Step 1:** State, name, hook, switch.
- [ ] **Step 2:** PROFILES is treated like SETTINGS for auto actions (no Start on Cup), the background and `GrindingUIController::on_state_changed` (grind button hidden); `ScreenTimeoutController::screensaver_allowed()` allows PROFILES via a `UIManager::profiles_keyboard_open()` query that returns false until Task 4.
- [ ] **Step 3: Verify** the three builds; Waveshare never enters PROFILES.
- [ ] **Step 4:** Commit with OK: "Add a profiles state for the landscape layout".

### Task 3: ProfilesScreen view

**Files:**
- Create: `src/ui/screens/profiles_screen.{h,cpp}`, `src/ui/screens/profiles_screen_styles.{h,cpp}` (under `HW_DISPLAY_NATIVE_LAYOUT`)

**Interfaces:**
- Consumes: `ProfileEditorItem`, `name_keyboard::*` (Task 1); generic styles from `settings_style` (`kPlain`, `kRoot`, `kTopBar`, `kPageButton`, `kTitle`, `kHint`).
- Produces:
  - `enum class ProfilesControl { NONE, BACK, ADD, ROW, RENAME, WEIGHT_MINUS, WEIGHT_PLUS, TIME_MINUS, TIME_PLUS, DELETE, KEY_CANCEL, KEY_OK, KEYBOARD }`
  - `class ProfilesScreen { void create(lv_event_cb_t on_event, void* user_data, bool time_only); void destroy(); bool is_created() const; ProfilesControl control_of(lv_obj_t* target, int* row_index) const; void show_list(const ProfileEditorItem items[], int count, int editing_index, bool can_add); void set_editing_row(int index); void show_editor(const ProfileEditorItem& item, bool can_delete); void update_targets(int index, float weight, float time_seconds); void open_keyboard(const char* name); void close_keyboard(); bool is_keyboard_open() const; void set_keyboard_upper_case(bool upper_case); void set_name_error(bool error); const char* name_text() const; lv_obj_t* keyboard() const; lv_obj_t* name_textarea() const; }`
  - `on_event` is registered once on the page root (and once on the keyboard root) for CLICKED, SHORT_CLICKED, LONG_PRESSED, RELEASED, PRESS_LOST and VALUE_CHANGED; children bubble to it.

- [ ] **Step 1:** Layout per spec: top bar 52 px ("‹ Settings" with `LV_SYMBOL_LEFT`, "Profiles", "+ Add" red / greyed with "8 of 8" at the limit, left of the free icon corner); list ~290 px, 48 px rows (name + "W g • T s", time only in time-only mode; active profile blue + dot; editing row highlighted with red left edge); editor: name 32 px + "Rename" (`LV_SYMBOL_EDIT`), Weight and Time blocks with − / + (`LV_SYMBOL_MINUS` / `LV_SYMBOL_PLUS`, ≥ 76 px), value 48 px; Delete (`LV_SYMBOL_TRASH`, red outline) or "The last profile cannot be deleted."; time-only: Weight block `style_as_unavailable_shared()` + "Weight needs a load cell.".
- [ ] **Step 2:** Keyboard (created by `open_keyboard`, deleted by `close_keyboard`/`destroy`): top bar "Cancel" / "Name" / red "OK" (`LV_SYMBOL_OK`), 58 px text field (max `USER_PROFILE_NAME_MAX_CHARS`, `name_keyboard::kAcceptedChars`, blue border / red on error), button matrix with `LastRow::SPACE_ONLY`, keys ≈ 58 px high.
- [ ] **Step 3:** `update_targets` / `set_editing_row` change only the labels and the two rows involved.
- [ ] **Step 4: Verify** Guition builds; nothing scrollable; Waveshare unchanged.

### Task 4: ProfilesUIController (page goes live)

**Files:**
- Create: `src/ui/controllers/profiles_controller.{h,cpp}`; Modify: `src/ui/ui_manager.{h,cpp}` (own it when the dashboard is active, fill the PROFILES hook, `update()`, `profiles_keyboard_open()`, remove `kLandscapeProfilesPage`)

**Interfaces:**
- Consumes: everything above; `UIManager::show_confirmation`, `ReadyUIController::rebuild_profiles`, `log_internal_heap`, `clamp_profile_target`, `get_grind_mode_traits(...).fine_increment`, `format_ready_value`.
- Produces: `class ProfilesUIController { explicit ProfilesUIController(UIManager*); void on_state_changed(UIState new_state); void update(); bool keyboard_open() const; }`

- [ ] **Step 1:** Enter PROFILES: `create`, editing index = active profile, `show_list` + `show_editor`, `[HEAP] profiles page opened`; leave: stop jog, flush pending save, rebuild ready tabs if anything changed, `destroy`, `[HEAP] profiles page closed`. The keyboard logs `[HEAP] profiles keyboard opened/closed`.
- [ ] **Step 2:** Row → flush, select (no change of the active profile). − / + SHORT_CLICKED → one `fine_increment` step, clamped, `set_profile_weight/time(..., persist = false)`, `update_targets`, restart the one-shot `USER_PROFILE_AUTOSAVE_DELAY_MS` timer (its callback calls `save_profiles()`); LONG_PRESSED → `jog.start(dir, steps → same path)`; RELEASED / PRESS_LOST → `jog.stop()`. Time-only: Weight controls ignored.
- [ ] **Step 3:** Rename → keyboard (screensaver off while open); OK → `rename_profile` (false → `set_name_error(true)`, stay); Cancel → close. Add → flush, `add_profile(editing index)`, select it, open the keyboard. Delete → flush, confirm dialog → `delete_profile`, select the active profile; cancel returns to PROFILES on the same profile (remember the editing index across the CONFIRM state). Back → flush, `settings_home_state()`. Leaving actions from the page's own events go through `lv_async_call` like `SettingsUIController::run_after_event`.
- [ ] **Step 4:** Remove `kLandscapeProfilesPage` (the settings Profiles button always opens PROFILES when the dashboard is active).
- [ ] **Step 5: Verify** the three builds; record Waveshare RAM/flash vs main.
- [ ] **Step 6:** Commit with OK: "Edit profiles on one landscape page on the Guition".

### Task 5: Docs and bench check

**Files:** `CLAUDE.md` (Profiles bullet: landscape page; screensaver states), `docs/DEVELOPMENT.md` (Guition section: Profiles page), `docs/DOC.md` (user guide: Guition landscape Profiles page)

- [ ] **Step 1:** Update the docs.
- [ ] **Step 2: Bench** (Guition via the chief of staff; mock, BLE on, then real time-only), checked against the serial log:
  - `[HEAP]` page and keyboard open/close with BLE on: internal cost within target, free RAM well above 0;
  - select rows; − / + tap = one step, hold = fast, no extra step at release; value kept after a restart once 1 s has passed; change + Back within 1 s still stored;
  - hold − / + then pull the export overlay / confirm dialog: repeat stops, no crash;
  - rename (normal, empty → red border, Cancel); add below and at the limit (8, "+ Add" greyed); delete (the active profile, the edited one, cancel keeps the profile, last profile not deletable);
  - dashboard shows the changes; screensaver over the list but not over the keyboard, waking touch changes nothing; no scrolling;
  - time-only: Weight greyed + hint, rows show time only.
- [ ] **Step 3:** Commit docs with OK; submit #20 (Profiles part) to the chief of staff.
