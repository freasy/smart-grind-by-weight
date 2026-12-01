# Plan: Guition landscape dashboard (ticket #7)

Status: **approved 2026-11-30 (all recommended options)** · Branch `feature/guition-landscape-dashboard` (worktree `.worktrees/guition-landscape`, from `feature/guition-native-ui` c150e2f)

User request: *"left to right: selected profile, value (5s or 9g) | switcher: profile selection, current grind graph | live data and settings button"*

## Mockups (800x480, landscape)

Idle (READY):
```
+----------------------+--------------------------------+----------------------+
|  DOUBLE              | [ Profiles ]   Graph           |  Scale     0.0 g     |
|                      |  ------------------------------|  Mode      Weight    |
|      18.0g           |   SINGLE           9.0g        |  Last      18.03 g   |
|                      | > DOUBLE          18.0g        |            (+0.03)   |
|  [ W | T ]           |   CUSTOM          21.5g        |                      |
|                      |   MOKA 4          21.2g        |                      |
|  [     GRIND  >  ]   |   ...                          |  [ (gear) Settings ] |
+----------------------+--------------------------------+----------------------+
     ~250 px                      ~300 px                      ~250 px
```

Grinding:
```
+----------------------+--------------------------------+----------------------+
|  DOUBLE              |   Profiles   [ Graph ]         |  Weight   12.4 g     |
|                      |   g ^            ___---        |  Flow     1.6 g/s    |
|      18.0g           |     |       __---              |  Time     7.8 s      |
|   (target)           |     |   _--                    |  Phase    Predictive |
|                      |     |__/____________ t         |  Pulses   0          |
|  [     STOP  []  ]   |                                |  [ (gear) Settings ] |
+----------------------+--------------------------------+----------------------+
```

Completed (time mode): the GRIND button becomes `[ OK ]` + `[ PULSE ]`; weight mode: `[ OK ]`.

## Decisions for the user (recommendation first)

1. **Middle switcher:** a two-segment control at the top of the middle column (`Profiles | Graph`), tap to switch. **Auto-switch to Graph when a grind starts**, and back to Profiles when the grind is acknowledged (back to READY). No swipe (swipes are what is slow on this panel).
2. **Right column:** idle = live scale weight, grind mode, last grind result; grinding = live weight, flow rate, elapsed time, phase, pulse count. Settings button at the bottom (opens the menu, which keeps its current layout).
3. **Controls and popups:** GRIND/STOP (and OK + PULSE after a time-mode grind) at the bottom of the **left** column, under the target. Purge confirmation and timeout/error messages stay full-screen as today (rare, safety-relevant). Editing: **long-press the target value** opens the existing edit screen (as today); a **W | T** toggle in the left column switches weight/time mode.
4. **Portrait** stays exactly as #3 left it (the dashboard is landscape only).

## Architecture (decision 6)

- New `LandscapeDashboardScreen` (src/ui/screens/) + `DashboardUIController` (src/ui/controllers/), created only when the display is landscape on a native-layout board (`UI_IS_LANDSCAPE()`); portrait and the Waveshare keep today's ready/grinding screens. The switch happens in `UIManager` in one place (which screen set is active), not as scattered `#if`s.
- Reuse: the chart code of `GrindingScreenChart` (series, axis scaling, time prediction) gets an optional parent container so the same class draws into the middle column; profile list rows reuse the profile data from `ProfileController` (same as the ready tabs). `GrindingUIController` keeps driving the grind through the existing `IGrindingScreen` calls; the dashboard implements that interface, so grind events need no second code path.
- States: READY and GRINDING/GRIND_COMPLETE/GRIND_TIMEOUT all show the dashboard (no screen switch at grind start = no full redraw); EDIT, MENU, CONFIRM, PURGE_CONFIRM, CALIBRATION etc. stay full-screen.
- Performance: during a grind only the graph area (~300x380 px) and a few labels change. The panel drew ~3-5 *full* redraws/s; a graph-sized redraw is about a third of that, so ~10+ updates/s are expected; the chart update rate is capped (e.g. 10 Hz) and labels update only on change. Measured on the bench before submit; no lines/tearing is an acceptance criterion.
- Memory: the dashboard replaces the ready tabview and the arc screen in landscape (they are not created), so object count stays about the same; LVGL objects live in PSRAM on the Guition.

## Milestones (commit after your OK on each)
1. Dashboard screen + controller (left/middle/right), profile list in the middle, settings button, READY only.
2. Grinding: graph + live data in place, GRIND/STOP/OK/PULSE, auto-switch, popups.
3. Bench tuning (update rates, look), docs, Waveshare identity proof, submit.

## Outcome (2026-12-01)

- Built as planned: dashboard screen + controller, grind buttons moved into the left column, chart embedded in the Graph tab, auto-switch to Graph at grind start and back to Profiles on READY.
- Bench findings fixed: the grind clock counted taring and settling (now starts with the motor, capped at the target in time mode); chart redraws at grind-sample rate stalled the UI and dropped events (now ~10 redraws/s, ~120 points, rows at 10 Hz). Remaining lines and a 2-px wrap were the #3 copy-back issue, fixed there.
- Architecture as built: not an `IGrindingScreen` as first planned, but a chained grind-event dispatcher (`DashboardUIController::dispatch_event` runs after `GrindingUIController`, which still drives every grind) plus the grind chart embedded from `GrindingScreen` (`embed_chart()`).
- Prepared for the time-only mode (#8): `show_scale_data_` (a constant `true` for now) hides graph, tab switch and weight rows; #8 M5 wires it to the load-cell setting.
