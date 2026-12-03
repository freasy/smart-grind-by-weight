# STM32G431 Motor Test Jig

Bench firmware for a [WeAct STM32G431 core board](https://github.com/WeActStudio/WeActStudio.STM32G431CoreBoard) that drives the K6 station motor (Aslong PG42-775, 24 V) through the [DFRobot DRI0042](https://wiki.dfrobot.com/dri0042/) H-bridge, without the Guition board. It runs the grinder firmware's drive sequence (`src/hardware/grinder.cpp`): IN1 high / IN2 low, PWM duty 40 % → 100 % in 300 ms at 10 kHz. Its default stop is the brake; the Guition firmware's normal stop, coast and then brake, is `stopmode pwm0` with `stoptime 2000` here. The ramp values can be changed from a serial console, to find the ones the real motor and power supply need.

It is a standalone PlatformIO project; the grinder firmware does not use it.

## Wiring

| DRI0042 | STM32 board | Role |
|---|---|---|
| 4 `PWM` | **B7** (PB7, TIM4_CH2) | speed, PWM |
| 5 `IN1` | **B9** (PB9) | high = forward |
| 6 `IN2` | **B5** (PB5) | high = reverse |
| 7 `COM` | **G** (GND) | logic ground |
| 3 `5VO` | not connected | do not feed the STM32 from it while USB is plugged in |
| 1 `9-36V`, 2 `PGND` | power supply +24 V (through the fuse), −V | |
| 8 `OUT2`, 9 `OUT1` | motor | swap the two if "forward" turns the wrong way |

- Long board: B5, B7, B9 and G are at the end of the bottom row, away from USB. Short board: the last three columns of the bottom header.
- The pins exist on all four board variants (CBU6/CBT6, short/long), are 5 V tolerant and are high impedance while the MCU is in reset or being flashed. The DRI0042 pulls its `PWM` input low by itself, so the motor stays off then. DFRobot does not say what floating `IN1`/`IN2` do; with `PWM` low it does not matter. A 10 kΩ resistor from `PWM` to GND is an optional extra.
- Pins ruled out: B4/B6/A9/A10 (solder bridges to the USB-C CC lines), B2 (VBUS sense), A2/A3, A4–A7, A9/A10, B12–B15, C4, C10/C11 (used by the ROM bootloader while flashing), C6 and A8 (user LED, depending on the board), A11/A12 (USB), A13/A14 (SWD).
- The underside of the DRI0042 is a large conducting area: insulate it.

## Build, Flash, Monitor

Run PlatformIO from this directory (`pio` is `~/.platformio/penv/bin/pio`, or `python3 -m platformio` in the project's venv):

```bash
pio run                # build
pio run -t upload      # flash over USB DFU
pio device monitor     # serial console
pio test -e native     # host tests: ramp arithmetic, command parser
```

Flashing goes over USB DFU, through `flash.py` (the upload target calls it):
- **The board already runs this firmware:** nothing to press. The script sends the `dfu` console command, the board restarts in its ROM bootloader (USB id `0483:df11`), is flashed and comes back.
- **First time, or the firmware does not answer:** hold BOOT0, tap NRST, release BOOT0, then start the upload.

The firmware shows up as a serial port (`0483:5740`, Linux `/dev/ttyACM0`, macOS `/dev/cu.usbmodem*`). Use a terminal program (PlatformIO's monitor, picocom, screen): the firmware only writes to a terminal that asserts DTR, and a port left in the shell's line mode (`cat /dev/ttyACM0`) echoes the jig's output back to it as input.

## Console

Type a command and press Enter. **Any input brakes a running motor first.**

| Command | Effect | Range (default) |
|---|---|---|
| `run` | soft start, then hold until `stop` or the run limit | |
| `stop` | brake: IN1 = IN2 = low, duty 0 | |
| `pulse <ms>` | run for that long, then stop as `stopmode` says | 5–10000 |
| `start <%>` | duty at the start of the ramp | 0–100 (40) |
| `end <%>` | duty after the ramp | 1–100 (100) |
| `ramp <ms>` | ramp time, 0 = none | 0–5000 (300) |
| `freq <Hz>` | PWM frequency | 1000–25000 (10000) |
| `limit <s>` | longest run | 1–120 (10) |
| `dir fwd\|rev` | direction of the next start | (fwd) |
| `softpulse 0\|1` | pulses use the ramp (1) or start at the end duty (0) | (1) |
| `stopmode brake\|ramp\|pwm0` | how a pulse or the run limit ends (see [Comparing Stops](#comparing-stops)) | (brake) |
| `stoptime <ms>` | length of the ramp-down or PWM-0 phase | 0–2000 (200) |
| `defaults` | back to the start values: the grinder firmware's ramp, brake at the stop | |
| `status` | settings and state | |
| `dfu` | reboot into the USB bootloader | |

The **KEY** button starts a run with the current settings and stops a running motor (brake). Settings are not stored; every boot starts with the defaults.

Every start and stop is logged with the time since boot, to match against scope or supply readings:

```
[   1.994] run fwd (limit 1 s): 40 % -> 100 % in 300 ms, PWM 10000 Hz
[   2.294] ramp done
[   2.994] stop (run limit), motor was on for 1000.0 ms; at stop: IN1=1 IN2=0, duty 100 %
```

`at stop` is what the DRI0042 was given just before the brake: IN1 and IN2 read back from the pins, the duty from the timer. `status` shows the same read-back for the stopped state (all 0). If the log says IN1=1 and duty 100 % but the motor did not turn, look at the wiring, the driver and its supply.

LED: a short flash every second = idle, lit = motor on, fast blinking = fault (`status` says which).

## Comparing Stops

A run that ends by itself (end of a `pulse`, run limit) stops the way `stopmode` says:

| `stopmode` | What the pins do | 
|---|---|
| `brake` | IN1 = IN2 = low at once. The grinder firmware's safety stop. |
| `ramp` | The duty ramps from its current value to 0 over `stoptime`, direction inputs unchanged; then the brake. |
| `pwm0` | The duty goes to 0 at once, direction inputs unchanged, for `stoptime`; then the brake. The DRI0042 switches its outputs off at 0 % duty, so the motor coasts (found with this mode on the PG42-775: more than 1 s unloaded). The Guition firmware ends a grind and a pulse this way (`HW_MOTOR_STOP_COAST_MS`). |

A stop from the console (any input) or the KEY button always brakes at once, also in the middle of a soft stop.

```
[  12.345] pulse 2000 ms fwd: 40 % -> 100 % in 300 ms, PWM 10000 Hz; stop: duty ramps to 0 % in 200 ms, then brake
[  12.645] ramp done
[  14.345] soft stop begins: duty 100 % -> 0 %
[  14.545] stop (pulse done), motor was on for 2000.0 ms + 200.0 ms soft stop; at stop: IN1=1 IN2=0, duty 100 %
```

To compare, run the same pulse in each mode (`pulse 2000` after `stopmode brake`, `stopmode ramp`, `stopmode pwm0`) and note the feel and noise of the stop and how far a mark on the output shaft travels after the stop begins. At 88 rpm a 200 ms ramp-down that the motor follows adds about 0.15 turns (roughly 50°).

**Watch the 24 V rail on the first ramp-downs.** While the duty falls, a motor that still turns faster than the duty allows works as a generator, and its current can flow back into the supply and raise the voltage. It is most likely with the motor unloaded; whether it happens at all depends on how the DRI0042 switches, which DFRobot does not document. Start with a reduced speed (`end 50`) and a meter or scope on the supply. The DRI0042 is rated for 36 V (limit 40 V); the LRS-150-24 switches off at an output of about 29–34 V and then needs a power cycle.

## Safety Behaviour

- At boot the bridge inputs go low (brake) before the PWM pin is set up; the motor only starts on `run`, `pulse` or KEY.
- The ramps, the end of a pulse, the run limit and the KEY stop run in the PWM timer's interrupt (one step per PWM period). They do not depend on the main loop or on USB.
- A stop from the console or the KEY button is always an immediate brake, whatever `stopmode` says.
- Unknown or malformed commands never start the motor.
- A start in the other direction is refused until the motor has been braked for 500 ms (DFRobot asks for more than 100 ms).
- A watchdog (2 s) resets a hung firmware; in reset the pins are high impedance and the motor stops. Checked by hanging the main loop during a run: reset 2.0 s later, back with all outputs low.
- If the PWM timer or the watchdog cannot be set up, every start is refused.
- Not included: current measurement (the DRI0042 has no sense output), speed measurement, closed-loop control. Read the supply current on the bench supply or with a clamp.

## Suggested First Run

1. Without motor power: `run`, `stop`, `pulse 100`. The LED and the log must follow; a scope on B7 shows the ramp.
2. Motor on the bench, not on the grinder: `limit 3`, `start 20`, `end 40`, `run`. Check the direction; swap OUT1/OUT2 if it is wrong.
3. `defaults`, `run`: watch whether the supply holds 24 V through the ramp. If it dips or hiccups, lower `start` or lengthen `ramp`.
4. Carry the values that work into `src/config/boards/guition_jc8048w550.h` (`HW_MOTOR_SOFT_START_DUTY_PERCENT`, `HW_MOTOR_SOFT_START_MS`, `HW_MOTOR_PWM_FREQ_HZ`, `HW_MOTOR_STOP_COAST_MS`).

## Notes

- The clock runs from the internal oscillators (170 MHz from HSI16, USB from HSI48 trimmed to the USB host); the board's crystal is not used. PWM frequency and times are accurate to about 1 %.
- The firmware is built for the QFN chip (`genericSTM32G431CB`) and also runs on the LQFP board: it only uses pins both have, and picks the LED pin (PC6 or PA8) from the chip's package code.
