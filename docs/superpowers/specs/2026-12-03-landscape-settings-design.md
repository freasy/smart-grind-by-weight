# Landscape Settings Page (Guition)

## Why

The menu was built for the 280×456 portrait screen: a scrolling list in which every topic (Bluetooth, Display, Grind Settings) opens its own sub-page. On the Guition in landscape (800×480) that wastes most of the screen and costs a scroll plus two taps for every change. The user wants one settings page with every setting visible and editable at once, without scrolling, designed for the wide screen from scratch.

## Goals

- One 800×480 page (Guition, landscape) that shows **every setting** editable in place: no scrolling, no sub-pages for settings.
- **Tools, Profiles and Info** reachable from the same page as buttons.
- Same behaviour as today for every setting: same preferences, same side effects (restart dialogs, time-only greying, BLE timer, brightness preview).

## Non-goals

- The Waveshare (280×456) and the Guition in portrait keep today's menu list, unchanged.
- No new settings; no change to what Tools and Info pages do.
- No redesign of the Tools/Info pages themselves (they open as today and come back to the new page).

## Anti-goals

- A second copy of the preference logic that can drift from the menu's.
- Anything that costs the Waveshare RAM or changes its binary behaviour.
- Slow interaction on the Guition: changing one control must not redraw the whole screen.

## Layout (user's choice: option A of three mockups)

```
+----------------------------------------------------------------------+
| Settings                                                     [Done]  |  top bar 52 px
+--------------+----------------+-------------------+------------------+
| GRIND        | PURGE          | DISPLAY           | BLUETOOTH        |
| Load cell [x]| Grounds [Keep|Remove] Brightness ==o 80%  | On        [x]    |
| Mode [W | T] | Amount  ==o 1.0 g   | Dimmed  =o== 35%  | At startup[ ]    |
| Swipe     [ ]| Fresh for ==o 8 h   | ORIENTATION       | Advertising,     |
| AUTOMATION   |                | [Land.][Port.]    | off in 28 min    |
| Start on cup | (columns       | [L 180][P 180]    |                  |
| Return on rem|  ~190/210/220/rest px)              |                  |
+--------------+----------------+-------------------+------------------+
| Scale | Calibrate | Tune | Motor | Profiles | Diagnostics | System |  |
|       |           | Pulses| Test |          |             | Info   |Logs & Data | Stats |  bar 86 px
+----------------------------------------------------------------------+
```

Mockup: `.superpowers/brainstorm/…/content/settings-layouts.html` (option A). Style as the dashboard: black background, #333 column separators, Montserrat 24 px labels (smaller where the mockup shows it), red primary for active choices, grey buttons.

