# Smart Grind-by-Weight Documentation

Complete build instructions, parts list, and usage guide for the Smart Grind-by-Weight system.

---

## 📋 Table of Contents

- [Smart Grind-by-Weight Documentation](#smart-grind-by-weight-documentation)
  - [📋 Table of Contents](#-table-of-contents)
  - [🛠️ Parts List](#️-parts-list)
    - [3D Printed Parts](#3d-printed-parts)
    - [Fusion 360 Source Files](#fusion-360-source-files)
  - [📹 Assembly Video](#-assembly-video)
  - [🔌 Installation \& Wiring](#-installation--wiring)
    - [Pin Configuration](#pin-configuration)
    - [Recommended Wire Lengths](#recommended-wire-lengths)
    - [Installation Steps](#installation-steps)
  - [🚀 Firmware Installation](#-firmware-installation)
    - [🌐 Web Flasher (Recommended)](#-web-flasher-recommended)
    - [Command Line (Fallback)](#command-line-fallback)
  - [⚖️ Initial Calibration](#️-initial-calibration)
    - [Auto-Tune Motor Response](#auto-tune-motor-response)
    - [Diagnostics System](#diagnostics-system)
  - [📱 Usage Guide](#-usage-guide)
    - [Grinding Profiles](#grinding-profiles)
    - [Navigation](#navigation)
    - [Grind Settings](#grind-settings)
    - [Grinders Without a Load Cell (Time-Only Mode)](#grinders-without-a-load-cell-time-only-mode)
    - [Basic Operation](#basic-operation)
    - [Quick Scale View](#quick-scale-view)
    - [Display Modes](#display-modes)
  - [🗺️ User Interface Navigation](#️-user-interface-navigation)
  - [⚡ Automated Grind Flow](#-automated-grind-flow)
  - [🔵 Bluetooth Connectivity](#-bluetooth-connectivity)
  - [🔍 Diagnostic Report](#-diagnostic-report)
    - [Report Contents](#report-contents)
    - [Access Methods](#access-methods)
  - [📊 Analytics \& Data Export](#-analytics--data-export)
    - [Launch Interactive Dashboard](#launch-interactive-dashboard)
    - [Available Tools](#available-tools)
    - [Tools Directory Structure](#tools-directory-structure)
  - [🧠 Algorithm Details](#-algorithm-details)
    - [Grinding Algorithm](#grinding-algorithm)
  - [❓ Frequently Asked Questions](#-frequently-asked-questions)
  - [🔧 Troubleshooting](#-troubleshooting)

---
## 🛠️ Parts List

> **Note:** All links are **for reference only** — sellers and items are **not personally verified** unless explicitly stated.

- **[Waveshare ESP32-S3 1.64" AMOLED Touch Display](https://www.waveshare.com/esp32-s3-touch-amoled-1.64.htm)** — Main controller
- **[HX711 ADC module](https://nl.aliexpress.com/item/1005006851380544.html)** — Load cell amplifier
- **MAVIN or T70 load cell** (0.3 – 1 kg range) — Weight sensor
  ⚠️ Avoid cheap unshielded small load cells — accuracy will suffer
  - **Required dimensions:** 70 × 22 × 15 mm (L × H × D)
  - **Screw pattern:** 4 holes in rectangular layout (`: :` pattern), NOT linear (`. . . .`)
  - **1 kg:** Recommended. Suits portafilter use cases.
  - **0.3 kg:** Only suitable for dosing cups.
  - **Examples:**
    - [AliExpress T70](https://nl.aliexpress.com/item/1005009409460619.html)
    - [TinyTronics MAVIN](https://www.tinytronics.nl/en/sensors/weight-pressure-force/load-cells/mavin-load-cell-0.3kg)
    - [NA6 (Mavin) 0.3 / 1 kg](https://www.alibaba.com/product-detail/subject_1601564701384.html) - [NA6 that delivers to Germany](https://de.aliexpress.com/item/1005002600322988.html)
    - [T70 1 kg](https://nl.aliexpress.com/item/1005008658337192.html)
    - [P70 1 kg](https://nl.aliexpress.com/item/1005006257978435.html) (looks compatible with T70, not personally tested)
  - **Tested:** Only the 1 kg T70 and 0.3 kg Mavin load cells have been personally verified
- **6× M3 screws** (≈10 mm) — Mounting hardware
- **1000 µF capacitor** (≥10 V) — Brownout protection. Smaller values may work; larger voltage ratings (e.g. 25V) are fine but physically bigger, so check fitment. [Example (untested)](https://nl.aliexpress.com/item/1005006037906723.html)
- **Wires & Dupont connectors** — General wiring  
  Example: [22 AWG silicone wire set](https://www.aliexpress.com/item/2255800441309579.html)
- **Dupont connector kit** — [Example (untested)](https://nl.aliexpress.com/item/1005008995345289.html)
- **Angled pin headers** — [Example (untested)](https://nl.aliexpress.com/item/1005006149080284.html)
- **[JST-PH 4-pin male connector (optional)](https://nl.aliexpress.com/item/1005009479983500.html)** — Optional solder-free connection to Eureka

[<img src="../media/waveshare_board_wired_up_1.jpg" alt="Wired Waveshare Board" width="30%">](../media/waveshare_board_wired_up_1.jpg)

### 3D Printed Parts

All parts designed to print **without supports**. Keep the orientation of the STL files. Some holes are covered with thin plastic layers that you can easily remove.

**Print Settings:**
- **Material**: PETG (preferred) - Flexible enough for snap fits to work properly
- **Layer Height**: 0.2mm
- **Alternative**: PLA might work but will offer a reduced experience due to brittleness

**Default Eureka Parts** (`3d_files/`):

- **[Screen adapter](../3d_files/Waveshare%20AMOLED%201_64%20adapter.stl)** - Mounts Waveshare screen to Eureka location
- **[Back plate](../3d_files/Back%20plate.stl)** - Mounts to Eureka and holds HX711/load cell
- **[Cover plate](../3d_files/Cover.stl)** - Clean finishing cover
- **Cup holder** - Connects to load cell for dosing cup
  - **[54mm cup holder](../3d_files/54mm%20Cup%20holder.stl)** - For 54mm dosing cups
  - **[58mm cup holder](../3d_files/58mm%20Cup%20holder.stl)** - For 58mm dosing cups
- **Screw hole covers** - Hides screws and protects against coffee grounds
  - **[54mm hole cover](../3d_files/54mm%20Cup%20holder%20hole%20cover.stl)**
  - **[58mm hole cover](../3d_files/58mm%20Cup%20holder%20hole%20cover.stl)**

**Community Designs:**

Looking for grinder-specific mounts or portafilter holders? See **[Community 3D Designs](3D_PRINTS.md)** for portafilter holders, alternative screen mounts, and adaptations for other grinder models.

### Fusion 360 Source Files
- **[All components](https://a360.co/3HYgubb)** - Customizable source files

Use these to adjust mounts for your specific grinder. Cup holders available for 54mm and 58mm dosing cups.
Compatible dosing cup: [AliExpress 54mm Cup](https://nl.aliexpress.com/item/1005006526852408.html)

---

## 📹 Assembly Video

Watch the complete Eureka Mignon Specialita assembly process: **[YouTube Assembly Guide](https://youtu.be/-kfKjiwJsGM)**

---

## 🔌 Installation & Wiring

[<img src="../media/wiring_diagram.png" alt="Wiring Diagram" width="50%">](../media/wiring_diagram.png)

### Pin Configuration

**HX711 Load Cell Amplifier Connections:**
```
ESP32-S3 GPIO 2    →    HX711 SCK
ESP32-S3 GPIO 3    →    HX711 DOUT
ESP32-S3 3.3V      →    HX711 VCC
ESP32-S3 GND       →    HX711 GND
```

**Load Cell to HX711 Wiring:**
```
Load Cell           HX711
Red (E+)         →  E+
Black (E-)       →  E-
White (A-)       →  A-
Green (A+)       →  A+
Yellow (Shield)  →  GND
```

- Connect the load cell shield wire (usually yellow) to the HX711 GND
- The HX711 only has 1 GND pin - solder the shield wire to the backside of the pin header
- **Tip**: Keep the load cell wire as short as possible to reduce noise

### Recommended Wire Lengths

Advised lengths:
- **Load cell → HX711:** ~10 cm
- **Eureka → Waveshare board:** ~15 cm (image shows a slightly shorter lead; 15 cm gives comfortable slack)
- **Grinder harness → HX711:** ~30 cm to route from the housing feed-through to the amplifier without strain

These lengths fit the Eureka Mignon layout shown here; other grinders may require different cable lengths.

[<img src="../media/wiring%20length.jpg" alt="Wire Length Example" width="25%">](../media/wiring%20length.jpg)

**Eureka Mignon Connections:**

⚠️ **CRITICAL WARNING:** Always verify your specific Eureka's wiring independently! Wire colors vary between units and cannot be trusted. Use the numbered pin positions shown in the reference image.

Using the 4-pin Eureka plug pinout (see `../media/4-pin_Eureka_plug_pinout.png`), counting from left to right with the plug oriented with 'ribs' towards you:

[<img src="../media/4-pin_Eureka_plug_pinout.png" alt="4-Pin Eureka Plug Pinout" width="50%">](../media/4-pin_Eureka_plug_pinout.png)

```
ESP32-S3 5V        →    Pin 1 (5V power)
                        Pin 2 (Button signal - not used in this project)
ESP32-S3 GPIO 18   →    Pin 3 (Motor control signal)
ESP32-S3 GND       →    Pin 4 (Ground)
```

**4-Pin Eureka Plug Reference (Left to Right):**
- **Pin 1**: 5V power supply
- **Pin 2**: Button signal (unused in this project)  
- **Pin 3**: Motor control signal *(active-high — the motor runs when GPIO 18 drives this pin to ~3.3V)*
- **Pin 4**: Ground

⚠️ **VERIFY 5V:** Use a multimeter to confirm 5V pin - wire colors vary between units! The Waveshare board has reverse polarity protection, and button/motor wires can be swapped without risk of damage.

### Installation Steps

1. **Flash the firmware** on the Waveshare board (see Firmware Instructions below)
2. **Add the 1000μF capacitor** between 5V and ground (protects against brownouts)
3. **Create HX711 to Waveshare connection:**
   - Add angled pin headers to HX711 (VCC, GND, DOUT, SCK pins)
   - Connect dupont cables to Waveshare board
   - Load cell can be directly soldered to HX711 (Make the wires as short as possible. Connect shield wire as well to GND)
4. **For Eureka Mignon assembly:**
   - Disassemble top plate and front plate
   - Remove the button: unscrew from front plate, open grinder from below, unplug connector from powerboard, store plug+cable to revert mod later
   - Use JST-PH plug to connect to Waveshare board
   - **WARNING:** Wire colors vary significantly between Eureka units - always verify pin functions with a multimeter before connecting!
   - Mount Waveshare screen using 3D printed adapter where original screen was (the Waveshare screen with adapter replaces the original screen and reuses the original mounting screws)
   - Fish HX711 wire through housing, exit via button hole
   - Mount load cell and HX711 to 3D printed back plate
   - Clip 3D printed back plate onto Eureka Mignon
   - Connect plug to HX711
   - Add 3D printed cover plate and screw down
   - Add 3D printed dosing cup holder on load cell and screw down
   - Hide screws with 3D printed screw covers
5. **Calibrate load cell** (see [Initial Calibration](#️-initial-calibration)) 

---

## 🚀 Firmware Installation

### 🌐 Web Flasher (Recommended)
**[🔗 Open Web Flasher Tool](https://jaapp.github.io/smart-grind-by-weight)**

**Browser Compatibility:**
- ✅ **Chrome** (Desktop & Android) - Full support
- ✅ **Microsoft Edge** (Desktop) - Full support
- ❌ **Safari/iOS** - Not supported (use command line method below)
- ❌ **Firefox** - Not supported (use command line method below)

**Two-Step Installation Process:**

1. **Initial Setup (USB - One Time Only)**
   - Connect ESP32 via USB cable
   - Use Chrome/Edge browser (desktop or Android)
   - Select firmware version from dropdown
   - Click "Flash via USB" - opens ESP Web Tools
   - After installation, device is ready for wireless updates

2. **Future Updates (BLE - After Installation)**
   - Power on the grinder and enable Bluetooth in device settings
   - Select firmware version from OTA dropdown
   - Click "Connect to Device" → "Flash Firmware"
   - Update happens wirelessly - **no USB cable needed**

**Key Benefits:**
- ✅ **No downloads needed** - firmware hosted automatically
- ✅ **No command line** - simple web interface
- ✅ **Automatic version listing** - all releases available in dropdown
- ✅ **Wireless updates** - once installed, never need USB again

*Initial USB flashing powered by [ESP Web Tools](https://esphome.github.io/esp-web-tools/)*

### Command Line (Fallback)
```bash
# First time (USB) - if web flasher unavailable
python3 tools/grinder.py upload smart-grind-by-weight-vX.X.X.bin

# Updates (BLE) - Enable device Bluetooth first  
python3 tools/grinder.py upload smart-grind-by-weight-vX.X.X.bin
```

**Manual firmware download:** [Releases page](https://github.com/jaapp/smart-grind-by-weight/releases)  
**Build from source:** See [DEVELOPMENT.md](DEVELOPMENT.md)

---

## ⚖️ Initial Calibration

After flashing firmware, calibrate the load cell for accurate measurements:

1. **Access calibration**: Menu → Calibrate (Tools section)
2. **Empty calibration**: Remove all weight from scale platform → Press OK
3. **Weight calibration**: 
   - Place known weight on scale (e.g., coffee mug with water)
   - Use +/- buttons to adjust displayed value to match actual weight
   - Press OK to complete

**Tip**: A coffee mug with water makes ideal calibration weight - weigh it on kitchen scale first.

### Auto-Tune Motor Response

The auto-tune feature models your grinder's motor response behavior by measuring the physical lag between relay activation and grounds production. This accounts for hardware variations like voltage differences (110V vs 220V), relay types (solid-state vs mechanical), and burr inertia across different grinder models. The default 50ms value works well for most setups, but if you experience unreliable pulse corrections or want to minimize coffee waste through hardware-specific optimization, run auto-tune via **Menu → Tune Pulses** (Tools section). The 1-2 minute calibration process finds the minimum reliable pulse duration for your specific hardware and saves it automatically.

### Diagnostics System

The system includes comprehensive load cell health monitoring accessible via **Menu → Diagnostics**. A warning icon (⚠) appears in the top-right corner when diagnostics are active - tap it to navigate directly to the diagnostics page.

**Diagnostic Types:**
1. **Load Cell Not Calibrated** - Appears until calibration is completed via Menu → Calibrate (Tools section)
2. **Sustained Noise** - Triggers after 60 seconds of excessive noise; clears after 120 seconds of acceptable levels
3. **Mechanical Instability** - Detects sudden weight drops during grinding (3+ events); auto-resets on next grind or via manual reset

**Displayed Values:**
- **Motor Latency** - Current motor response latency in milliseconds (default: 50ms, or calibrated value from auto-tune)
- **Calibration Factor** - Load cell calibration factor from Menu → Calibrate (Tools section)

**Noise Floor Diagnostics:**

Access via **Menu → Diagnostics → Noise Floor**.

**Three values displayed:**
1. **Standard Deviation (grams)** - Noise level in calibrated weight units
2. **Standard Deviation (ADC)** - Raw sensor noise values
3. **Noise Level Indicator** - Shows if noise will cause slow taring (>2s) or timeouts

**Important:** Noise diagnostics require prior calibration as they're based on calibrated gram values. High noise readings indicate wiring issues (check shield connection, use shorter wire leads). Read diagnostics in a stable, vibration-free environment for accurate assessment.

---

## 📱 Usage Guide

### Grinding Profiles
Profiles are an editable list of up to 5 entries on the Waveshare grinder (8 on the Guition test bench). Default grind-by-weight targets (time-mode values shown in parenthesis):
- **SINGLE**: 9 g (5 s)
- **DOUBLE**: 18 g (10 s)
- **CUSTOM**: 21.5 g (12 s)
- **MOKA 4**: 21.2 g (32 s)

Open **Menu → Settings → Profiles** to manage them:
- **Tap a profile** to open it: change its **Name**, **Weight** or **Time**, or **Delete** it (with confirmation). The last remaining profile cannot be deleted.
- **+ Add profile** creates a copy of the selected profile's targets and opens the keyboard so you can name it right away. The button disappears once the limit (5, or 8 on the Guition) is reached.
- **More profiles than the limit** (saved by a firmware with a higher limit) are all kept: the first ones get a tab on the main screen, the rest are shown dimmed in the list and can still be edited or deleted. A note tells you how many to delete before all fit and new ones can be added.
- **Names** have up to 10 characters (letters, digits, spaces). The keyboard works like a phone keyboard: number row, QWERTY letters, ⇧ toggles upper/lower case, ⌫ deletes, ✓ saves. The back arrow leaves without saving.
- Weight targets range from 5 g to 1000 g, time targets from 0.5 s to 60 s.

Upgrading from a firmware with the three fixed profiles keeps your SINGLE/DOUBLE/CUSTOM values and adds MOKA 4.

> 💡 **Tip** – the target label always shows the active unit (`g` or `s`). Long-press it on the main screen to edit it in whichever mode you are currently using. On the Guition in landscape, a long press on the target or the grinder setting opens the Profiles page with all values of the active profile; **‹ Home** goes back.

### Navigation
- **Swipe left/right** on the main screen to move between profiles and the MENU tab; the dots at the bottom show where you are
- **Swipe up/down** on the ready screen to toggle between grind-by-weight and grind-by-time modes (when enabled in Menu → Grind Settings)
- **Tap** to select profiles or buttons
- **Long press** on profile targets to edit/customize them

> **Color cues:** The GRIND button background turns **red** in weight mode and **blue** in time mode, so you always know which behaviour is armed. While a grind runs, from the start until you are back on the ready screen (purge prompt and result screen included), the screen background is **dark green**; it is also green during the Motor Test and black otherwise.

### Grind Settings
Access **Menu → Grind Settings** to configure:
- **Load Cell → Installed**: Turn off for a grinder built without a load cell (see below). Changing it asks to restart the grinder.
- **Swipe Gestures**: Enable/disable vertical swipe gestures for mode switching (default: disabled)
- **Time Mode**: Directly toggle between Weight and Time modes regardless of swipe setting
- **Start on Cup**: Start the active profile automatically when the scale gains ≈50 g within ~2 s (after a short post-boot warmup). After **STOP**, **OK** or **CANCEL** the cup that is still on the scale does not start another grind; the next cup can start one after about 6 seconds. The same holds when you come back to the main screen, for example from Settings or Profiles: a cup you put on meanwhile starts nothing. Lift it and put it back, or press the start button
- **Return on Removal**: Leave the completion screen as soon as that cup weight drops back off the scale
- **Purging** *(Advanced)*: Control how the grinder saturates itself before weight-mode grinding
  - **Prime mode**: Keeps the coffee used to saturate the grinder, continues immediately
  - **Purge mode** (default): Prompts you to discard stale grinds before continuing
  - **Amount slider**: Configure purge/prime amount (0.1g-5.0g, default 1.0g). Amount is a minimum target; actual output will be slightly higher.
  - **"Keep purge grinds from now on" checkbox**: Appears during purge confirmation - switches to Prime mode when checked

  *Explanation:* The time between motor start and grinds hitting the cup (grind latency) is used to predict the coast time (how long grinds will keep coming after the motor is disengaged). Purging clears stale coffee and saturates the grinder with fresh grounds, ensuring accurate latency detection. If you prefer to keep all coffee without manual intervention, select Prime mode.

### Grinders Without a Load Cell (Time-Only Mode)
A grinder built without a load cell works as a pure time-based grinder. Turn it on in **Menu → Grind Settings → Load Cell**: switch **Installed** off and confirm **RESTART**. Switch it back on the same way.

In time-only mode:
- **Grinding** uses each profile's time target. GRIND starts the motor right away (nothing to tare) and stops it at the target time. STOP, the safety timeout (target + 15 s) and the **PULSE** button after a grind work as usual.
- **The grinding screen** shows the elapsed time large, the target below it ("/ 5.0s") and fills the ring with the time progress. After extra pulses it shows "+2 pulses".
- **Profiles** keep their weight targets, but only the time is used. The profile list shows the times; on a profile's page the Weight row is greyed.
- **Load-cell features are greyed** with the hint "Needs a load cell": the Scale view, Calibrate and Tune Pulses, the Weight mode, swipe switching, Start on Cup / Return on Removal and the purge settings. Diagnostics show "Not installed" and the scale values in System Info show "n/a".
- **No calibration screen** at start and no load-cell warnings.
- **Logs and statistics**: grinds are still logged (marked "no load cell", without weights), and Lifetime Stats count them as **Time-only Grinds** instead of single/double/custom shots and total weight. The analysis report shows their weights as n/a.

If the load cell is set to installed but none answers at start, the grinder offers to switch to time-only mode (**SWITCH** restarts, **KEEP** leaves the setting as it is). It never switches on its own.

### Motor Protection
- **No flow** (weight mode): if the cup gains less than 0.3 g within 5 s after the main grind starts, the grinder stops the motor and shows **"Err: no flow"**. The motor is jammed, or the power supply cuts out. Check both before you grind again.
- **Interrupted grind:** if the grinder restarts during a grind (for example because the power supply cut out when the motor started), it shows **INTERRUPTED** at the next start. Tap **OK** to close it.
- **Soft start** (builds for a DC gear motor on an H-bridge motor driver, such as the 5" board with a DFRobot DRI0042): every motor start ramps up within about 0.3 s, so the start current stays within the power supply. Builds for grinders switched by a relay or SSR switch the motor fully on at once, as before. With the soft start, run **Tune Pulses** again after changing the motor.

### Basic Operation
These steps describe the default grind-by-weight workflow:
1. Swipe to the profile you want on the main screen
2. Long press the profile target to edit/customize the weight if needed
3. Place the dosing cup on the scale platform
4. Press the GRIND button – the scale will tare automatically
5. The system grinds to the precise target weight using the predictive algorithm
6. GRIND COMPLETE shows the final settled weight in grams (with statistics)

> Optional automation (Menu → Grind Settings): enable the new auto-start toggle to begin grinding as soon as the scale sees ~50 g arrive (no tare needed); the system waits for the load cell to gather enough quiet samples before arming itself, then auto-return jumps back to Ready whenever that cup is lifted off again.

Need the stock timed run? Enable swipe gestures in **Menu → Grind Settings**, then swipe up or down on the ready screen before you start; the GRIND button background turns blue to confirm time mode is active (red = weight). Alternatively, use the direct **Time Mode** toggle in the menu.

> **Time mode pulse button:** In time mode completion, a "+" button appears next to OK for 100ms additional grinding pulses.

### Quick Scale View
Need a simple live readout? Open **Menu → Scale** to jump into a full-screen weight display. Entering the page automatically tares the scale (using the same blocking overlay as the main workflow), and a large `TARE` button at the bottom lets you re-zero manually whenever you need.

### Display Modes
- **Arc Layout**: Clean, minimal arc-based interface
- **Nerdy Layout**: Detailed charts showing flow rates and real-time grinding analytics
- **Switching**: Tap anywhere on grind screen to switch between layouts during grinding

### Screensaver
After 2 minutes without a touch or a weight change on the main screen or in the menus, a screensaver shows coffee grounds falling into a small cup on a black screen. When the cup is full it moves to a new spot, so nothing stays in one place (no burn-in on the AMOLED). After 5 minutes the screen dims to the **Screensaver brightness** (Menu → Display), as before.
- **Wake it** with a touch anywhere: that touch only closes the screensaver and never presses a button underneath.
- **A weight change** (placing or removing a cup) also wakes it, so Start on Cup and Return on Removal work as usual.
- It never shows during a grind, the purge prompt, calibration, Tune Pulses, the Motor Test, an update or a dialog.

---

## 🗺️ User Interface Navigation

```
Main Screen (swipe left/right between tabs, up/down to toggle weight/time mode if enabled)
|
+-- Profile tabs (1-5, or 1-8 on the Guition, in list order; page dots show the position)
|   |-- Target display (long press to edit)
|   |-- GRIND button (red=weight, blue=time)
|   \-- Time mode completion: OK + PULSE buttons
|
\-- Menu (scrollable hub)
    |
    +-- Tools (quick actions)
    |   |-- Scale (live weight view with Tare action)
    |   |-- Calibrate (launch calibration workflow)
    |   |-- Tune Pulses (auto-tune motor latency)
    |   \-- Motor Test (1s safety pulse)
    |
    +-- Settings
    |   +-- Profiles
    |   |   |-- Profile list (tap to open, + Add profile up to the limit)
    |   |   \-- Profile page: Name (keyboard), Weight, Time, Delete
    |   |
    |   +-- Bluetooth
    |   |   |-- Bluetooth toggle (30m timer)
    |   |   |-- Bluetooth startup toggle (configurable auto-enable)
    |   |   |-- Connection status display
    |   |   \-- Auto-disable timer display
    |   |
    |   +-- Display
    |   |   |-- Normal brightness slider
    |   |   \-- Screensaver brightness slider (the screen dims to it after 5 min idle)
    |   |
    |   \-- Grind Settings
    |       |-- Load Cell: Installed toggle (off = time-only mode, applies after a restart)
    |       |-- Swipe Gestures toggle (enable/disable vertical swipes)
    |       |-- Time Mode toggle (direct weight/time mode selection)
    |       |-- Start on Cup toggle (start when ≈50 g arrives within ~2 s)
    |       |-- Return on Removal toggle (drop back to Ready when that weight leaves)
    |       |-- Purging (Prime/Purge radio buttons)
    |       \-- Amount slider (0.1g-5.0g for purge/prime operation)
    |
    \-- Info
        +-- Diagnostics
        |   |-- Load Cell Status (calibration flag, calibration factor)
        |   |-- Noise Floor (std dev g/ADC, noise level indicator)
        |   |-- Active diagnostic warnings
        |   \-- Reset diagnostics button
        |
        +-- System Info
        |   |-- Firmware version & build number
        |   |-- Real-time weight sensor data (instant, samples, raw)
        |   |-- Uptime display
        |   \-- Memory usage
        |
        +-- Logs & Data
        |   |-- Logging toggle (enable/disable session file writing)
        |   |-- Sessions / Events / Measurements counters
        |   |-- Purge Logs button
        |   \-- Factory Reset button
        |
        \-- Lifetime Stats
            |-- Refresh Stats button
            |-- Total grinds, shots, weight
            |-- Motor runtime, uptime, accuracy
            \-- Pulse counts

During Grinding:
|-- Weight display & progress
|-- Tap anywhere: Arc ↔ Nerdy display modes
|-- STOP button
\-- Purge Confirmation (appears in Purge mode after grinder saturation)
    |-- "Grinder Purged" title
    |-- Instruction message
    |-- "Keep purge grinds from now on" checkbox
    \-- CONTINUE button
```

**Guition test bench in landscape:** the dashboard's **Settings** button opens one settings page instead of the menu list, with every setting on it and no scrolling:

| Column | Settings |
|---|---|
| Grind | Load cell installed, Mode (Weight / Time), Swipe; Automation: Start on cup, Return on removal |
| Purge | Grounds (Keep / Remove), Amount, Fresh for |
| Display | Brightness, Dimmed, Orientation (Landscape, Portrait, Landscape 180°, Portrait 180°) |
| Bluetooth | On, At startup, status line (connection, auto-off time) |

The bar at the bottom opens Scale, Calibrate, Tune Pulses, Motor Test, Profiles, Diagnostics, System Info, Logs & Data and Stats; Back (or the end of a tool) returns to the settings page, **Done** to the dashboard. Without a load cell the load-cell controls are greyed as in the menu and the title bar says "Needs a load cell". The Logging switch stays on Logs & Data. In portrait and on the Waveshare the menu above is unchanged.

**Profiles on the Guition in landscape:** Settings → **Profiles** opens one page: your profiles on the left, the selected one on the right.
- Tap a profile on the left to edit it (this does not change which profile the dashboard uses; the active one is shown in blue with a dot).
- **Tap a number** to type it: a number pad opens, the first digit replaces the old number, **OK** takes it. A red frame means that the number is outside the limits shown below it.
- **− / +** change Weight, Time and Grinder by one step; hold to change them quickly. Changes are saved automatically about a second after your last tap, and when you pick another profile or leave the page.
- **Rename** opens a full-width keyboard (OK top right, Cancel top left; a name cannot be empty).
- **+ Add** copies the profile you are editing and asks for a name right away (up to 8 profiles).
- **Delete** asks for confirmation; the last profile cannot be deleted.
- Without a load cell, Weight is greyed ("Weight needs a load cell.").

**Grinder setting per profile (Guition in landscape):** every profile can remember the setting your grinder needs, in clicks from zero (burrs closed), for example 30 for espresso and 80 for a moka pot. It is a reminder only: the firmware can neither turn nor read the grinder.
- Set it with **− / +** under **Grinder** on the Profiles page (1 to 240). "not set" means no reminder; the first **+** starts at 30, and **−** below 1 goes back to "not set".
- SINGLE and DOUBLE start with 30, MOKA 4 with 80, CUSTOM has none. After an update from a firmware without this setting, these values also apply to your existing profiles with these names.
- The main screen shows it under the target ("Grinder 80").
- When you start a grind and the last one used another profile with another setting, "Set grinder to 80" comes up first: turn the grinder, then press **GRIND**. **CANCEL** goes back without grinding. With Start on Cup the grind waits for this tap. After **CANCEL**, lift the cup and put it back.
- Changing the number of the profile you ground last brings no question, so you can dial in without extra taps.
- An older firmware keeps your profiles but forgets the grinder settings as soon as it saves the list (for example after a rename).

**Scale and calibration on the Guition in landscape:** Settings → **Scale** or **Calibrate** opens one page.
- Left: the live weight with **TARE** (opening via Scale tares once), and the load-cell health: calibrated yes/no, noise, raw reading, calibration factor.
- Right: **Start** runs the calibration in four steps: remove all weight (Tare & next), place a known weight and set its value with − / + (hold for fast) or by tapping the number and typing it (Calibrate unlocks once the scale sees the weight), hands off while the scale settles (Next), done (Finish). **Cancel** stops it in steps 1–3 and keeps the previous calibration. While it runs, TARE is off and the screensaver stays away.
- **Calibrate** opens the page with the first step already running. If the scale is not calibrated at boot, the page opens that way by itself; Finish and ‹ Home then go to the main screen.

---

## ⚡ Automated Grind Flow

Want the scale to run itself? Enable the automation toggles in **Menu → Grind Settings**:

- **Start on Cup**: As soon as a recognized cup or portafilter lands on the load cell (≈50 g delta inside a 2 s window), the active profile tars and begins grinding automatically. Ideal when dosing cups dock directly under the chute.
- **Return on Removal**: When the cup weight drops away after completion, the grinder exits the results screen and returns to Ready. Useful for keeping the workflow hands-free between shots.

Both automation settings rely on the same smoothed weight deltas used for flow detection, so no extra calibration is required. Leave them disabled if you prefer manual control or experience false triggers with lighter accessories.

---

## 🔵 Bluetooth Connectivity

Bluetooth can be configured in **Menu → Bluetooth** with optional auto-startup (5-minute timer) or manual control (30-minute timer when manually enabled). The blue Bluetooth symbol in the top-right corner indicates when active. Bluetooth enables wireless firmware updates via BLE OTA, grind data export and analytics, and device management. Grind session logging is configurable in **Menu → Data → Logging** (disabled by default to prevent flash wear) and must be enabled before grinding to save session data for later analysis.

---

## 🔍 Diagnostic Report

Generate a comprehensive diagnostic report from your device for troubleshooting or attaching to GitHub issues. The report includes firmware version, system health metrics, load cell diagnostics, and all compile-time parameters.

### Report Contents

- **Firmware Information**: Version, build number, git commit, branch, and build timestamp
- **System Runtime**: Uptime, CPU frequency, heap memory usage, flash size, and driver type
- **Runtime Diagnostics**:
  - Load cell calibration status and factor
  - Noise levels (standard deviation in grams and ADC units)
  - Noise acceptability assessment
  - Motor response latency (default or auto-tuned value)
- **Profiles**: The live profile list with each profile's id (as stored in grind logs), name, weight and time
- **Compile-Time Parameters**: Weight/time ranges, screen settings, auto-grind thresholds, and all user-configurable constants

### Access Methods

**Web Flasher (Recommended):**
1. Visit the [Web Flasher Tool](https://jaapp.github.io/smart-grind-by-weight)
2. Navigate to the **Diagnostics** tab
3. Click "Connect & Get Diagnostics"
4. Copy to clipboard or download the report as a text file

**Command Line:**
```bash
# Display report in terminal
python3 tools/grinder.py diagnostics

# Save report to file
python3 tools/grinder.py diagnostics --save diagnostic-report.txt
```

**When to Use:**
- Reporting bugs or issues on GitHub (attach the report to your issue)
- Verifying calibration status and noise levels
- Checking motor latency settings after auto-tune
- Confirming firmware version and compile-time parameters
- General troubleshooting and system health assessment

---

## 📊 Analytics & Data Export

⚠️ **Important**: Grind session logging is **disabled by default** to prevent unnecessary flash wear. To analyze grind data:

1. **Enable logging** in **Menu → Data → Logging** before grinding
2. Perform your grind sessions (data will be saved to flash storage)
3. **Export and analyze** the data using the tools below
4. **Disable logging** again when analysis is complete (recommended for daily use)

### Launch Interactive Dashboard
```bash
# Export data and launch Streamlit dashboard
python3 tools/grinder.py analyze

# Or view reports from existing data
python3 tools/grinder.py report
```

### Available Tools
```bash
python3 tools/grinder.py --help          # Show all available commands
python3 tools/grinder.py scan            # Scan for BLE devices
python3 tools/grinder.py connect         # Connect to grinder device  
python3 tools/grinder.py debug           # Stream live debug logs
python3 tools/grinder.py info            # Get device system information
python3 tools/grinder.py export          # Export grind data to database
```

### Tools Directory Structure
- **`grinder.py`**: Cross-platform Python tool for all operations (build, upload, analyze)
- **`ble/`**: BLE communication tools and OTA update system
- **`streamlit-reports/`**: Interactive data visualization and analytics
- **`database/`**: SQLite database management for grind session storage

---

## 🧠 Algorithm Details

### Grinding Algorithm

The system uses a **zero-shot learning algorithm** requiring no prior knowledge or manually tuned variables. It instantly adapts to changes in temperature, humidity, grinding coarseness, bean type, and hardware characteristics.

**Multi-Phase Approach:**

1. **Initialization & Taring Phase**
   - Automatic tare on grind button press
   - Timeout from grind start to completion: 60 s in weight mode, target time + 15 s in time mode
   - Noise-adaptive settling detection

2. **Grinder Saturation Phase** (Weight mode only)
   - Saturates the grinder before main grind for accurate latency detection
   - Configurable amount: 0.1g-5.0g (default 1.0g)
   - **Prime mode**: Keeps coffee, continues immediately after settling
   - **Purge mode**: Shows confirmation popup, waits for user to discard stale grinds
   - Logging and chart updates disabled during purge confirmation

3. **Predictive Phase**
   - Learns flow rate and motor-to-cup latency (relay + motor inertia + burr spin-up)
   - Predicts when to stop motor based on measured flow and coast characteristics
   - Target: barely undershoot target weight (overshoot is unrecoverable)
   - Uses runtime-configurable motor response latency (30-200ms, default 50ms)

4. **Pulse Correction Phase**
   - Conservative pulse duration calculation using 95th percentile flow rate
   - Bounded pulses respect hardware-specific motor response latency
   - Pulses range from motor latency minimum to latency + 225ms maximum
   - Mechanical instability detection (3+ sudden weight drops triggers diagnostic)
   - Repeats until target ± tolerance reached

5. **Time Mode Additional Pulses**
   - Dedicated `TIME_ADDITIONAL_PULSE` phase for post-completion grinding
   - 100ms fixed pulse duration
   - Split-button UI: OK + PULSE buttons on completion screen

**Motor Response Latency Model:**

The motor response latency represents the physical system lag between relay activation and grounds production. This value is hardware-specific and accounts for:
- Relay closure time (solid-state vs mechanical relays)
- Motor inertia (110V vs 220V motors)
- Burr spin-up characteristics (different grinder models/designs)

The latency value is automatically calibrated via **Auto-Tune Motor Response** (Menu → Tune Pulses) using binary search with statistical verification, or uses a safe 50ms default. This enables universal grinder compatibility without firmware modifications.

**Key Features:**
- Noise-resistant through multi-modal load cell measurement (instant, smoothed, filtered)
- Hardware-adaptive pulse control via runtime motor latency
- Conservative approach: undershoots target, then corrects with bounded pulses
- Mechanical instability detection with hysteresis and persistence
- Grind timeout protection (60 s in weight mode, target + 15 s in time mode) with user acknowledgment requirement
- Stall guard (weight mode stops after 5 s without coffee reaching the cup) and a notice after a restart during a grind

---

## ❓ Frequently Asked Questions

**Will this modification work on grinders other than the Eureka Mignon Specialita?**

See the comprehensive **[Grinder Compatibility Matrix](GRINDER_COMPATIBILITY.md)** for detailed compatibility information across different grinder models, including confirmed compatible models, adaptation requirements, and installation methods.

**Can I use this to grind directly into a portafilter instead of a dosing cup?**

Yes, but requires modifications: use 1kg load cell (vs 0.3kg) for better accuracy with heavier portafilters. Design and 3D print custom portafilter holder mounting to load cell. The dosing cup holder design serves as reference for portafilter adapter.

---

## 🔧 Troubleshooting

For common build and setup issues, see **[TROUBLESHOOTING.md](TROUBLESHOOTING.md)**.

---

For additional support, refer to the project repository issues section, but please note that support availability is limited as mentioned in the project status.
