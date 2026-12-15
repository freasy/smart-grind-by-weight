# Grinder Setting per Profile (#25)

**Status:** approved by the user on 2026-12-15 with layout A and a popup before the grind. Built, reviewed and tested on the board the same day.

**Goal:** every profile remembers the grinder setting that belongs to it, and the dashboard says when the grinder has to be turned. It is a hint only: the firmware can neither turn nor read the grinder.

**User's words (2026-12-04):** "Since we have profiles, we can add hints for the grinder setting, so each profile has a grinder setting. For example the moka is on 80, while an espresso is on 30 or so."

**Mockup:** `.superpowers/brainstorm/25-grinder-setting/grinder-setting-mockup.html` (main checkout), 800x480, the approved version.

**Base:** main 742454e, after the Scale page (#20 part 2) is merged; see "Order with the Scale page".

## The user's answers (2026-12-15)

1. The number is **clicks from zero**.
2. Starting values: SINGLE 30, DOUBLE 30, CUSTOM not set, MOKA 4 80.
3. When the selected profile needs another setting than the last grind: a **popup before grinding**.
4. Plan approved with **layout A**; the Scale page is finished first.

## Decisions

### 1. The value

- A whole number of clicks from zero (burrs closed), 1 to 240. 0 is stored for "not set".
- The maker's manual counts this way: turn clockwise to zero, then anti-clockwise to the grind size. It gives 25-60 for fine and 60-90 for medium-fine on the K6, so 30 and 80 both fit. It also warns that the number printed on the nut may differ from the number of clicks.
- 240 is four turns of 60 clicks. That figure comes from reviews, not from the manual.
- **Not set:** the dashboard shows no line, and the Profiles page shows "not set" in grey.

### 2. Where it shows

| Place | What it shows |
|---|---|
| Dashboard, left, under the target | "Grinder 30" in grey |
| Dashboard, profile list | unchanged |
| Profiles page, editor | third - / + row |
| Profiles page, list | unchanged: no room for a third value |
| Portrait (ready tabs, profile editor) | nothing in the first version |

- **Rejected, layout B:** the setting in small text under every name in the dashboard list.
- **Portrait is left out:** the only grinder in use is the K6 station, mounted in landscape. The value is stored on every board, so portrait can follow later (about 100 lines: one label per ready tab, one row in the profile editor, and the EDIT screen, which only knows weight and time today).

**Popup before the grind (the user's choice over an orange line):**
- It uses the existing confirm dialog: title "Set grinder to 80", text "MOKA 4 needs 80. Last known setting: 30 (DOUBLE)." (reworded after the review: a profile that is "not set" may have been ground in between), buttons GRIND and CANCEL.
- It comes when a grind is started, by the button or by "Start on Cup", and **both** differ from the last grind: the profile and its setting. Two profiles with the same setting need no popup.
- **Call made here:** changing the number of the profile that was ground last gives no popup. Otherwise every step while dialing in an espresso would cost an extra tap.
- GRIND remembers the new setting and starts. CANCEL goes back to the dashboard and changes nothing, so the popup comes again at the next start.
- With "Start on Cup" the grind waits for the tap. After CANCEL, the cup has to be lifted and put down again, or the button pressed.
- **Added while building:** the cup's weight change stays in the trigger window for 6 s, but automatic starts were only 1.5 s apart, so a quick CANCEL would have brought the popup straight back. After CANCEL the automatic start now waits for the whole window (`UIManager::decline_auto_start()`).
- **Added while building:** the popup comes only on the landscape dashboard. The defaults are stored on every board, and a popup on the Waveshare or in portrait would ask for a setting the user can't see or change there.
- The profile id and setting of the last grind are kept in NVS in one key (`grinder_last`, `uint16_t`: id in the high byte, setting in the low byte), written at grind start and only when it changed. The popup is therefore still right after a restart.
- The first grind after the update has nothing to compare with: no popup. A profile that is "not set" never causes one and leaves the remembered setting as it is.
- **Limit:** the firmware can't check that the grinder was really turned.

### 3. Editing

- - / + on the Profiles page: one click per tap, hold for fast (the shared jog, one click per tick). Saved 1 s after the last change, or at once on leaving, as weight and time are.
- From "not set", the first + goes to 30. - below 1 goes back to "not set".
- "+ Add" copies the setting of the profile being edited, as it copies weight and time.
- Layout: three rows of 78 px instead of two of 112 px, value font 36 instead of 56, - / + 84x62 px. The editor then needs 398 of 428 px, and 426 px with the "needs a load cell" hint.

### 4. Storage, upgrade and downgrade

- `uint8_t grinder_setting` is appended to the profile entry: 20 to 21 bytes. The blob version stays 2.
- **Trap:** `load_list()` rejects every entry smaller than its own struct. Without a change, the new firmware would reject the existing list, back it up and rebuild the factory profiles. Reproduced on the PC with a scratch copy. The check must accept the original 20 bytes and fill the rest with 0.

| Case | What happens |
|---|---|
| New firmware, existing list | Names, weights, times and ids are kept. Unchanged factory names get their default setting, the others are "not set". Nothing is written until the first edit. |
| Older firmware (with the profile list), new list | Reads its 20 bytes per entry and skips the new one. All profiles intact. Checked on the PC. |
| Older firmware saves the list (rename, add, delete, new weight or time) | All grinder settings are lost. Names and targets are not. Selecting a profile doesn't save the list. |
| Back to the new firmware after that | The four factory names get their defaults again, the others are "not set". |
| Firmware from before the profile list | Reads its own old keys, not affected. |

Rejected: a separate NVS key for the settings. It would survive an older firmware saving the list, but it is a second list to keep in step for a rare case.

### 5. Defaults

- SINGLE 30, DOUBLE 30, CUSTOM not set, MOKA 4 80 (the user's answer).
- The defaults also fill an existing list, for every profile with one of these names. (The plan first asked for the factory id too. The user's MOKA 4 is a renamed CUSTOM with id 2 and would have got nothing.) Otherwise they would never show up on the user's board, which already has a saved list.

### 6. Grind logs, BLE info, Streamlit

- All out of the first version.
- Logs and Streamlit need a new session field and a database column.
- BLE info looks like one extra word, but its text buffer holds 512 bytes and is nearly full with 8 profiles, so it would need a larger buffer or a second chunk.

### 7. Effort, files, tests, internal RAM

- **Size:** about 250 changed lines plus the test and docs.
- **Time:** roughly half an hour of agent time for code, three builds and the review, then about 10 minutes at the board with the user.
- **Internal RAM:** one permanent label on the dashboard and one stepper (8 objects) on the Profiles page, with shared constant styles and one event callback as before. The popup adds no objects: the confirm dialog exists since boot. Estimate: about 100 B permanent and 300 B while the page is open. The `[HEAP]` lines on the bench decide; the page must stay under 3 KB.
- **Waveshare:** one more byte per profile in RAM and NVS, nothing visible.

## Order with the Scale page (#20 part 2)

- Both change `profiles_screen.{h,cpp}`, `profiles_screen_styles.{h,cpp}`, `CLAUDE.md` and `docs/DEVELOPMENT.md`. The Scale branch moves the - / + row into `landscape_page`, which #25 uses.
- **Scale first.** Its code is done and reviewed. Open are a rebase (conflicts in `CLAUDE.md`, `docs/DEVELOPMENT.md` and `src/config/debug.h`) and the last bench round of about 15 minutes, which runs on the mock build and needs no load cell.
- If that round has to wait, #25 branches from `feature/landscape-scale` instead of main.
- The load cell test tab has uncommitted edits in `CLAUDE.md` and `docs/DEVELOPMENT.md` in the shared checkout. #25 works in its own worktree; those edits must be committed before #25 is merged.

## Tasks

### Task 1: Storage and controller

**Files:** `src/config/user.h`, `src/controllers/profile_store.{h,cpp}`, `src/controllers/profile_controller.{h,cpp}`, new `test/profile_store/` (test and small stubs for `Arduino.h` and `Preferences.h`)

**Produces:**
- `USER_GRINDER_SETTING_MAX` 240, `USER_GRINDER_SETTING_START` 30, one default per factory profile
- `Profile::grinder_setting` (`uint8_t`, 0 = not set)
- `uint8_t ProfileController::get_grinder_setting(int index) const`
- `void ProfileController::set_grinder_setting(int index, uint8_t setting, bool persist = true)`
- `bool ProfileController::is_grinder_change_needed() const`: the selected profile has a setting, and both its id and its setting differ from the last grind's
- `uint8_t ProfileController::get_last_grinder_setting() const` and `const char* get_last_grinder_profile_name() const` (null when that profile was deleted; the popup then leaves the name out)
- `void ProfileController::note_grinder_set()`: remembers the selected profile's id and setting, unless it is "not set"

- [x] Write the test first. It runs on the PC with g++ and checks:
  - an old 84-byte list with 4 profiles loads `OK`, with every id, name, weight and time unchanged;
  - a profile with a factory name gets its default whatever its id, a renamed one gets 0;
  - a new list survives save and load;
  - the first 20 bytes of each new entry equal the old layout;
  - a stored setting above 240 loads as 0.
- [x] See it fail, implement, see it pass.

### Task 2: Profiles page

**Files:** `src/ui/screens/profile_editor_item.h`, `src/ui/screens/profiles_screen.{h,cpp}`, `src/ui/screens/profiles_screen_styles.{h,cpp}`, `src/ui/controllers/profiles_controller.{h,cpp}`

- [x] Add `GRINDER_MINUS` and `GRINDER_PLUS` and the third stepper. The compact look is page styles added on top of `landscape_page::create_stepper`, so the Scale page keeps its large one. Update the editor-height `static_assert`.
- [x] `step_of()` and the jog carry a local target kind (weight, time, grinder) instead of `GrindMode`.
- [x] The grinder row also works in time-only mode (no load cell).

### Task 3: Dashboard line and popup

**Files:** `src/ui/screens/dashboard_screen.{h,cpp}`, `src/ui/controllers/dashboard_controller.{h,cpp}`, `src/ui/controllers/grinding_controller.cpp`

- [x] One label under the target with constant styles: grey "Grinder 30", hidden when not set. Redrawn only when the text changes.
- [x] In `handle_grind_button()`, in the READY branch before `start_grind()`: if `is_grinder_change_needed()`, show the confirm dialog and return. Otherwise call `note_grinder_set()` and start as today. The button and "Start on Cup" both go through there.
- [x] GRIND: `note_grinder_set()`, switch to READY, then `handle_grind_button()` again. Leaving CONFIRM inside the callback matters: otherwise `ConfirmUIController` switches back to READY after the grind has been started.

### Task 4: Docs, builds, review, bench

Builds: Waveshare #1 (2,236,739 B, +432 B), Guition real #3 (2,260,583 B), mock #4 (2,259,123 B).

- [x] `docs/DOC.md`, `docs/DEVELOPMENT.md`, `CLAUDE.md`, and the blob layout comment in `profile_store.h`.
- [x] Build the Waveshare and both Guition envs. Independent review.
- [x] Bench on the Guition, booked with the chief of staff, never erasing NVS:
  - after the update all profiles are still there, with their weights and times;
  - the third row: tap, hold, "not set", saved after 1 s and when leaving early, still there after a restart;
  - DOUBLE, grind, then MOKA 4 and start: popup. CANCEL: no grind, the popup comes again. GRIND: the motor starts, and the next MOKA 4 grind has no popup;
  - SINGLE after DOUBLE (both 30): no popup. DOUBLE changed to 28 right after a DOUBLE grind: no popup;
  - the same with a restart between the two grinds, and with "Start on Cup";
  - the popup in time-only mode (no load cell);
  - flash the previous build: all profiles still there. Flash the new one again: settings still there;
  - `[HEAP]` lines with Bluetooth on.

## Left out

- Portrait screens, grind logs, BLE info, Streamlit.
- A confirmation that the grinder was really turned: the firmware can't check it.

## Sources

- [KINGrinder manual for the K4 and K6](https://cdn.shopify.com/s/files/1/0294/5679/3675/files/Kingrinder_Manual_-_Exterior_Adjustment_-_V3.pdf): counting from zero, setting ranges
- [Barista Life: K6 grind settings](https://baristalife.co/blogs/blog/kingrinder-k6-grind-settings-chart) and [Honest Coffee Guide: K6 grind settings](https://honestcoffeeguide.com/kingrinder-k6-grind-settings/): clicks per turn and number of turns, from search results only
