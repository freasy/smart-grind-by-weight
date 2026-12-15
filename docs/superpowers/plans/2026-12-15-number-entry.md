# Type Numbers Directly, and Edit All Values from the Dashboard

**Status:** built, reviewed and tested on the board on 2026-12-15/16. Landscape (Guition) only.

**User's words:** "1. changeing numbers with only + and - is not fun, together with + and - add direct number inputs 2. when changing numbers on profiles on the fly (long press profile numbers on dashboard), not all values can be adjusted"

**Mockup:** `.superpowers/brainstorm/number-entry/number-entry-mockup.html` (main checkout). **Base:** main 3008000.

## Behaviour

| Item | Behaviour |
|---|---|
| Open | Tap the number between - and +. A thin frame around it shows that it can be tapped. - / + (tap and hold) stay as they are. |
| Where | Weight, Time and Grinder on the Profiles page; the known weight on the Scale page. Not the sliders in Settings (user's choice). |
| Pad | Covers the page: "‹ Cancel", title and OK at the top, the number with its limits on the left, keys 1-9, ".", 0 and backspace on the right. No "." for the grinder. |
| Typing | The old number shows in grey, and the first digit replaces it. Backspace on the old number edits it instead. One decimal place at most. |
| OK | Takes the number if it is within the limits. Otherwise the pad stays open with a red frame, as the name keyboard does. |
| Limits | Weight and known weight 5 to 1000 g, time 0.5 to 60 s, grinder 1 to 240 (0 = not set). |
| Saving | Like - / +: shown at once, written after a second or on leaving. |
| Long press | On the dashboard's target or "Grinder 80": opens the Profiles page with the active profile. "‹ Home" goes back to the dashboard. |

Approaches considered: a pad over only the right half of the Profiles page (smaller keys, and it would not fit the Scale page), or a long press that opens the pad for that one number (the user wants all values). Both rejected by the user's choice.

Portrait and the Waveshare keep the EDIT screen with one value.

## Details (questions from ticket #35)

1. **Outside the limits:** OK is refused, nothing is corrected. The frame turns red and the pad stays open; the limits stand below the number. The next key clears the red frame.
2. **Digits:** one decimal place, and as many digits before it as the upper limit has (weight 4, time 2, grinder 3); more keys do nothing. ".5" becomes "0.5", "07" becomes "7". Backspace deletes one character. An empty field is refused like a number outside the limits. The grinder has no decimal key; typing 0 and OK sets it to "not set".
3. **First key:** a digit replaces the old number, which is shown in grey until then. Backspace edits the old number instead.
4. **Saving:** OK sets the value once and starts the same 1 s save as - / +. Cancel changes nothing: the value stays as it was when the pad opened, including a - / + step just before, whose save keeps running. Leaving the page writes a waiting change at once, as today.
5. **While the pad is open:** no screensaver (Profiles: `keyboard_open()` includes the pad; Scale: none while a calibration runs). The 5-min dimming works as everywhere. Start on Cup only acts in READY, so no grind starts behind the pad or the Profiles page. A cup put on meanwhile doesn't start one after "Home" either (the user's decision "Wait", 2026-12-15): every change to READY blocks the automatic start for the 6 s trigger window, in `UIManager::switch_to_state()`. That one place replaces the separate calls for STOP, OK, CANCEL and Return on Removal, and it adds the end screen's 60 s timer. It also holds in portrait and on the Waveshare. Its own commit. Anything that takes over the screen (update, export) deletes page and pad, and the typed number is dropped.
6. **Long press:** only in READY, so not during a grind or on its end screen. It also works in time-only mode, where the weight is greyed. "‹ Home" leads to the dashboard, "‹ Settings" to the settings page if the page was opened there. After the Delete dialog the page comes back with the same button.
7. **Double tap (found in the review):** the pad's OK lies over "+ Add", its Cancel over the back button, its keys over the numbers. A tap that begins within 400 ms after the pad or the name keyboard opens or closes, in the same place (40 px), is dropped, in the one place all landscape pages use. Other taps count: a quick first digit must not get lost, because 26.1 instead of 126.1 is within the limits and nobody would notice.
8. **Internal RAM:** one pad per page controller, its objects exist only while it is open; constant styles, no event registration of its own. `[HEAP] number pad opened` next to the page's own lines.

## Tasks

### Task 1: Typing rules
**Files:** new `src/ui/number_entry.{h,cpp}` (no LVGL), new `test/number_entry/number_entry_test.cpp`
- [x] PC test first: first digit replaces, backspace edits, one decimal, leading zeros, digit limit, limits, empty, every 0.1 step of the weight equals what - / + produce.

### Task 2: The pad
**Files:** new `src/ui/screens/number_pad.{h,cpp}`
- [x] One class for both pages: it lies on the page root, gets its input from the page's one event registration and is deleted after its own event (`lv_obj_delete_async`).

### Task 3: Profiles and Scale page, long press
**Files:** `landscape_page.{h,cpp}`, `profiles_screen.{h,cpp}`, `profiles_controller.{h,cpp}`, `scale_screen.{h,cpp}`, `scale_controller.{h,cpp}`, `calibration_flow.{h,cpp}`, `ui_manager.{h,cpp}`, `dashboard_screen.cpp`, `dashboard_controller.cpp`, `settings_controller.cpp`
- [x] Framed, tappable numbers; `CalibrationFlow::set_known_weight()`.
- [x] `UIManager::open_profiles_page(from_dashboard)`; the back button reads "Home" then.

### Task 4: Docs, builds, review, bench
- [x] DOC.md, DEVELOPMENT.md, CLAUDE.md; three envs; review via the chief of staff.
- [x] The pages drawn on the PC with the firmware's own code and a simulated finger: layout, typing, OK, red frame, Cancel, greyed weight without a load cell.
- [x] Bench (build #16): type each value, out of range, Cancel, backspace; known weight; long press, Home, Delete from there; screensaver stays off over the pad; `[HEAP]` with the pad open.
