# Motor Soft Start (#14)

**Goal:** start the K6 station's DC gear motor (Aslong PG42-775, 24 V, ~14 A at start) through a DFRobot DRI0042 H-bridge so that the inrush stays within the Mean Well LRS-150-24 supply (6.5 A, hiccup on overload), without changing grind-by-weight, pulses, time mode or the latency model. Stop stays immediate (a brake).

## Decisions (user, 2026-12-01)

| Topic | Decision |
|---|---|
| Driver | DFRobot DRI0042 H-bridge (replaces the XY-MOS module): PWM + IN1 + IN2, 3 wires so reverse stays possible later |
| Pins (Guition) | PWM = GPIO12 (SD CLK), IN1 = GPIO11 (SD CMD), IN2 = GPIO13 (SD DAT0), via a micro-SD breakout; HX711 stays on P4 17/18 |
| Code | One LEDC driver on both boards, ramp per board: Waveshare 0 = plain on/off on its relay pin (unchanged behaviour), Guition on |
| PWM frequency | 10 kHz |
| Pulses | Every start ramps (grind, correction pulses, time-mode PULSE, Motor Test, Tune Pulses); build switch `HW_MOTOR_SOFT_START_PULSES 0` to try pulses at full duty with the real motor |
| Braking vs latency | Stored Tune Pulses latency resets when the motor drive changes (`HW_MOTOR_DRIVE_ID`); the coast ratio is a board setting (`HW_MOTOR_LATENCY_TO_COAST_RATIO`), tuned on the real motor |
| Stall guard | (a) weight mode: "Err: no flow" when the cup gains too little after the predictive start; (b) NVS flag from grind start to end, so a restart mid-grind shows a notice at the next boot |

## Design

- **Pins and reset safety (measured on the Guition):** GPIO10, 11, 13 and 18 have external pull-ups, GPIO12 and 17 none. PWM is on GPIO12; the DRI0042 pulls its PWM input low, so the motor cannot run while the board boots, resets or is flashed. IN1/IN2 sit high/high during reset, the driver's idle state. GPIO19/20 are the touch I2C bus. GPIO18's pull-up suggests it is the GT911 INT line (relevant for the HX711 later).
- **H-bridge use:** start = IN1 high, IN2 low, then the duty. Stop = IN1 = IN2 = low (brake) and duty 0. IN2 stays low (forward only; reverse needs a brake of >0.1 s first, per DFRobot).
- **Flyback:** inferred, not stated by DFRobot: the H-bridge's MOSFET body diodes carry the motor's turn-off current, so no extra diode is needed. Braking shorts the motor through the low side, so its energy is burnt in the motor and the bridge, not fed back into the 24 V rail; only the small winding energy at turn-off returns to the supply's output capacitors.
- **LEDC, not MCPWM:** one PWM channel is enough; MCPWM is for complementary outputs and dead time. The channel is fixed (`HW_MOTOR_LEDC_CHANNEL` 7) and registered through Arduino's `ledcAttachChannel`, so the backlight's automatic channel never takes it.
- **Ramp:** linear from 40 % to 100 % duty, done in software: a periodic `esp_timer` raises the 10-bit duty one count every 487 µs (615 steps, 300 ms) with `ledc_set_duty`/`ledc_update_duty`. Start, every step and stop change the duty under one spinlock, and a step only writes while the motor is on, so a late step cannot restart a stopped motor. (The IDF hardware fade started from the old duty instead of 40 % in about half the starts on the bench, so it is not used.)
- **Frequency:** 10 kHz (user choice). PWM only runs during the ramp; at 100 % the output is a constant high. 1 % duty = 1 µs, well above the DRI0042's 200 ns minimum pulse. Its maximum frequency is not published; the edges get checked on the scope with the motor.
- **Current:** with the bridge's slow decay, the supply mainly delivers while the output is on: roughly duty² × 14 A at standstill, ~2.2 A at 40 %. Back-EMF lowers it as the motor speeds up. Ramp time and start duty get tuned with the current measured on the real motor.
- **Pulses:** a one-shot `esp_timer` ends a pulse; `is_pulse_complete()` reads the timer's flag, not the pin (a `digitalRead()` of a PWM pin would read low mid-ramp). The time-mode PULSE now starts the motor before it enters TIME_ADDITIONAL_PULSE: it runs on the UI task, and in the old order the grind task could poll `is_pulse_complete()` before the pulse existed and report it complete after 6-10 ms (seen on the bench and on the old RMT build). Fixed for both boards.
- **Latency model:** the ramp and the braking stop change the motor's response: the stored latency resets on a drive change, and Tune Pulses must run again. Short pulses run inside the ramp and deliver less than predicted (a few more corrections). The ramp must end before `HW_GRINDER_SETTLING_TIME_MS` (500 ms; compile-time check). Time mode counts from motor start, ramp included.
- **No-flow guard:** a gain of at least 0.3 g within 5 s of the predictive start; a gain, not the 0.5 g/s flow threshold, so slow grinders (a K6 at 90 rpm may stay below 0.5 g/s) never trip it.
- **Interrupted grind:** pref `grind_running` set in `start_grind`, cleared on COMPLETED, TIMEOUT or IDLE (one NVS write each). A set flag at boot shows "INTERRUPTED" once on the ready screen. Motor Test and Tune Pulses are not covered (no per-pulse NVS writes).

## Verification

- Waveshare and both Guition envs build; Waveshare RAM/flash delta reported.
- Bench, logic analyzer on the PWM signal (test build `-DHW_MOTOR_RELAY_PIN=17`, time-only mode): 10 kHz, 40 % → 100 % in ~300 ms, constant high after, immediate low on STOP, two 100 ms PULSEs, 1 s Motor Test.
- Mock weight grind unchanged; a reset during a grind shows the notice at the next boot.
- **Pending (parts not here):** IN1/IN2 on the micro-SD breakout, the real-motor test with the supply current measured during the ramp, tuning of ramp time, start duty, coast ratio and whether pulses need the ramp.
