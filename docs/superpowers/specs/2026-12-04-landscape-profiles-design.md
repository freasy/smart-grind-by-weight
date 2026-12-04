# Landscape Profiles Page (Guition) — ticket #20, part 1

## Why

The Profiles pages (Menu / Settings → Profiles) were built for the 280×456 portrait screen: a scrolling `lv_menu` list, a separate profile page whose Weight and Time rows open the full-screen EDIT screen, and a 280-wide name keyboard, all stretched to 800 px on the Guition in landscape. Editing one target costs four screens (list → profile → EDIT → back, back). #19 replaced the main settings list with one landscape page; its bar still opens these portrait pages. The user wants the sub-pages redone for 800×480, Profiles first ("start with the landscape sub pages mock ups").

## Goals

- One 800×480 Profiles page (Guition, landscape) where every profile is visible and editable without scrolling or sub-pages: pick a profile on the left, change its name, weight and time on the right.
- A full-width landscape name keyboard.
- Same profile behaviour and storage as today (`ProfileController`, `profile_store`): add, rename, edit targets, delete, limits.

## Non-goals

- The Waveshare and the Guition in portrait keep today's `ProfileEditorPages` flow, unchanged.
- No change to how the active profile is chosen (dashboard tap / ready-screen swipe).
- The EDIT screen itself (dashboard long-press, portrait) and the confirm dialog are not redesigned here; they are later parts of #20.
- No new profile features.

## Anti-goals

