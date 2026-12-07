# K6 grinder station: printable parts

The printed parts of the motorised KINGrinder K6 station that this fork's firmware runs (see the [main README](../../README.md#-this-fork-the-k6-grinder-station)). All files are STL in millimetres.

> **Licence: [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/)**: attribution, non-commercial, share alike. See [Licence and credits](#licence-and-credits) below. The firmware in this repository has its own licence.

> **⚠️ Work in progress:**
> - The design is not final: parts may still change (the bean funnel is being redesigned), and there are no assembly instructions yet.
> - The scale parts are untested, because the load cell is still in the mail.

## Parts

| File | Part | Notes |
|---|---|---|
| `body/main-body-1.stl`, `body/main-body-2.stl` | The column, split in two halves | The halves join with a stepped joint and 4 dowel pins (holes 8.0 mm, 15 mm deep in each half). The back cover's 4 side screws hold them together. |
| `body/clamp.stl`, `body/knob12.stl` | Clamp and knob that hold the K6 | To take the grinder out: clamp off, cup out, lower the grinder ~25 mm, pull it forward. |
| `01_top-bracket-42GP.stl` | Motor bracket on top of the column | For a 42 mm planetary gear motor (PG42-775 / 42GP-775): 4× M4×12 from below. |
| `05_cable-duct.stl`, `06_cable-duct-lid.stl` | Cable duct and its lid | |
| `07_psu-tray.stl` | Tray for the Mean Well LRS-150-24 supply | |
| `08_column-back-cover.stl` | Back cover of the column | Holds the C14 power inlet (fuse and switch) with 2× M4×12 in printed bosses. It has an eight-sided 50 mm opening behind the DRI0042 driver: the driver board closes the enclosure there, so never plug in mains with the board removed. |
| `12_bean-funnel.stl` | Bean funnel on the K6 rim | **v1, being redesigned:** it does not hold on the rim yet. ~57 cm³, no supports. |
| `pins/13_dowel-pins_*.stl` | Dowel pins for the body joint | See [Dowel pins](#dowel-pins). |
| `scale/09_scale-base.stl` | Scale base | For a Mavin NA6 load cell (70 × 15 × 22 mm, 4× M3, 7 mm hole pitch). |
| `scale/10_scale-cup-holder.stl` | Cup holder on the load cell | |
| `scale/11_lv-carrier.stl` | Holder for the HX711 board | |
| `screen-landscape/02_screen-mount-landscape.stl` | Screen mount | For the Guition JC8048W550 5" display in landscape. Its mounting holes are 129.5 × 75 mm centre to centre (measured). |
| `screen-landscape/03_screen-bezel-landscape.stl` | Screen bezel | |
| `screen-landscape/04a_screen-back-cover-landscape-center.stl` | Screen back cover, centre | |
| `screen-landscape/04b_screen-back-cover-landscape-side_print-2x.stl` | Screen back cover, side | Print 2×. |

## Dowel pins

- **Test set first:** print `13_dowel-pins_test-set_sizes-1-to-5.stl`. It has one pin of each size, 7.80 to 8.40 mm across the corners, marked by 1 to 5 notches.
- **Pick a size:** take the size that friction-fits the 8.0 mm holes, then print its set of 4 (`13_dowel-pins_size-N_…_x4.stl`). Glue the pins if you like.
- **Printing:** the pins are 8-sided and 29 mm long. Print them lying down, without supports.

## Hardware

- **Screws:**
  - 6× M4×12: 4 for the motor, 2 for the power inlet;
  - 4× M3×25: the back cover's side screws, which also hold the body halves;
  - M3 screws for the load cell.
- **Electronics:** the parts in the [main README's station hardware table](../../README.md#station-hardware), plus a C14 power inlet with fuse and switch.

## Licence and credits

These files are a remix, and they are shared under the same licence as their sources: **[CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/)**.

- **Based on:** ["Manual Coffee Grinder Conversion (Kingrinder K6)"](https://www.printables.com/model/1621520-manual-coffee-grinder-conversion-kingrinder-k6) by [Nagual](https://www.printables.com/@nagual_1861354) (CC BY-NC-SA 4.0).
- **Which is itself a remix of:** ["Manual Coffee Grinder Conversion (J-Max)"](https://www.printables.com/model/390728-manual-coffee-grinder-conversion-j-max) by [Adam Cook](https://www.printables.com/@AdamCook_192295) (CC BY-NC-SA 4.0).
- **Changes in this remix:** heavily modified for a 24 V gear motor on top of the column, the 5" landscape touch screen, a load cell scale under the cup, the power supply, the motor driver and the cabling. The original files do not build this station.
