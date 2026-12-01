# Time-only mode (no load cell): plan

Ticket #8. User request (2026-11-30): "plan a time only mode, for a setup without a loadcell (choosable via settings)".

**Goal:** a grinder built without a load cell (no HX711) works as a pure time-based grinder. The user switches it on in Settings. Both boards: the Waveshare (product, internal RAM tight, flash 70.3 %) and the Guition test bench.

**Status:** plan only, decisions approved by the user. No code yet.

## 1. Decisions

| # | Topic | Decision (user) |
|---|---|---|
| D1 | Switch | A "Load cell installed" toggle in Menu → Grind Settings. Changing it asks for a restart and applies after the reboot |
| D2 | Profiles | Profiles stay as they are. Only their time target is used; weight targets stay stored, unused |
| D3 | Load-cell features | Shown greyed with the hint "needs a load cell" (not removed) |
| D4 | Guition landscape dashboard (#7) | No graph: the Profiles/Graph switcher button and the graph are removed; the middle column shows the profile list |
| D5 | Grinding screen (Waveshare, Guition portrait) | Big elapsed time ("3.2 s"), small target ("/ 5.0 s"), the arc used as a time progress ring. No weight chart |
| D6 | Logging and statistics | Sessions are still logged, marked "no load cell", without the weight time series. Tools show weights as n/a and leave these sessions out of accuracy charts. Lifetime stats count the grinds and grind time, not the weight buckets, total kg or accuracy |
| D7 | Missing load cell at boot | Detected, and a popup offers to switch to time-only mode (restart) or keep the setting. Never switches on its own. Last milestone |

Design calls (mine, not asked):
- **Start:** a time-only grind starts the motor right away, with no tare, settling or purge.
- **Timeout:** the target + 15 s motor timeout stays (`GRIND_TIMEOUT_TIME_MODE_MARGIN_SEC`).
- **PULSE:** the PULSE button stays as it is (100 ms per press).
- **Fault guard:** load-cell faults no longer block GRIND in this mode.

## 2. What the code does today (why a scale-less grinder cannot grind)

Facts from reading main 81533f2:

1. **The grind waits for a tare.** A time grind passes INITIALIZING → SETUP → TARING → TARE_CONFIRM and only starts the motor when the tare has finished and the weight is settled (`grind_controller.cpp:348-365`). Without samples the tare never finishes, and the grind ends as "Timeout: TARE".
2. **GRIND is refused silently.** `start_grind()` returns without feedback while any load-cell fault is set (`grind_controller.cpp:115-119`).
3. **Calibration screen at every boot.** An uncalibrated device boots into the CALIBRATION state every time (`main.cpp:84-95`).
4. **Permanent warning.** HX711_NOT_CONNECTED and NOT_CALIBRATED keep the warning icon on, and "Reset Diagnostics" does not clear them (`diagnostics_controller.cpp:33-69`).
5. **A missing HX711 is not flagged.** It usually shows up as `NO_DATA`: the DOUT pull-down reads as "ready" with zeros (`hx711_driver.cpp:200-245`). `NO_DATA` blocks grinding but shows no warning.
6. **Weight checks run during time grinds too.** The weight sampling task exits on a setup fault, so the heartbeat reports "Tasks: ERROR". The negative-weight failsafe and the mechanical-instability check also run in time mode (`grind_controller.cpp:551-567`, `599-622`).
7. **Wrong statistics.** Time grinds are counted into the weight buckets (≤10 g / ≤22 g / more) by measured weight (`statistics_manager.cpp:77-111`). Without a scale every grind would count as a "single" with 0 g.

## 3. Design

### 3.1 Setting, storage, restart (D1, D2)
- **Pref:**
  - Namespace `load_cell` (already holds `calibrated`), key `installed`, bool, default `true`.
  - Missing key = installed, so every existing device keeps today's behaviour.
- **Read once at boot**, in the hardware layer: `HardwareManager::has_load_cell()`. The value never changes while running; every layer asks this one accessor.
- **UI:**
  - A "Load cell installed" switch at the top of Grind Settings.
  - Changing it shows a confirmation: "Restart to apply?" with RESTART / CANCEL.
  - RESTART writes the key, closes Preferences, waits 100 ms and calls `esp_restart()`. This is the same pattern as the Guition orientation restart in #3. CANCEL flips the switch back.
- **Effective grind mode:**
  - With no load cell the effective mode is always TIME. The stored `grind_mode` key is not touched, so the user's weight-mode choice comes back when the load cell is switched on again.
  - One place decides it: `ProfileController::get_grind_mode()`, or a new `get_effective_grind_mode()`, plus `UIManager::current_mode` at boot and on every grind event.
- **Profiles:**
  - Weights stay in the profile blob unchanged. Only `time_seconds` is used.
  - The profile list rows show the time only ("5.0 s").
  - On the profile page the Weight row is greyed with "needs a load cell" (D3).
  - Long-press on the ready screen edits the time.

### 3.2 Boot and diagnostics
- **Weight task:** no weight sampling task is created without a load cell (`task_manager.cpp:151-169`). The HX711 is never touched, and the task's 4 KB internal stack is not allocated.
  - `are_tasks_healthy()` must not expect that task, so the heartbeat shows "Tasks: OK".
  - `WeightSensor` still exists as an object, but nothing samples. Code that reads weight is not reached in time-only mode (grind flow below; auto actions are skipped).
- **Calibration:** `main.cpp` does not enter the CALIBRATION state without a load cell.
- **Diagnostics:** `DiagnosticsController::update` skips the calibration, HX711-fault, noise and mechanical-instability checks without a load cell. The warning icon only shows non-load-cell warnings.

### 3.3 Grind flow without a scale
A separate path in `GrindController` for "time mode without load cell". The existing time mode with a load cell stays unchanged.

| Phase | Today (time mode) | Time-only |
|---|---|---|
| start_grind | Refused on any load-cell fault | Fault guard skipped |
| INITIALIZING | Waits for the UI ack | Same |
| SETUP | Reads the pre-tare weight, starts the log session | Starts the log session (flag "no load cell"); no weight read |
| TARING, TARE_CONFIRM | Tare, then wait for a settled weight | Skipped: motor starts at once |
| TIME_GRINDING | Time strategy, stops at the target | Same |
| FINAL_SETTLING | Waits for a settled final weight | Skipped |
| COMPLETED | Logs the final weight | Logs motor time and pulses; weights 0 + flag |
| TIME_ADDITIONAL_PULSE | 100 ms pulse | Same |

- **Weight checks off:** in time-only mode the per-loop weight read, the negative-weight failsafe and the mechanical-instability check are skipped.
- **The motor always stops**, in any of three ways:
  - the time strategy at the target;
  - the timeout at target + 15 s from grind start (unchanged; a pulse restarts the window);
  - the STOP button.
- **No purge/prime.** That path already runs in weight mode only.

### 3.4 UI (D3, D5)
Greyed means `LV_STATE_DISABLED` plus a short secondary line "needs a load cell". The objects are still built (D3), so they cost the same RAM as today.

- **Menu → Tools:** Scale, Calibrate and Tune Pulses are greyed. Motor Test still works.
- **Grind Settings:**
  - The new Load cell switch.
  - Weight/Time: Time is shown selected, and both choices are greyed.
  - The swipe mode toggle, Start on Cup / Return on Removal, and the Purging mode, amount and freshness are greyed.
  - The grind screen layout choice is greyed on the arc layout, because the chart layout needs weight.
- **Info:**
  - The scale info rows (Instant/Samples/Raw) show "—".
  - Diagnostics shows "Load cell: not installed" instead of the load-cell rows.
  - Lifetime stats show "—" for the shot buckets, total weight and accuracy, plus the new "Time-only grinds" count (3.6).
- **Automation:** `UIManager::update_auto_actions` returns at once without a load cell.
- **Grinding screen (D5):**
  - Arc layout with a big elapsed time "3.2 s", a small target "/ 5.0 s", and the arc showing elapsed / target.
  - "TARE" is never shown. The chart layout is not used.
- **Complete screen:** the ground time ("5.0 s") and, after pulses, "+2 pulses", with the OK and PULSE buttons as today. No live weight.
- **Timeout screen:** the message without a weight.

### 3.5 Guition landscape dashboard (#7, D4)
> M5 done (feature/time-only-dashboard), as below except: the Mode row is hidden in time-only mode (user decision, 2026-12-01); the idle rows are "Last" (motor time) and "Pulses" (when there were extra pulses), the grind Time row reads "3.2/5.0s".

#7 is fullstack's work: plan approved, code not merged yet, three columns of about 250/300/250 px. Time-only changes:
- **Middle column:** the Profiles/Graph switcher button and the graph are removed; it shows the profile list only.
- **Left column:** the W|T switch is greyed on T (D3); GRIND/STOP and OK + PULSE stay.
- **Right column:**
  - Idle rows: Mode ("Time only") and Last (e.g. "5.0 s +2 pulses"). The Scale and Diff rows are not shown.
  - Grinding rows: Time ("3.2 / 5.0 s"), Phase and Pulses. Weight and Flow are not shown.
- **Touch points:**
  - `dashboard_screen.cpp`: switcher and graph creation.
  - `dashboard_controller.cpp`: the live rows (`:318-371` in the #7 worktree).
  - Both grind event paths: `GrindingUIController` and `DashboardUIController::dispatch_event`.
- **Coordination:** milestone M5 runs after #7 is merged. It uses the `has_load_cell()` accessor from M1. fullstack gets the plan before M5.

### 3.6 Logging, statistics, BLE, tools (D6)
- **Session record:** `GrindSession` gets a flags byte out of the unused `reserved[3]` (`grind_logging.h:128`), bit 0 = "no load cell". The record size and layout stay the same, so old logs still parse.
- **Weights:** start/final/error weights are 0 when the flag is set. `time_error_ms` stays as today.
- **No weight time series:** no `GrindMeasurement` samples are logged without a load cell. Events (start, stop, pulse) are still logged, with times only.
- **Statistics:**
  - Without a load cell a grind counts in a new counter, "Time-only grinds" (NVS key in `stats`, at most 15 characters, e.g. `time_grinds`), plus the motor runtime and pulses as today.
  - The weight buckets, total kg and accuracy are not touched.
- **BLE:**
  - The hardware JSON reports the real `load_cell_active` (today it is always `true`, `bluetooth/manager.cpp:984`).
  - The `info` report says "Load cell: not installed (time-only mode)".
  - The session dump prints "n/a" for weights of flagged sessions.
- **Tools:**
  - `tools/ble/grinder-ble.py` stores the flag (a `load_cell` column) and NULL weights for flagged sessions.
  - The Streamlit report shows n/a and leaves these sessions out of the accuracy charts.

### 3.7 Missing load cell at boot (D7, last milestone)
- **When the popup shows:** the load cell is set to installed, and the weight task reports `NOT_CONNECTED` or `NO_DATA` after its hardware setup (about 2-3 s after boot).
- **Popup:** "No load cell found. Switch to time-only mode?" with SWITCH (restarts, D1 path) and KEEP. KEEP leaves everything as today.
- **Never switches on its own.**
- The popup also appears over the CALIBRATION screen, which an uncalibrated device enters at boot.
- **Open check for the builder:** whether `NO_DATA` alone is reliable enough. A real HX711 that has not settled yet must not trigger the popup, so validate on the bench (3.9).

### 3.8 Cost on the Waveshare
- **Flash:** a runtime setting keeps all code for both modes. Estimate +3-6 KB of flash, out of 3,072 KB (70.3 % today). The builder measures it at the end of each milestone.
- **RAM, weight mode (default):** unchanged apart from a few bytes. The greyed states only change styles, and no new objects are built at boot except the Load cell switch row (about 3 objects).
- **RAM, time-only mode:** about 4 KB more internal RAM free, because the weight task stack is not allocated. The greyed items are still built (D3), so there is no object saving. The `[HEAP] before task creation` line shows the real value.

### 3.9 Test approach
- **Guition bench, real env (`guition-jc8048w550`, not mock).** The bench has no HX711 wired, so it is a real "no load cell" setup.
  1. Load cell set to installed: today's failure modes show up as a baseline (GRIND refused, warning icon). After M6 the detection popup appears.
  2. Switch to time-only: restart, no warnings, "Tasks: OK", GRIND starts the motor at once, it stops at the target (check the motor time in the log), PULSE works, and the timeout works.
  3. Switch back: Weight mode comes back, profile weights are unchanged, and the stored grind mode is restored.
- **Guition mock env (`guition-jc8048w550-mock`):** regression check that weight mode, and time mode with a load cell, are unchanged. The mock driver always reports a working HX711.
- **Waveshare:**
  - Build every milestone and compare section sizes with main.
  - On the user's real grinder (with a load cell): weight mode unchanged; time-only switched on while the load cell is connected but ignored; then switched back.
- **Device time** is booked through the chief-of-staff ("Bench request: #8 ...").

## 4. Milestones

| M | Content | Test |
|---|---|---|
| M1 | Setting and boot: pref `load_cell/installed`, Grind Settings switch with restart confirmation, `HardwareManager::has_load_cell()`, no weight task, no calibration boot, diagnostics checks off, health check, effective mode TIME | Guition real env boots in time-only mode without warnings; switch back restores everything |
| M2 | Grind flow: time-only path (no tare/settling/final settling), fault guard skipped, weight checks off, timeout and PULSE | Grinds on the Guition real env: motor time vs target, PULSE, timeout, STOP |
| M3 | UI: greyed states (menu, Grind Settings, profile editor, info, diagnostics, stats), grinding screen time ring, complete and timeout screens | Walk all screens on the Guition in both modes; Waveshare build and size check |
| M4 | Logging, statistics, BLE, tools: session flag, no time series, time-only grind counter, BLE fields, `grinder-ble.py`, Streamlit | Export from the bench; the report shows n/a and correct counts |
| M5 | Guition landscape dashboard (#7) integration, after #7 is merged, with fullstack | Landscape on the Guition in time-only mode |
| M6 | Missing load cell detection popup | Guition real env with the switch on installed: popup, SWITCH and KEEP |

M1 to M4 can ship without M5 and M6. Each milestone is a commit after the user's OK.

## 5. Separate issues found while mapping (not part of #8)
- **NVS key too long:** `grinder_amount_g` is 16 characters, one over the 15-character NVS limit. The purge amount is probably never saved. Needs a check on the device.
- **NVS write on every pulse:** each extra PULSE re-enters COMPLETED and rewrites `last_grind_ms` to NVS (`grind_controller.cpp:760-765`).
- **Wrong key names in CLAUDE.md:** it names the purge keys `chute_mode` / `chute_amount_g`; the code uses `grinder_mode` / `grinder_amount_g`.
- **`NO_DATA` shows no warning:** it blocks grinding without any feedback. M6 covers it for time-only setups; weight-mode users get no warning either.

## 6. Left to the builder
- Exact wording of the hint and popup texts. Keep them short; the Waveshare screen is 280 px wide.
- Whether the effective-mode override lives in `ProfileController` or in a small helper next to `grind_mode_traits`. Use one place either way.
- The name of the new statistics key (15 characters at most) and whether the BLE `info` report adds a line for it.