- Internal-RAM cost like #19's first version (14.5 KB; a Bluetooth toggle then crashed). Small LVGL allocations stay in internal RAM on the Guition.
- Page objects (rows, keyboard) that survive after the page is left on any path (#6: profile list rows not freed when OTA/export hides the menu).
- A second copy of profile logic, clamping, steps or the keyboard maps.
- Full-screen redraws per tap (`HW_DISPLAY_SLOW_FULL_REDRAW`).

## Layout (user's choice: option A of three mockups)

Mockup: `.superpowers/brainstorm/196395-1796362709/content/profiles-layouts.html` (main checkout), option A + the keyboard below it.

```
+----------------------------------------------------------------------+
| ‹ Settings   Profiles                                        [+ Add] |  top bar 52 px
+------------------------+---------------------------------------------+
| SINGLE    9.0 g · 5.0 s| DOUBLE                         [✎ Rename]   |
|▌DOUBLE •  18.0 g · 10 s| +-----------------------------------------+ |
| CUSTOM   21.5 g · 12 s | | [ − ]        WEIGHT  18.0 g       [ + ] | |
| MOKA 4   21.2 g · 32 s | +-----------------------------------------+ |
| Ristretto 15 g · 8 s   | | [ − ]        TIME    10.0 s       [ + ] | |
| Filter   30 g · 18 s   | +-----------------------------------------+ |
| (up to 8 rows, 48 px)  | Saved automatically.            [🗑 Delete] |
+------------------------+---------------------------------------------+
```

- **Top bar:** "‹ Settings" returns to the settings page; title "Profiles"; red "+ Add" on the right, greyed (does nothing) at the limit with "8 of 8" next to it.
- **List (left, ~290 px):** one 48 px row per profile, name + "W g · T s" (time only in time-only mode). The dashboard's active profile: blue name + blue dot. The profile being edited: highlighted row with a red left edge. A row tap selects it for editing only.
- **Editor (right):** the profile name in large text + "✎ Rename" (opens the keyboard). Two blocks, Weight and Time, each with − and + buttons (≥ 76 px) and the value in large text. Delete (red outline) bottom right; for the last profile "The last profile cannot be deleted." instead.
- **Keyboard (full screen, same page):** top bar "‹ Cancel", "Name", red "OK" (with `LV_SYMBOL_OK`); text field (58 px, max 10 characters, blue border, red on an empty name); keys: number row, QWERTY, ASDF (indented half a key), shift + ZXCVBNM + backspace, space. Same keys and behaviour as today's keyboard, except that OK moves from the last key row to the top bar: the shared key-map header carries both last-row versions (portrait: space + OK; landscape: space only).
- **Glyphs and fonts:** the mockup's "·", "‹", "✎", "−", "🗑" and "✓" are not in the built-in Montserrat fonts; the page uses `LV_SYMBOL_*` icons (LEFT, EDIT, MINUS, PLUS, TRASH, OK) and "•" as separator. Available sizes: 14/16/24/28/32/36/48 (text ≥ 16).
- **Status icons:** the BLE and warning icons sit in the top-right corner; as on the settings page, the right ~80 px of the top bar stay free, so "+ Add", "8 of 8" and the keyboard's OK sit left of it.

## Behaviour (decided by the user)

| Item | Behaviour |
|---|---|
| Opening | From the settings page's Profiles button. Opens with the dashboard's active profile selected for editing. |
| Row tap | Selects that profile for editing only; the dashboard's active profile does not change. |
| − / + | One tap = the same step as the EDIT screen (`GrindModeTraits::fine_increment`), clamped by `clamp_profile_target` (weight 5–1000 g, time 0.5–60 s); a tap acts on `LV_EVENT_SHORT_CLICKED`, so a hold does not add an extra step at release (EDIT unchanged). Holding repeats like the EDIT screen's jog. Only the value label (and the row's targets) redraw. |
| Saving | Automatic, **1 s after the last change** (restarted by every tap or repeat), and immediately when another profile is selected, Rename/Add/Delete is used, or the page is left by any path. No Cancel. The value changes in `ProfileController` at once (a setter that does not write NVS); a 1 s timer calls `save_profiles()`; closing the page stops a running jog and writes a pending change at once. |
| Rename | Keyboard; OK saves (`rename_profile`; an empty name keeps the keyboard open with a red border); Cancel discards. |
| Add | Copies the targets of the profile being edited (the highlighted row; designer's call: you copy what you see), selects the new profile and opens the keyboard right away. `ProfileController::add_profile` gets a source index; the portrait editor keeps copying the active profile as today. |
| Delete | Existing confirm dialog ("Delete profile "X"?" / DELETE); after deleting, the selection moves to the active profile; after Cancel the page comes back on the profile that was being edited. The last profile cannot be deleted. |
| Time-only mode | The Weight block is greyed (`style_as_unavailable`) with "Weight needs a load cell."; rows show the time only. |
| Limit | Guition: `HW_MAX_PROFILES` = `USER_PROFILE_MAX_COUNT` = 8, so profiles past the board limit cannot occur here (no dimmed rows needed). |
| After changes | The dashboard and ready-screen data reflect the new names/targets when the dashboard shows again: the ready-screen tabs are rebuilt once when the page closes, if anything changed (`ReadyUIController::rebuild_profiles`), instead of after every add/rename/delete. |

## Approaches considered

1. **New landscape `ProfilesScreen` + `ProfilesUIController` with their own `UIState::PROFILES` (chosen by the user).** Same pattern as #19's settings page; the page and keyboard are created when PROFILES is entered and deleted when it is left, so they are freed on every exit path by construction; the Waveshare and portrait code stay untouched.
2. Landscape branch inside `ProfileEditorPages` (the `lv_menu` pages): less structure, but `lv_menu`'s header and page stack fight the side-by-side layout and keep pages alive (#6); both layouts in one file.
3. Profiles as a panel inside the settings page: one state fewer, but two pages in one large file and more objects alive at once.

## Design decisions

- **State and routing.** New `UIState::PROFILES` (landscape only, like SETTINGS): the settings page's Profiles button switches to it; "‹ Settings" returns to `settings_home_state()`; any other state that takes over (OTA, BLE export overlay, confirm dialog) leaves PROFILES and so deletes the page. The confirm dialog for Delete returns to PROFILES (ConfirmUIController's previous state); the page is rebuilt from the stored profiles on re-entry. Auto actions treat PROFILES like MENU/SETTINGS: Start on Cup does not start a grind from this page (it only fires on READY).
- **Screensaver.** Allowed while the list/editor shows (`ScreenTimeoutController::screensaver_allowed()` gets PROFILES plus a "keyboard open" check, like today's name page); it sits on `lv_layer_top` and does not change the state, so the page stays alive under it, as on the settings page.
- **Plumbing.** `UIState::PROFILES` in the state machine and its name; `UIManager::switch_to_state` (hide the other screens, create/destroy the page); the new controller's state hook and `update()`; `GrindingUIController::on_state_changed` (grind button hidden on PROFILES); the settings bar's Profiles handler; DEVELOPMENT.md and CLAUDE.md.
- **Shared logic.** Profile changes go through `ProfileController` (add, rename, delete, save) and `grind_mode_traits` (`clamp_profile_target`, `set_profile_target`, `fine_increment`, value formatting). The keyboard maps and control maps move from `profile_editor_pages.cpp` into one shared header used by both keyboards. The hold-to-repeat timing is shared with the EDIT screen's `JogAdjustController` (generalised so it can drive a target other than `UIManager::edit_target`) instead of a second copy.
- **Memory (the #19 lesson).** Shared constant styles (the generic ones reused from `settings_screen_styles.*`: plain container, top bar, page button, title, hint; the page's own in a new `profiles_screen_styles.*`), `lv_label_set_text_static` for fixed texts, one event callback on the page root (and one on the keyboard), `[HEAP]` log lines when the page and the keyboard open and close. The keyboard exists only while it is open. Target: opening the page costs < 3 KB internal RAM, the keyboard < 2 KB more.
- **Redraws.** A tap changes only the value label and the selected row's target label; switching the selected row restyles only the two rows involved.

## Constraints

- Sizes in real pixels with `UI_PX` markers, as `DashboardScreen` / `SettingsScreen`; landscape-only files under `HW_DISPLAY_NATIVE_LAYOUT`; board `#if`s only in hardware/config.
- Text ≥ 15 px; touch targets ≥ 44 px; no scrolling anywhere.
- No change to the Waveshare binary beyond shared code moved (RAM/flash delta reported).

## Calls made by the designer (from the builder check)

- Add copies the profile being edited (not the dashboard's active one).
- − / + change the value at once and write NVS 1 s later (non-saving setter + timer); closing the page stops the jog and writes at once.
- − / + step on `LV_EVENT_SHORT_CLICKED` (no extra step after a hold); the EDIT screen keeps its behaviour.
- After a cancelled Delete the page returns on the profile that was being edited.
- The ready-screen tabs are rebuilt once when the page closes, if anything changed.
- OK moves from the keyboard's last row to its top bar on the landscape keyboard; both last-row versions live in one shared key-map header.
- Generic styles reused from `settings_screen_styles.*`, page styles in `profiles_screen_styles.*`.
- `LV_SYMBOL_*` icons instead of the mockup's glyphs; the top bar's right ~80 px stay free for the status icons.

## Left to the builder

- Exact widths, fonts and spacing within the mockup's proportions.
- How `JogAdjustController` is generalised (callback, target pointer or small interface).
- Whether the keyboard is a child of the page root or a separate root on the same state, as long as it is created on open and deleted on close.

## Verification

- Waveshare and both Guition envs build; Waveshare RAM/flash delta reported.
- Bench (Guition landscape, mock and real time-only): `[HEAP]` lines on page and keyboard open/close (with BLE on); each control works (select, − / + tap and hold, value saved 1 s after the last tap and kept after a restart, rename incl. empty name and Cancel, add at and below the limit, delete incl. last profile, time-only greying); the dashboard shows the changes; every exit frees the page (Back, Delete's confirm dialog, the BLE export overlay); the screensaver comes over the list/editor but not over the keyboard, and its waking touch changes nothing; no scrolling.
- Portrait (Guition) and the Waveshare profile editor unchanged.
