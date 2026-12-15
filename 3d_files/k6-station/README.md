# K6 grinder station: printable parts

The printed parts of the motorised KINGrinder K6 station that this fork's firmware runs (see the [main README](../../README.md#-this-fork-the-k6-grinder-station)). All files are STL in millimetres. The parts are modelled in FreeCAD, with a STEP file per part; those source files are not in this repository yet.

> **Licence: [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/)**: attribution, non-commercial, share alike. See [Licence and credits](#licence-and-credits) below. The firmware in this repository has its own licence.

> **⚠️ Work in progress:**
> - The design is not final: parts may still change (the bean funnel is being redesigned), and there are no assembly instructions yet.
> - The scale parts are untested: the load cell has arrived and is not tested yet.

## Parts

| File | Part | Notes |
|---|---|---|
| `body/main-body-1.stl`, `body/main-body-2.stl` | The column, split in two halves | The halves join with a stepped joint and 4 dowel pins (holes 8.0 mm, 15 mm deep in each half). The back cover's 4 side screws hold them together. |
| `body/clamp.stl`, `body/knob12.stl` | Clamp and knob that hold the K6 | To take the grinder out: clamp off, cup out, lower the grinder ~25 mm, pull it forward. |
| `01_top-bracket-42GP.stl` | Motor bracket on top of the column | For a 42 mm planetary gear motor (PG42-775 / 42GP-775): 4× M4×12 from below. |
| `05_cable-duct.stl`, `06_cable-duct-lid.stl` | Cable duct and its lid | The lid is held by 2 self-tapping screws, about 3 × 8 mm (6.5–9.5 mm long fit): one goes into a post in the collector's rear right corner, the other into a lug outside the duct's right wall. The pilot holes are printed (2.4 mm, 8 mm deep); the lid holes are 3.4 mm. |
| `07_psu-tray.stl` | Tray for the Mean Well LRS-150-24 supply | |
| `08_column-back-cover.stl` | Back cover of the column | 247.5 mm long, with stop lips at the top and the foot, a straight wall and a hidden seat for the inlet flange. Holds the C14 power inlet (fuse and switch) with 2× M4×12 in printed bosses. It has an eight-sided 50 mm opening behind the DRI0042 driver: the driver board closes the enclosure there, so never plug in mains with the board removed. |
| `12_bean-funnel.stl` | Bean funnel on the K6 rim | **Do not print (v1):** it does not hold on the grinder and prints badly. A replacement is being designed. |
| `pins/13_dowel-pins_*.stl` | Dowel pins for the body joint | See [Dowel pins](#dowel-pins). |
| `scale/09_scale-mount.stl` | Scale mount: a tray the station stands in | The station sits 3 mm higher, inside a rim with 0.3 mm of room. The load cell is laid in from above between two posts, and the clamp (09b) holds it down. **Do not print the version published on 2026-12-11:** its closed tunnel blocks the load cell's cable, so the cell does not fit. See [Scale mount](#scale-mount). Prints flat, no supports. |
| `scale/09b_load-cell-clamp.stl` | Clamp plate for the load cell | Holds the load cell down on the scale mount and carries the scale's 5-pin connector, so the scale can be unplugged. Replaces the 4-pin version published earlier on 2026-12-15. Print 1×, flat, no supports. |
| `scale/10_scale-cup-holder.stl` | Cup holder on the load cell | **May change:** it is sized for an estimated cup. |
| `scale/11_lv-carrier.stl` | Holder for the HX711 board | |
| `screen-landscape/02_screen-mount-landscape.stl` | Screen mount | For the Guition JC8048W550 5" display in landscape. Its mounting holes are 129.5 × 75 mm centre to centre (measured). |
| `screen-landscape/03_screen-bezel-landscape.stl` | Screen bezel | |
| `screen-landscape/04a_screen-back-cover-landscape-center.stl` | Screen back cover, centre | |
| `screen-landscape/04b_screen-back-cover-landscape-side_print-2x.stl` | Screen back cover, side | Print 2×. |

## Tested so far

- **Checked with prints and assembly:**
  - the screen mount's hole spacing (02, 03);
  - the HX711 holder (11);
  - the motor bracket (01): the motor fits, boss and screws included.
- **Changed since the last test print, not printed yet:**
  - the back cover (08): the previous version was printed and fitted. New since then: the stop lips, the straight wall and the seat for the inlet flange. The driver cradle is unchanged.
  - the cable duct lid (05, 06): now screwed on;
  - the dowel pins (13): deeper size notches;
  - the screen mount (02): wider M3 countersinks (6.8 mm).
- **Not verified on hardware yet:**
  - the scale mount, its clamp and the cup holder (09, 09b, 10): not printed yet. The load cell has arrived and is not tested yet, and the cup size is still an estimate.

## Scale mount

- **Load cell:** a Mavin NA6 (70 × 15 × 22 mm, 4× M3, 7 mm hole pitch). Lay it between the two posts from above, then screw it down in this order:
  1. 2× M3×12 from below through the mount into the cell. Tighten these first.
  2. 4× M3×16 from above through the clamp plate: 2 into the cell, 2 into the posts.
- **Check your cell's threads:** the screws from below need M3 threads that go all the way through, like those in the cell used here. The maker's datasheet shows threads open at the top only. With such a cell, leave the 2× M3×12 out.
- **Connector:** glue the JST PH 5-pin header (B5B-PH-K-S) into the clamp plate, pin row at the rear, and solder the load cell's wires to its pins. Positions from left to right, seen from the front of the station:

  | Position | Signal (HX711 board) | Load cell wire |
  |---|---|---|
  | 1 (left) | E+ | red |
  | 2 | E− | black |
  | 3 | A− | white |
  | 4 | A+ | green |
  | 5 (right) | GND, shield | yellow |

  - Red, black, white and green are from the Mavin NA6 datasheet. The yellow shield wire is not in it; the cell used here has one.
  - **Check the yellow wire first:** it must have no contact to the other four. If it has, it is not a shield: do not connect it to GND.
  - Connect the shield to GND at the HX711 board only.

## Dowel pins

- **Test set first:** print `13_dowel-pins_test-set_sizes-1-to-5.stl`. It has one pin of each size, 7.80 to 8.40 mm across the corners, marked by 1 to 5 notches. The notches are 0.4 mm deep, so the size is easy to read.
- **Pick a size:** take the size that friction-fits the 8.0 mm holes, then print its set of 4 (`13_dowel-pins_size-N_…_x4.stl`). Glue the pins if you like.
- **Printing:** the pins are 8-sided and 29 mm long. Print them lying down, without supports.

## Hardware

- **Screws:**
  - 6× M4×12: 4 for the motor, 2 for the power inlet;
  - 4× M3×25: the back cover's side screws, which also hold the body halves;
  - 2× self-tapping screws, about 3 × 8 mm (6.5–9.5 mm long fit): the cable duct lid;
  - 2× M3×12: from below through the scale mount into the load cell (only for a cell with through threads, see [Scale mount](#scale-mount));
  - 4× M3×16: from above through the load cell clamp, 2 into the cell and 2 into the posts;
  - 2× M3×10 countersunk: through the cup holder into the load cell.
  - **Countersinks:** every M3 countersink is 6.8 mm across, so ISO 7046, DIN 7991 and ISO 10642 flat heads sit flush.
- **Scale connector (JST PH, 5-pin):**
  - 1× header B5B-PH-K-S;
  - 1× housing PHR-5;
  - 5× crimp contacts: SPH-004T-P0.5S for AWG 32–28 wire, or SPH-002T-P0.5S for AWG 30–24;
  - 5-core cable from the connector to the HX711 board.
- **Electronics:** the parts in the [main README's station hardware table](../../README.md#station-hardware), plus a C14 power inlet with fuse and switch.

## Licence and credits

These files are a remix, and they are shared under the same licence as their sources: **[CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/)**.

- **Based on:** ["Manual Coffee Grinder Conversion (Kingrinder K6)"](https://www.printables.com/model/1621520-manual-coffee-grinder-conversion-kingrinder-k6) by [Nagual](https://www.printables.com/@nagual_1861354) (CC BY-NC-SA 4.0).
- **Which is itself a remix of:** ["Manual Coffee Grinder Conversion (J-Max)"](https://www.printables.com/model/390728-manual-coffee-grinder-conversion-j-max) by [Adam Cook](https://www.printables.com/@AdamCook_192295) (CC BY-NC-SA 4.0).
- **Which parts are remixed:** the body halves, the clamp, the knob and the motor bracket are modified from Nagual's design. All other parts are new.
- **Changes in this remix:**
  - the column is widened by 38 mm;
  - a 24 V gear motor sits on top;
  - the power supply, the motor driver and the cabling are inside the column;
  - new: the 5" landscape touch screen housing and a load cell scale under the cup.
  - The original files do not build this station.
