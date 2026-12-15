# STM32G431 Load Cell Test

**Goal:** find out whether the K6 station's new load cell (Mavin NA6, 1 kg) and its HX711 board are good enough for grind-by-weight, before they go into the station. Bench: WeAct STM32G431 core board (the one from the [motor test jig](2026-12-03-stm32g431-motor-test.md)), reference weights and a precision scale.

Result: `bench/stm32g431-loadcell-test/` (standalone PlatformIO project; wiring, commands and test sequence in its README).

## Decisions (user, 2026-12-15)

| Topic | Decision |
|---|---|
| Approach | A project of its own beside the motor jig. Rejected: the commands in the motor firmware (allows a noise test with the motor running, but there any key press brakes the motor); the grinder firmware on the Guition (no noise or sensitivity figures, needs the cell in the station) |
| Functions | Tare (also KEY), calibrate with any known weight, live display, check with a second weight, noise against the grinder's limit, wiring status |
| Cell capacity | 1 kg |
| Left out | Storing the calibration, a drift/creep run |

## What decides whether the cell fits

The grinder treats the scale as settled when the standard deviation is at most 0.010 g (`GRIND_SCALE_SETTLING_TOLERANCE_G`). The HX711 datasheet gives 50 nV rms input noise at gain 128 and 10 SPS. At 3.3 V that is 33 counts, so for a 1 kg cell (calculated, not measured):

| Rated output | Counts per gram | Noise |
|---|---|---|
| 1.0 mV/V | 2147 | 0.015 g, above the limit |
| 1.5 mV/V | 3221 | 0.010 g, at the limit |
| 2.0 mV/V | 4295 | 0.008 g |

The datasheet of the cell lists all three outputs, so calibration shows which one this cell has, and `noise` measures the rest.

## Design

- **Pins:** HX711 DT → PB11, SCK → PB10, supply 3V3 as on the station. Next to 3V3 and GND on the short board's header, not used by the ROM bootloader, the LED, the USB-C solder bridges or the motor driver. 5 V supply is ruled out: DT would put 5 V on PB11.
- **Shared with the motor jig by reference, not copied:** `rom_bootloader`, `system_clock.cpp`, `watchdog`, `board_pins.h` (LED, KEY) and `flash.py`. Same USB id and `dfu` command, so either firmware can be replaced by the other without BOOT0.
- **`hx711`:** non-blocking; interrupts are off only while SCK is high (above 60 µs the chip powers down). A line that stays high means no data, one that stays low after 25 clocks means no real HX711 answer.
- **`loadcell_core` (host-tested):** 24-bit decoding, statistics, calibration, mV/V, command parser with decimals (point or comma).
- **Units:** the factor is (reading − zero) / grams, as in `WeightSensor::calibrate()`, so it can be compared with the grinder's. mV/V does not depend on the supply, because the cell and the ADC share it.
- **Measurements:** 0.5 s wait, then 2 s (noise: 10 s) of readings. Tare, calibration and check are refused when the readings spread by more than 1000 counts, when the input is saturated or when the data stops.

## Tasks

1. Host tests for `loadcell_core`, then the library.
2. `hx711`, `console`, `main`; build without warnings.
3. README, `docs/DEVELOPMENT.md`, `CLAUDE.md`.
4. On the board: flash, `status` with and without the HX711, then the README's test sequence with the cell.

## State (2026-12-15)

- Tasks 1 to 3 are done: 16 host tests pass, the firmware builds without warnings, and the console and HX711 code was run on a PC against a simulated HX711 (noise, moving weight, overload, open wire, missing SCK, missing HX711, 80 SPS).
- On the board: flashed twice over USB without a button, `status` reports the missing HX711 correctly.
- **No cell readings with this firmware.** The HX711 and the cell are soldered to the Guition, and the user decided to do the checks on its Scale page ("No, use the screen").
- First result from there (build 48, cell not mounted): 4671.88 counts/g with 126.1 g, which is 2.18 mV/V at 1 kg, so this cell is the 2.0 mV/V version; noise at rest 0.010 g or less. Calculated HX711 noise for that factor: 0.007 g.
- Open, on the Scale page: the exact noise value (mounted, motor driver powered), linearity with several weights, off-centre load.
