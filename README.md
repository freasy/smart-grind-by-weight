# Smart Grind-by-Weight

> **⚠️ Work in progress (K6 station fork)**
> - **Grinding by weight not tested yet:** the station's load cell is mounted and calibrated, but grinding by weight is untested on the real K6 station so far. Grinding by time works.
> - **Station design in progress:** printed parts may still change (the bean funnel is being redesigned), and there are no assembly instructions yet.

**Turn any grinder into a precision smart grind-by-weight system**

> **This fork** runs the firmware on a motorised grinding station for the KINGrinder K6, with a 5" landscape touch screen. See **[This fork: the K6 grinder station](#-this-fork-the-k6-grinder-station)**. Everything below that section is the original project by [jaapp](https://github.com/jaapp/smart-grind-by-weight).

<table>
<tr>
<td width="50%">

https://github.com/user-attachments/assets/e20ce3e2-417e-4a3b-bb48-05591fce9418


</td>
<td width="50%">

[<img src="media/smart-grind-by-weight-render.PNG" alt="Smart Grind-by-Weight Modification" width="100%">](media/smart-grind-by-weight-render.PNG)

</td>
</tr>
</table>

> **⚠️ Newly Released Mod - Buyer Beware!**  
> This is a **recently released modification project** that transforms grinders into smart grind-by-weight systems. While functional and free/open source, it's should be considered an **experimental mod** that requires technical skill to build and may have rough edges. **Build at your own risk** !


The Smart Grind-by-Weight is a user-friendly, touch interface-driven, highly accurate open source grinder modification that can transforms any grinder (with a accesable motor relay) into an intelligent grind-by-weight system. Originally developed for the Eureka Mignon Specialita, the system can be easily adapted for other grinders.

**The concept is simple:** Perform a "brain swap" on your grinder. Replace the original controller with our intelligent ESP32-S3 controller and add a precision load cell to the mix.

**Upgrade cost:** €30-40 in parts  
**Target accuracy:** ±0.03g tolerance  
**No regrets**: No permanent modifications, and original grind-by-time mode is also available

---

## ☕ This fork: the K6 grinder station

<table>
<tr>
<td width="45%">

[<img src="media/k6-station-front.jpg" alt="K6 grinder station, front view" width="100%">](media/k6-station-front.jpg)

</td>
<td width="55%">

[<img src="media/k6-station-dashboard.jpg" alt="The station's 5-inch touch screen showing the grind dashboard" width="100%">](media/k6-station-dashboard.jpg)

</td>
</tr>
</table>

