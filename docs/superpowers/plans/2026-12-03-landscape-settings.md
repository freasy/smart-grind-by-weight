# Landscape Settings Page Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** On the Guition in landscape, replace the scrolling menu with one 800×480 settings page (layout A): every setting editable in place, Tools/Profiles/Info as a bottom button bar.

**Architecture:** A new landscape-only `SettingsScreen` (view) + `SettingsUIController`, built like the dashboard. Preference writes and side effects move out of `MenuUIController` into a shared `SettingsActions`, used by both the menu and the new page. A new `UIState::SETTINGS` is the landscape "menu home"; every path that returns to the menu goes to `UIManager::settings_home_state()`.

**Tech Stack:** ESP32-S3, Arduino core 3.3.2 / IDF 5.5.1, LVGL 9.6, PlatformIO.

**Spec:** `docs/superpowers/specs/2026-12-03-landscape-settings-design.md` (approved 2026-12-03). Mockup: option A in `.superpowers/brainstorm/1705074-1796291655/content/settings-layouts.html` (main checkout).

## Global Constraints

- Landscape Guition only (`HW_DISPLAY_NATIVE_LAYOUT` and `UI_IS_LANDSCAPE()`, as `DashboardUIController`); the Waveshare and portrait keep today's menu.
- Sizes in 280×456 design units with `UI_PX` / `UI_FONT`; full-width elements with `UI_WIDTH`; board `#if`s only in the hardware layer and config.
- Text ≥ 15 px (headers included); touch targets ≥ 44 px (switches drawn smaller get a larger touch area).
- No scrolling anywhere on the page (`LV_OBJ_FLAG_SCROLLABLE` off on page and columns).
- Same preferences, keys and side effects as the menu today; no second copy of the preference logic.
- Page objects created when SETTINGS is entered, deleted when it is left; no restyling of unchanged objects (`HW_DISPLAY_SLOW_FULL_REDRAW`).
- Commit only with the user's OK; bench via the chief of staff.

## Review Focus

1. A setting changed on the new page must show the new value in the portrait menu after a rotation, and vice versa (both read the same preferences): Task 5 bench step.
2. Load cell / orientation changes must still ask to restart and only save on confirm; cancel must return to the settings page, not the menu list: Task 2 routing + Task 5 bench step.
3. Time-only mode: every control the menu greys is greyed here too, with one hint line: Task 3 + Task 5.
4. Every bar button returns to the settings page (Back on the sub-page, end of calibration, autotune, motor test; profile edit returns to the profile page, whose list Back leads to the settings page): Task 2 + Task 5.
5. The screensaver may start on the settings page, and its waking touch must not change a setting: Task 2 (allowed states) + Task 5.

---

### Task 1: Shared setting actions

**Files:**
- Create: `src/ui/controllers/settings_actions.h`, `src/ui/controllers/settings_actions.cpp`
- Modify: `src/ui/controllers/menu_controller.{h,cpp}` (handlers 253-603, 706-744), `src/ui/ui_manager.{h,cpp}` (owns one `SettingsActions`)

**Interfaces:**
- Produces: `class SettingsActions { explicit SettingsActions(UIManager* ui); SettingsSnapshot read() const; void set_ble_enabled(bool); void set_ble_startup(bool); void set_swipe(bool); void set_grind_mode(GrindMode); void request_load_cell_installed(bool); void set_auto_start(bool); void set_auto_return(bool); void set_purge_mode(int); void set_purge_amount(float g, bool persist); void set_freshness_hours(float h, bool persist); void set_brightness_normal(float, bool persist); void set_brightness_dimmed(float, bool persist); void request_orientation(int); }`
- `struct SettingsSnapshot { bool ble_enabled, ble_startup, swipe, load_cell_installed, auto_start, auto_return; GrindMode grind_mode; int purge_mode; float purge_amount_g, freshness_hours, brightness_normal, brightness_dimmed; int orientation; }`
- `UIManager::settings_actions()` returns `SettingsActions&`.

