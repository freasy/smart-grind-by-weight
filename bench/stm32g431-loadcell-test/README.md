# STM32G431 Load Cell Test

Bench firmware for a [WeAct STM32G431 core board](https://github.com/WeActStudio/WeActStudio.STM32G431CoreBoard) with an HX711 board and the K6 station's load cell (Mavin NA6, 1 kg). It tares, calibrates and weighs from a serial console, and tells whether the cell is accurate and quiet enough for the grinder firmware, before it goes into the station.

**State (2026-12-15):** the firmware runs on the board, but no load cell readings have been taken with it yet. The station's cell was connected to the Guition and calibrated there instead; this test is kept for tracing noise: it shows whether the cell and the HX711 or the station is the cause.

It is a standalone PlatformIO project; the grinder firmware does not use it. The board support files and `flash.py` come from the [motor test jig](../stm32g431-motor-test/README.md) next door, so that directory must be there too.

## Wiring

| HX711 board | STM32 board |
|---|---|
| VCC | **3V3** |
| GND | **G** |
| DT (DOUT) | **B11** (PB11) |
| SCK | **B10** (PB10) |

| Load cell | HX711 board |
|---|---|
| red | E+ |
| black | E− |
| white | A− |
| green | A+ |
| yellow (shield) | GND |

- **Take the HX711 off the Guition first:** on the station it is wired to SCK 17, DOUT 18, 3V3 and GND. All four wires must be off there before it goes to this board.
- **Do not power the HX711 from 5 V:** its DT pin would put 5 V on B11. 3.3 V is also what the station uses.
- Red, black, white and green are from the Mavin NA6 datasheet. Other makers differ.
- **Check the yellow wire with a multimeter first:** it must have no contact to the other four. Connect it at the HX711 board only. Left open, it can raise the noise.
- On the short board 3V3, G, B10 and B11 are together at one end of a header; on the long board go by the print.
- The motor driver's pins (B5, B7, B9) are not used. If the DRI0042 is still connected, switch its 24 V off.
- The arrow on the cell points in the direction of the load. One end is screwed down, the other carries the platform, and nothing else may touch the cell.

## Build, Flash, Monitor

Run PlatformIO from this directory (`pio` is `~/.platformio/penv/bin/pio`):

```bash
pio run                # build
pio run -t upload      # flash over USB DFU
pio device monitor     # serial console
pio test -e native     # host tests: scale arithmetic, command parser
```

If the board runs this firmware or the motor jig's, the upload needs no button. Otherwise hold BOOT0, tap NRST, release BOOT0, then start the upload. To go back to the motor jig, run `pio run -t upload` in its directory.

## Console

Type a command and press Enter. Any input ends `live` or a running measurement. Weights take a point or a comma (`199.98`, `199,98`).

| Command | Effect |
|---|---|
| `status` | wiring check, readings per second, zero and factor |
| `tare` or KEY button | set the zero (2 s). KEY during `live`: the display goes on afterwards |
| `cal <g>` | calibrate with a known weight, 10–1000 g (2 s) |
| `live` | running weight display |
| `check <g>` | compare a known weight, 0–1000 g (2 s) |
| `noise` | spread of the readings over 10 s |
| `factor <counts/g>` | use a known calibration factor |
| `help`, `dfu` | command list; reboot into the USB bootloader |

The calibration is not stored: after a reset or power cycle run `tare` and `cal` again, or enter the factor. The LED blinks while the HX711 delivers readings.

## Test Sequence

1. **Wiring:** `status` with nothing on the cell. It must show about 10 readings/s. A bare cell reads within ±0.0200 mV/V; a platform adds to that.
2. **Let it warm up** for some minutes, then `tare`.
3. **Calibrate:** weigh something of 200–500 g on the precision scale, put it on, `cal 312.46`. The firmware shows the factor and the cell's rated output. It should fit one of the datasheet's versions (1.0, 1.5 or 2.0 mV/V).
4. **Zero:** take the weight off, `check 0`.
5. **Linearity:** `check` with other weights, for example 20, 50, 100 and 500 g. The limit is the datasheet's 0.02 % of the capacity, 0.2 g. Near the range of a coffee dose it should be much better.
6. **Off-centre load:** `check` the same weight at the front, back, left and right of the platform.
7. **Noise:** `noise` with the cup or a weight on, without touching the table.

## Reading the Results

- **Noise decides whether the cell suits the grinder.** The grinder firmware treats the scale as settled at a standard deviation of 0.010 g or less (`GRIND_SCALE_SETTLING_TOLERANCE_G`); above that it settles late or times out. Calculated from the HX711's datasheet noise (50 nV at 3.3 V supply), a 1 kg cell gets 0.015 g with 1.0 mV/V, 0.010 g with 1.5 mV/V and 0.008 g with 2.0 mV/V.
- **The factor** has the same definition and sign as the grinder's calibration factor, but the station still needs its own calibration after assembly.
- **A negative factor** means A+ and A− are swapped or the cell is upside down. It still weighs correctly.

| Message | Cause |
|---|---|
| no data, DT stays high | no supply, or DT not connected |
| DT stays low | SCK not connected, or DT shorted to GND |
| input out of range | a load cell wire is open or swapped |
| too fast for the grinder firmware | the board's RATE pin is high (80 readings/s); tie it to GND |
| not at rest | the weight was still moving or swinging; repeat |