Settings on the page (today's controls, same names where sensible):

| Column | Control | Preference / action (unchanged) |
|---|---|---|
| Grind | Load cell installed (switch) | `load_cell.installed`, restart dialog |
| Grind | Mode Weight / Time (segmented) | `grind_mode`; greyed on Time in time-only mode |
| Grind | Swipe mode (switch) | `swipe.enabled` |
| Automation | Start on cup, Return on removal (switches) | `autogrind.auto_start/auto_return`; greyed in time-only mode |
| Purge | Keep / Remove (segmented) | `grinder_mode`; greyed in time-only mode |
| Purge | Amount slider, Fresh-for slider | purge amount, freshness hours (saved on release) |
| Display | Brightness, Dimmed (sliders) | `brightness.normal/screensaver`, live preview while dragging |
| Display | Orientation (4 buttons) | `display.orientation`, restart dialog on a portrait/landscape change |
| Bluetooth | On, At startup (switches) + status line | BLE enable (30-min timer), `bluetooth.startup` |

Bottom bar: Scale, Calibrate, Tune Pulses, Motor Test, Profiles, Diagnostics, System Info, Logs & Data, Stats. Each opens today's page or tool; its Back/close returns to the settings page. Done returns to the dashboard.

## Approaches considered

1. **New `SettingsScreen` + `SettingsUIController`, landscape-only (chosen by the user).** Built like the dashboard (`HW_DISPLAY_NATIVE_LAYOUT`, `UI_IS_LANDSCAPE()`); the preference writes move out of `MenuUIController` into shared functions that both screens call; bar buttons reuse the existing pages. Waveshare untouched.
2. Landscape branch inside `menu_screen.cpp`: one 1,338-line file for both layouts, more tangled, more risk for the Waveshare.
3. Moving the existing menu widgets into the new layout: least code, brittle with `lv_menu` pages, keeps the portrait sizing.

## Design decisions

- **Shared setting functions.** Each `MenuUIController::handle_*` today reads its own widget and writes the preference inline. The writes and side effects move into one place (`SettingsActions` or similar, UI layer, no LVGL widget access): `set_ble_enabled(bool)`, `set_ble_startup(bool)`, `set_swipe(bool)`, `set_grind_mode(GrindMode)`, `request_load_cell_installed(bool)` (opens the restart dialog), `set_auto_start(bool)`, `set_auto_return(bool)`, `set_purge_mode(int)`, `set_purge_amount(float, bool persist)`, `set_freshness_hours(float, bool persist)`, `set_brightness_normal(float, bool persist)`, `set_brightness_dimmed(float, bool persist)`, `request_orientation(int)`. Both controllers read their own widgets and call these. The menu's behaviour stays byte-for-byte the same.
- **Where it shows.** The dashboard's Settings button opens the new page in landscape; portrait builds and the Waveshare open the menu as today. A new `UIState::SETTINGS` (or reuse of MENU, builder's call) must be treated like MENU everywhere it matters: screensaver allowed, not the grind flow, auto actions off as in MENU.
- **Bar buttons** open the existing menu sub-pages or tools directly; returning from them lands on the settings page (not the menu list) when they were opened from it.
- **Refresh.** The page reads every value when it opens (settings may have changed in the other UI or by BLE); the BLE status line updates while it is open.
- **Memory and speed (Guition).** LVGL objects live in PSRAM on the Guition; the page is created when opened and deleted when left, like the profile editor pages. One full frame (~150 ms) when it opens; afterwards a control changes only its own area. No restyling of unchanged objects (`HW_DISPLAY_SLOW_FULL_REDRAW`).
- **Time-only mode.** Load-cell features are greyed with `style_as_unavailable()` exactly as in the menu (Mode, Automation, Purge, Scale, Calibrate, Tune Pulses).

## Constraints

- Sizes in the 280×456 design units with `UI_PX` / `UI_FONT`; full-width elements with `UI_WIDTH`; board `#if`s only in the hardware layer and config.
- Touch targets ≥ 44 px; text ≥ 15 px.
- No change to the Waveshare binary beyond the moved preference code (RAM/flash delta reported).

## Calls made by the designer (from the builder check)

- **Logging switch** (`logging.enabled`) stays on the Logs & Data page, as today; it is a data/logging control, not a grind setting, and the chosen mockup has no place for it.
- **Sizes follow the constraints, not the mockup's drawing:** text ≥ 15 px (headers included), touch targets ≥ 44 px (enlarge the touch area of switches drawn smaller), orientation buttons ≥ 44 px tall.
- **Time-only mode greys exactly what the menu greys** (also Swipe and Fresh for), with one "Needs a load cell" hint line on the page instead of one per column, so nothing scrolls.
- The Swipe switch stays although the landscape dashboard has no swipe: it applies once the panel is turned to portrait.
- Every hard-coded return to the menu (calibration, autotune, motor test, confirm cancels, `ScreenTimeoutController::screensaver_allowed()`) must route back to the settings page when it was opened from there. Profile editing is the exception (decided during implementation): the EDIT screen returns to the profile page as today, and the Profiles list's Back leads to the settings page.

## Left to the builder

- Exact column widths, fonts and spacing within the mockup's proportions.
- `UIState::SETTINGS` vs. reusing MENU.
- How the bar buttons route into the existing pages (direct page open vs. the menu with that page selected).

## Verification

- Waveshare and both Guition envs build; Waveshare RAM/flash delta reported.
- Bench (Guition landscape, mock and real): every control changes its preference (check after a restart), restart dialogs for load cell and orientation, time-only greying, each bar button opens its page and comes back, Done returns to the dashboard, screensaver over the page, no scrolling anywhere.
- Portrait (Guition) and the Waveshare menu unchanged.