This fork makes the firmware the controller of a motorised grinding station for the KINGrinder K6 hand grinder. The station is my own, heavily modified remix of [Nagual's K6 conversion](https://www.printables.com/model/1621520-manual-coffee-grinder-conversion-kingrinder-k6) (see [Credits](#credits)). A DC gear motor turns the K6, a load cell weighs the cup, and a Guition 5" touch screen in landscape runs the grinder. The original Waveshare build still compiles from the same code.

### What this fork adds

- **Landscape station UI (800×480):**
  - a three-column dashboard: profile and Weight | Time, the profile list or the live grind graph, and live data;
  - a one-page Settings screen;
  - a Profiles page;
  - a Scale + Calibrate page is in progress and not on `main` yet.
- **Editable profiles:** add, rename, delete and edit profiles on the device (up to 8 on the station, 5 on the Waveshare). MOKA 4 is added to the defaults.
- **Time-only mode:** for a grinder without a load cell. It grinds by time, and the scale features are greyed out.
- **DC motor drive:** PWM through a DFRobot DRI0042 H-bridge.
  - Soft start: 40 → 100 % duty over 300 ms.
  - Coasting stop: the motor runs out and is braked after 2 s. Only faults brake at once.
  - Stall guard: a weight grind stops when no coffee reaches the cup.
- **Screensaver:** coffee grounds falling into a cup after 2 minutes idle.
- **Smaller additions:**
  - a notice after a grind was interrupted by a power loss;
  - a green screen while grinding;
  - grind events that can no longer be lost on the way to the UI.

### Station hardware

| Part | Role |
|---|---|
| Guition JC8048W550 | ESP32-S3 with a 5" 800×480 capacitive touch screen: the controller |
| Aslong PG42-775, 24 V, 90 rpm | Gear motor that turns the K6 |
| DFRobot DRI0042 | H-bridge motor driver (PWM, direction, brake) |
| Mean Well LRS-150-24 | 24 V / 6.5 A power supply |
| HX711 + load cell | Weighs the cup |

Pins, wiring and build environments: [DEVELOPMENT.md → Guition JC8048W550](docs/DEVELOPMENT.md#-experimental-guition-jc8048w550-test-bench).

<table>
<tr>
<td width="62%">

[<img src="media/k6-station-exploded.jpg" alt="Exploded view of the K6 grinder station" width="100%">](media/k6-station-exploded.jpg)

</td>
<td width="38%">

[<img src="media/k6-station-rear.jpg" alt="K6 grinder station, rear view" width="100%">](media/k6-station-rear.jpg)

</td>
</tr>
</table>

### Credits

- **Firmware:** a fork of **[smart-grind-by-weight](https://github.com/jaapp/smart-grind-by-weight)** by jaapp. It supplies the grind-by-weight algorithm, the UI, the BLE tools and the analytics.
- **Station design:** my own remix of **["Manual Coffee Grinder Conversion (Kingrinder K6)"](https://www.printables.com/model/1621520-manual-coffee-grinder-conversion-kingrinder-k6) by [Nagual](https://www.printables.com/@nagual_1861354)**. Nagual's design is itself a remix of **["Manual Coffee Grinder Conversion (J-Max)"](https://www.printables.com/model/390728-manual-coffee-grinder-conversion-j-max) by [Adam Cook](https://www.printables.com/@AdamCook_192295)**.
  - **What changed:**
    - the column is widened by 38 mm;
    - a 24 V gear motor sits on top;
    - the power supply and electronics are inside the column;
    - new parts add the 5" touch screen housing and a load cell scale under the cup.
    - The original files no longer build this station.
  - **Licence:** both designs are licensed [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/). The remixed station design, its printable files (`3d_files/k6-station/`) and its renders (`media/k6-station-*.jpg`) are shared under the same licence: **CC BY-NC-SA 4.0**, non-commercial. The firmware in this repository keeps its own licence.
  - **Printable files:** [3d_files/k6-station/](3d_files/k6-station/) has the STLs, the part list and the print notes.

---

## ✨ Features

- **User-friendly interface** with 3 profiles: Single, Double, Custom
- **Beautiful display** with simple graphics or detailed charts (easily switchable)
- **High accuracy**: ±0.03g error tolerance  
- **Zero-shot learning**: Algorithm adapts instantly to any grind size, bean setting, humidity etc. without manual tuning
- **Original timed run preserved** – there is a setting to enable the original Grind-By-Time mode
- **BLE OTA updates** for firmware
- **Advanced analytics** using BLE data transfer and Python Streamlit reports
- **For Eureka**: No permanent modifications needed - just swap the screen and add 3D printed parts

---

## 🧠 Intelligent Grinding Algorithm

Our predictive grinding system uses a zero-shot learning approach that adapts to any conditions:

```mermaid
flowchart LR
  start((Start Grind)) --> T[TARING]
  T --> E[PREDICTIVE<br/>learn latency & flow_rate<br/>compute motor_stop_target_weight]
  E --> S[SETTLING]
  S --> P[PULSE<br/>bounded pulse using effective_flow_rate]
  P -->|abs_error <= tolerance OR error < 0 OR pulses >= max| C[COMPLETED]
  P -->|needs more| S
```

**Key Innovation:** The algorithm learns grind latency and flow rate in real-time, then uses predictive control to stop just before the target weight, followed by precision pulses to reach exact accuracy. No manual tuning required.

---

## 🚀 Quick Start

### For Users - Using Pre-built Firmware

1. **Get the parts** - ESP32-S3 AMOLED display + HX711 + load cell (~€35 total) → See [Parts List](docs/DOC.md#-parts-list)
2. **3D print the mounting parts** - All STL files included, no supports needed → See [3D Printed Parts](docs/DOC.md#3d-printed-parts) | [Community Designs](docs/3D_PRINTS.md)
3. **Flash firmware & calibrate** - [Web Flasher](https://jaapp.github.io/smart-grind-by-weight) (Chrome/Edge desktop + Android only) or command line
4. **Follow the assembly video** - [Complete Eureka build process](https://youtu.be/-kfKjiwJsGM)

**Ready to build?** → See **[DOC.md](docs/DOC.md)** for complete build instructions, parts list, and usage guide.

---

### For Developers - Building from Source

If you want to modify the code or contribute to development, see **[DEVELOPMENT.md](docs/DEVELOPMENT.md)** for build instructions.

**Guition JC8048W550:** the firmware also builds for the Guition JC8048W550 (5" 800x480 touch panel), the controller of this fork's [K6 grinder station](#-this-fork-the-k6-grinder-station), with a real or a simulated load cell. See [DEVELOPMENT.md](docs/DEVELOPMENT.md#-experimental-guition-jc8048w550-test-bench).

**Design Files:** The complete Fusion 360 design is available at `3d_files/smart-grind-by-weight. Eureka Mignon.f3z` for modification and adaptation to other grinder models.

---

## 📊 Analytics Dashboard

[<img src="media/analytics.png" alt="Analytics Dashboard" width="50%">](media/analytics.png)

Export your grind data and analyze it with the included Streamlit dashboard:

```bash
python3 tools/grinder.py analyze
```

Track accuracy, flow rates, grind times, and optimize your coffee workflow with detailed session analytics.

---

## 🙏 Credits & Inspiration

This project was inspired by and builds upon the excellent work of:

- **[openGBW](https://github.com/jb-xyz/openGBW)** by jb-xyz - Open source grind-by-weight system
- **[Coffee Grinder Smart Scale](https://besson.co/projects/coffee-grinder-smart-scale)** by Besson - Smart scale integration concepts

---

## 📝 Personal Note

My goal with this project was to get real-life experience coding with AI agents. The code reflects that learning journey. I've learned a lot, and ultimately I'm in awe of how fast you can produce results with AI assistance. 

What I've learned so far is that "vibe coding" with AI is great for POCs and testing theories. But afterward you must pivot and reimplement features while keeping a close eye on the architecture the AI produces. Otherwise you'll get stuck at dead ends that require painful refactoring (been there, done that). 

In this project, that's most obvious when at state management - it's a bit cluttered in places. I'm very happy with the end result and I'm releasing the project as is. It eliminates grind weight variability from the espresso equation, bringing you one step closer to dialing in perfect shots.

**Project Status**: This project is shared 'as-is' and I have limited availability for support. While I'm happy to share what I've built, please understand that troubleshooting and feature requests may receive limited attention.

**Want to dive deeper?** → Check out **[DOC.md](docs/DOC.md)** for comprehensive documentation.

**Different grinder?** → See **[Grinder Compatibility Matrix](docs/GRINDER_COMPATIBILITY.md)** for adaptation guidance.

**Having issues?** → See **[TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md)** for common problems and solutions.

**Changelog & Updates** → See **[Releases](https://github.com/jaapp/smart-grind-by-weight/releases)** for version history and updates.