- [ ] **Step 1:** Move the body of each `MenuUIController::handle_*` that writes a preference or has a side effect (BLE timer, brightness preview, restart dialogs, `profile_controller->set_grind_mode`, auto actions) into the matching `SettingsActions` method; the handler keeps only "read my widget → call the action → update my labels". Persist only on slider release, as today.
- [ ] **Step 2:** `request_load_cell_installed` / `request_orientation` open the same confirm dialogs as today; on cancel they restore the caller's widget through a callback `std::function<void()> on_cancel` parameter.
- [ ] **Step 3: Verify** `python3 tools/grinder.py build` → SUCCESS; Guition real + mock build (`PLATFORMIO_CORE_DIR=~/.platformio-guition`). Record Waveshare RAM/flash vs main c7a6578 (expect a small flash delta only).
- [ ] **Step 4:** Commit (with the user's OK): "Share the menu's setting changes through SettingsActions".

### Task 2: SETTINGS state and routing

**Files:**
- Modify: `src/system/state_machine.h` (add `SETTINGS` after `MENU`; `get_state_name`), `src/ui/ui_manager.{h,cpp}`, `src/ui/controllers/{dashboard,calibration,autotune,menu,profile_editor,screen_timeout}_controller.cpp`, `src/ui/screens/menu_screen.{h,cpp}`

**Interfaces:**
- Produces: `UIState UIManager::settings_home_state() const` (SETTINGS when `is_dashboard_active()`, else MENU); `enum class MenuPage { SCALE, PROFILES, DIAGNOSTICS, SYSTEM_INFO, LOGS_DATA, STATS }`; `void MenuScreen::open_page(MenuPage)` (switches the `lv_menu` to that page as its first page, so its back button is the root back).

- [ ] **Step 1:** Dashboard Settings button → `switch_to_state(settings_home_state())`.
- [ ] **Step 2:** Replace every hard-coded return to MENU (calibration 130/141, autotune 120/144/156, `MenuUIController::return_to_menu`, `begin_profile_edit(..., UIState::MENU)`) with `settings_home_state()`. `MenuUIController::handle_back` (root back): in landscape → `settings_home_state()`, else READY as today.
- [ ] **Step 3:** `ScreenTimeoutController::screensaver_allowed()`: SETTINGS counts as idle like MENU. Auto actions, background and dashboard visibility treat SETTINGS like MENU.
- [ ] **Step 4: Verify** builds as Task 1; Waveshare unchanged in behaviour (SETTINGS never entered there).
- [ ] **Step 5:** Commit (with OK): "Add a settings home state for the landscape layout".

### Task 3: SettingsScreen view

**Files:**
- Create: `src/ui/screens/settings_screen.{h,cpp}` (landscape only, compiled under `HW_DISPLAY_NATIVE_LAYOUT`)

**Interfaces:**
- Consumes: `SettingsSnapshot` (Task 1).
- Produces: `void create(const SettingsScreenHandlers&, bool time_only)`, `void destroy()`, `void show_values(const SettingsSnapshot&)`, `void set_ble_status(const char*)`, getters for each control; `struct SettingsScreenHandlers` with one `lv_event_cb_t` per control and per bar button plus `void* user_data` (same pattern as `DashboardScreen`).

- [ ] **Step 1:** Top bar 52 px ("Settings" left, red **Done** right); four columns 190 / 210 / 220 / rest px with #333 separators; bottom bar 86 px with nine buttons (Scale, Calibrate, Tune Pulses, Motor Test, Profiles, Diagnostics, System Info, Logs & Data, Stats). Controls as in the spec table: LVGL `lv_switch`, segmented buttons (`lv_buttonmatrix` or two buttons), `lv_slider` with value label, orientation 2×2 buttons, BLE status label.
- [ ] **Step 2:** Time-only: grey Mode, Swipe, Automation, Purge (Grounds, Amount, Fresh for), Scale, Calibrate, Tune Pulses with `style_as_unavailable()`; one hint line "Needs a load cell" under the columns.
- [ ] **Step 3: Verify** Guition builds; no `lv_obj` is scrollable (`lv_obj_remove_flag(..., LV_OBJ_FLAG_SCROLLABLE)` on page and columns).

### Task 4: SettingsUIController

**Files:**
- Create: `src/ui/controllers/settings_controller.{h,cpp}`; Modify: `src/ui/ui_manager.{h,cpp}` (create when `UI_IS_LANDSCAPE()`, show/destroy on SETTINGS enter/leave, `update()` each cycle)

**Interfaces:**
- Consumes: `SettingsActions` (Task 1), `settings_home_state()` / `MenuScreen::open_page` (Task 2), `SettingsScreen` (Task 3).

- [ ] **Step 1:** On SETTINGS enter: `create(...)`, `show_values(settings_actions().read())`, `[HEAP]` log; on leave: `destroy()`.
- [ ] **Step 2:** Each control's handler calls its `SettingsActions` method (sliders: preview on value change, persist on release). Restart dialogs return to SETTINGS on cancel and restore the control.
- [ ] **Step 3:** Bar: Scale/Diagnostics/System Info/Logs & Data/Stats/Profiles → `switch_to_state(MENU)` + `open_page(...)`; Calibrate / Tune Pulses / Motor Test → the same entry points the menu uses. Done → READY.
- [ ] **Step 4:** `update()`: refresh the BLE status line only when its text changes.
- [ ] **Step 5: Verify** all three builds; record Waveshare RAM/flash vs main.
- [ ] **Step 6:** Commit (with OK): "Show all settings on one page on the Guition in landscape".

### Task 5: Docs and bench check

**Files:** `CLAUDE.md` (UIManager line + new SettingsScreen bullet), `docs/DEVELOPMENT.md` (dashboard section: Settings page), `docs/DOC.md` (user guide: Guition landscape settings page + menu tree note)

- [ ] **Step 1:** Update the docs.
- [ ] **Step 2: Bench** (Guition, via the chief of staff; mock landscape, then real time-only):
  - every control: change it, restart, value kept; rotate to portrait: menu shows the same values;
  - load cell and orientation: restart dialog; cancel returns to the page with the old value;
  - time-only: the menu's greyed controls greyed here, one hint line;
  - each bar button opens its page or tool and returns to the settings page (Back, end of calibration/autotune/motor test; profile edit returns to the profile page, Back from the Profiles list to the settings page);
  - Done → dashboard; screensaver over the page, waking touch changes nothing;
  - no scrolling; a control change does not redraw the whole screen (log or visual).
- [ ] **Step 3:** Commit docs (with OK); submit for fullstack's review.
