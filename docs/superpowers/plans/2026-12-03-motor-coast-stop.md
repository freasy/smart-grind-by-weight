# Motor Coasting Stop (#14)

**Goal:** the K6 station motor (PG42-775 on the DRI0042) no longer stops abruptly at the end of a grind or of a pulse, without weakening any safety stop. User, after the first real-motor test: "stop is very abrupt, maybe a slow stop over 200 ms".

## Decisions (user, 2026-12-03)

| Topic | Decision |
|---|---|
| Kind of stop | **Coast, then brake.** On the STM32 jig (`bench/stm32g431-motor-test/`, `stopmode pwm0`) the DRI0042 lets the motor coast at 0 % duty with the direction input kept: "pwm0 just lets the motor coast to 0 rpm, which is perfect". The brake (IN1 = IN2 = low) is what stops it abruptly. No duty ramp-down |
| Where | Every normal stop: the end of the main grind, of a time grind, of the prime run **and of every pulse** (corrections, time-mode PULSE, Tune Pulses, Motor Test). The user chose coasting pulses, knowing that Tune Pulses must be re-run and the smallest dose gets larger |
| STOP button | Coasts too (user, 2026-12-04, after the first real time grind: "when you hit the 'stop' button, it hard stops, it should coast as well"). The screen returns to ready at once; the motor runs out and the brake follows after the coast time |
| Automatic safety stops | Unchanged, brake at once: timeout, "no flow" stall guard, negative-weight failsafe, the grind task's error stop, the Motor Test's time limit, boot and reset |
| Coast time | The unloaded motor runs out for more than 1 s (user). The brake follows 2000 ms after a normal stop; set on the device |
| Boards | Guition only. The Waveshare relay build cannot get it (a relay that opens lets the motor coast anyway) |

## Design

- **Setting:** `HW_MOTOR_STOP_COAST_MS` (`src/config/hardware.h`): how long the motor coasts before the brake comes on. Default 0 = brake at once. Guition: 2000. A compile-time check refuses it without the H-bridge pins.
- **`Grinder`:** `coast_stop()` next to `stop()`. Under `motor_lock_` it ends a running soft start, sets the duty to 0, leaves IN1 high and arms a one-shot `esp_timer`; its callback sets the bridge to brake only if that coast's deadline has passed and nothing started or braked the motor in between (the same deadline rule as the pulse timer, so a late callback cannot brake a later run). `stop()` brakes at once and ends a coast. `start()` and `start_pulse()` end a coast and start normally. `is_grinding()` is false from `coast_stop()` on, as after a relay switch-off. With `HW_MOTOR_STOP_COAST_MS` 0, `coast_stop()` is `stop()`.
- **Pulses:** the pulse timer ends a pulse with the coast instead of the brake.
- **Callers of `coast_stop()`:** the end of the predictive phase (`WeightGrindStrategy`), the end of a time grind (`TimeGrindStrategy`), the end of the prime run (`GrindController`, PRIME), and the user's STOP (`GrindController::stop_grind()`, reached only from the grind button: STOP during a grind, cancel in the purge popup). Every other caller keeps `stop()`. A STOP while the motor already coasts restarts the coast time; a new grind within it starts normally.
- **Why the brake still follows:** with IN1 = IN2 = low the motor cannot run even if the PWM line were stuck high; at rest the bridge is back in that state, as after boot.
- **Stop prediction:** unchanged. It stops the main grind early by `grind_latency_ms × HW_MOTOR_LATENCY_TO_COAST_RATIO × flow rate`, which was written for motors that coast after switch-off. The Guition keeps the ratio 1.0; the first weight grinds on the K6 give the real value (too high costs a correction pulse, too low overshoots).
- **Settling waits:** unchanged. After a stop the phases wait for the scale to settle (`check_settling_complete`), which also covers grounds that still fall while the burrs run out. A fixed wait of the coast time would add 2 s to every correction pulse.
- **Tune Pulses:** coasting pulses respond differently from braked ones, so `HW_MOTOR_DRIVE_ID` becomes 2 on the Guition: the stored latency is reset at the next boot and Tune Pulses must be run again.

## Wiring check build

`DEBUG_MOTOR_PIN_IDENTIFY=1` (debug flag, off by default) makes a build for hand-wired motor lines: the motor is never driven, and PWM, IN1 and IN2 send 1, 2 and 3 slow pulses in turn while the other two stay low. The user soldered the three lines to the SD-socket contacts (no breakout), built the harness for the DRI0042 and confirmed each line at the harness by its pulse count. That also settled the SD-slot pin table: GPIO11 is CMD/MOSI (contact 3), GPIO13 is DAT0/MISO (contact 7).

## Verification

- Waveshare and both Guition envs build. Waveshare: +268 bytes flash, +16 bytes RAM, same behaviour (coast time 0). With the wiring check flag off, its code is compiled out (binary sizes unchanged).
- Guition, wiring check build: pulse cycle in the serial log; the user confirmed all three lines at the driver harness with a multimeter.
- Guition with the DRI0042 and the PG42-775 at 24 V (user, 2026-12-03): the motor stays still while the board boots and resets, "starts slow, stops slow. Perfect score." Boot log: `stop: coast 2000 ms, then brake`, all tasks healthy.
- **Not measured:** the motor lines on the logic analyzer through boot, reset and flashing (skipped by the user's choice; the motor standing still at boot and reset with 24 V on is the evidence there is).
- **Pending:** weight mode on the K6 (no HX711 is wired on the Guition yet, it runs in time-only mode): overshoot and pulse count over at least 10 grinds, the coast ratio from the grind logs, Tune Pulses re-run; whether the brake after 2000 ms ever catches a motor that still turns.
