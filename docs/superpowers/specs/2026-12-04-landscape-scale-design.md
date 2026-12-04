# Landscape Scale + Calibrate Page (Guition) — ticket #20, part 2

## Why

The Scale page (Menu → Scale: "Live weight" + TARE) and the calibration flow (its own full-screen portrait screen, `UIState::CALIBRATION`) were built for the 280×456 portrait screen and are stretched to 800 px on the Guition in landscape. The landscape settings page (#19) opens both from its bar. #20 redoes the sub-pages for 800×480; the user picked Scale + Calibrate next, because the HX711 bring-up (#23) is coming and these are the pages used for it.

## Goals

- One 800×480 page (Guition, landscape) for the scale and its calibration: live weight, Tare and the load-cell health always visible on the left; the calibration steps run in place on the right.
- The same calibration behaviour as today (steps, weight detection, noise check timing, what is stored and when).
- One copy of the calibration logic, shared by the portrait calibration screen and the new page.

## Non-goals

- The Waveshare and the Guition in portrait keep today's Scale page and calibration screen, unchanged in look and behaviour.
- No change to how calibration is computed or stored (`UIOperations::execute_tare` / `execute_calibration`, `WeightSensor`).
- No new load-cell features beyond showing data that exists today (Diagnostics page).

## Anti-goals

- Internal-RAM cost like #19's first version; small LVGL allocations stay in internal RAM on the Guition.
- Page objects or timers surviving any exit (Back, screensaver, OTA, BLE export, grind start).
- A second copy of the calibration flow (steps, thresholds, timings).
- Full-screen redraws for value updates (`HW_DISPLAY_SLOW_FULL_REDRAW`).

## Layout (user's choice: option A of three mockups)

Mockup: `.superpowers/brainstorm/4173598-1796394758/content/scale-calibrate-layouts.html` (main checkout), option A (values there are mock values; the known weight starts from the last weight used, `get_saved_calibration_weight()`, 100 g by default and in mock builds, as today).

```
+----------------------------------------------------------------------+
| ‹ Settings   Scale                                                    |  top bar 52 px (right ~80 px free)
+---------------------------+------------------------------------------+
| LIVE WEIGHT               |  ✓ Empty — 2 Known weight — 3 Settle — 4 Done
| 18.4g                     |  Place a known weight on the scale and   |
| [        TARE         ]   |  set its value.                          |
| Calibrated        Yes     |  [ − ]      KNOWN WEIGHT  20.0g    [ + ] |
| Noise   0.012 g · OK      |  Reading 7 412 330                       |
| Raw ADC      7 340 049    |                                          |
| Factor         -412.73    |  [ Cancel ]        [    Calibrate    ]   |
+---------------------------+------------------------------------------+
```

- **Left (~330 px), always visible:** "LIVE WEIGHT" + the display weight in grams (Montserrat 56, as the profiles page values); TARE (primary, ≥ 64 px high; disabled while a calibration runs); health lines: Calibrated (Yes green / No orange), Noise (std dev in g + "OK" / "Noisy"), Raw ADC, Factor.
- **Right, at rest:** heading "Calibrate the scale", a two-line explanation, a large "Start" button.
- **Right, running:** step bar (Empty, Known weight, Settle, Done; done steps ticked green, the current one red), instruction text, the step's controls, Cancel (ghost) + the step's action (primary).

## Behaviour (confirmed by the user)

| Item | Behaviour |
|---|---|
| Entrances | The settings bar's **Scale** opens the page at rest and tares once, as today's Scale page does on opening; **Calibrate** opens it with step 1 running (no extra tare; step 1 tares). "‹ Settings" returns to the settings page. |
| Boot without calibration | In landscape an uncalibrated scale at boot opens this page with step 1 running instead of the portrait CALIBRATION screen (decided by the user); Finish and Cancel then lead to the dashboard (READY), and the missing-load-cell check treats SCALE like CALIBRATION. Portrait and the Waveshare keep today's boot calibration. |
| Live values | Weight, raw ADC and noise update at the rate today's Scale page uses; a label is only rewritten when its text changes. |
| Tare | As today's Scale page (same tare operation); disabled while a calibration runs. |
| Step 1 Empty | "Remove all weight from the scale." → [Tare & next]: tare, store the baseline ADC, go to step 2 (as `CAL_STEP_EMPTY` today). |
| Step 2 Known weight | "Place a known weight on the scale and set its value." − / + by `USER_FINE_WEIGHT_ADJUSTMENT_G` (0.1 g), hold for fast (jog), clamped like today; small "Reading <raw ADC>". [Calibrate] is enabled only when the ADC moved by ≥ `HW_LOADCELL_CAL_MIN_ADC_VALUE` from the baseline (always in mock builds), then `execute_calibration` stores the factor (as today). |
| Step 3 Settle | "Hands off — let the scale settle." Status and std dev exactly as today (Checking… / Stable (Ns) / OK / Too noisy; 3 s minimum, 5 s stable, forced pass after 15 s); [Next] enabled under the same rules; sets the calibrated flag. |
| Step 4 Done | "Calibration complete." with the measured weight; [Finish] returns the right side to rest. |
| Cancel | In steps 1–3; no further steps. A factor stored by step 2's Calibrate is replaced by the previous calibration again (factor and stored known weight; decided by the user after fullstack's review, "Restore old calibration"); the run counts as finished at step 3's Next (flag set, "Calibration complete."), so leaving in step 4 keeps the new calibration. |
| Leaving | Any exit while a calibration runs counts as Cancel. |
| Screensaver | Allowed at rest; not while a calibration runs (as today's CALIBRATION state). |
| Noise diagnostic | While a calibration runs, the sustained-noise diagnostic is reset continuously, as today. |
| Time-only | Unchanged: the settings bar greys Scale and Calibrate, so the page cannot open without a load cell. |

## Approaches considered

1. **New landscape `ScaleScreen` + `ScaleUIController` with `UIState::SCALE`, the calibration flow moved into a shared `CalibrationFlow` (chosen by the user).** `CalibrationFlow` holds the step, the baseline, weight detection, the noise-check timing and the tare/calibrate/complete calls, without LVGL widgets; it reports what to show (step, texts, enabled flags, values) to its owner. The portrait `CalibrationUIController` / `CalibrationScreen` and the new page both drive it. One copy of the logic; portrait behaviour unchanged; moderate rework of `CalibrationUIController`.
2. The new page reuses `CalibrationUIController` through a second view interface: less logic moved, but the controller stays tied to `UIState::CALIBRATION`, so the page would switch between SCALE and CALIBRATION mid-page and the screensaver/exit/auto-action rules get tangled.
3. Two separate landscape screens (Scale page + restyled calibration screen): simplest, but not layout A (the live weight is not visible while calibrating; Calibrate does not open the same page).

## Design decisions

- **`CalibrationFlow` (UI layer, no widgets).** Owns: current step (moved out of `CalibrationScreen`), baseline ADC, known weight (starts from `get_saved_calibration_weight()` like today's `switch_to_state(CALIBRATION)`, clamped by `ProfileController::clamp_weight`), weight-detected flag, noise-check state and its 3/5/15 s timings, the noise-diagnostic reset, and the calls `UIOperations::execute_tare` / `execute_calibration` / `WeightSensor::set_calibrated`. API sketch: `start()`, `cancel()`, `confirm()` (the step's action), `adjust_weight(int signed_steps)`, `update()` (each UI cycle), plus read-only state for the view (step, known weight, live reading, noise status text + colour, std dev, action enabled). The portrait controller keeps its widgets and returns to `settings_home_state()` as today; the landscape controller renders the right panel from the same state.
- **State and routing.** New `UIState::SCALE` (landscape only, like SETTINGS/PROFILES); the settings bar's Scale and Calibrate buttons switch to it (Calibrate also starts the flow) instead of today's menu page / CALIBRATION state. The jog drives the known weight through `JogAdjustController::start(dir, JogStepFn, context)`. Screensaver: `ScreenTimeoutController` allows SCALE only while no calibration runs. Auto actions, background and grind button treat SCALE like SETTINGS. `UIState::CALIBRATION` stays for portrait and the Waveshare.
- **Memory (the #19 lesson).** `landscape_page` helpers and generic styles, page styles in `scale_screen_styles.*`, `lv_label_set_text_static` for fixed texts, one event callback on the page root, `[HEAP]` lines on open/close; the page and any flow timer are freed on every exit. Target: < 3 KB internal RAM per open (measured with BLE on).

## Constraints

- Real-pixel sizes with `UI_PX` markers; landscape files under `HW_DISPLAY_NATIVE_LAYOUT`; board `#if`s only in hardware/config; text ≥ 15 px (fonts 16/24/28/32/36/48/56 present; avoid adding new font sizes); touch ≥ 44 px, − / + ≥ 76 px; no scrolling; top bar's right ~80 px free for the status icons.
- Waveshare binary: no change beyond the moved calibration logic (delta reported).
- Optional (from fullstack's #20 review, N1): if `name_keyboard_maps.cpp` is touched, move the portrait map-size `static_assert` out of the landscape-only block.

## Calls made by the designer (from the builder check)

- Landscape offers Cancel also in step 3 Settle (factor kept, calibrated flag not set, as a portrait Cancel would leave it); step 4 Done shows Finish only. Portrait keeps today's buttons.
- "OK / Noisy" on the left comes from `WeightSensor::noise_level_diagnostic()` (not the sustained diagnostic the calibration resets); weight and raw ADC refresh at 10 Hz, std dev at 1 Hz; unchanged texts are not rewritten.
- Tare and calibrate completions arrive ~100 ms later through the overlay timer; `CalibrationFlow` ignores a completion that belongs to a cancelled or restarted run (run counter), so a page closed by OTA/export cannot restart a calibration.
- `CalibrationFlow` reports the step, a noise status enum and the values; each view formats its own texts (portrait keeps "Status: …" and "Std Dev: %.4fg").
- "A calibration runs" = from Start (or the Calibrate entrance) until Finish or Cancel, steps 1–4: TARE disabled, no screensaver, noise diagnostic reset, leaving = Cancel.
- One `CalibrationFlow`, owned by `UIManager`; the jog's CALIBRATION branch and the landscape page both go through it. `UIManager` deletes the page being left before building SCALE; SCALE is added wherever SETTINGS/PROFILES are handled (grind button, state name, screensaver rule, `update`). − / + step on `LV_EVENT_SHORT_CLICKED`.

## Left to the builder

- Exact widths, fonts and spacing within the mockup's proportions.
- `CalibrationFlow`'s exact method names and how it reports state (struct snapshot vs getters), as long as both controllers render from it and keep today's texts.
- Update cadence of the live values (today's Scale page rate or the dashboard's 10 Hz), as long as unchanged texts are not rewritten.

## Verification

- Waveshare and both Guition envs build; Waveshare RAM/flash delta reported.
- Bench (Guition mock landscape, BLE on; the bench rig has no HX711, so the real env only shows the greyed bar buttons): `[HEAP]` on open/close; live weight, raw ADC and noise update; Tare works and is disabled while calibrating; Scale opens at rest, Calibrate opens at step 1; all four steps incl. noise status texts and timings; Cancel in each step; Back / screensaver at rest / leaving mid-calibration; Finish returns to rest; no scrolling.
- Portrait (Guition) calibration screen and Scale page unchanged.
