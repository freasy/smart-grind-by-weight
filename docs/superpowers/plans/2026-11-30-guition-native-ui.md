# Plan: native-resolution UI on the Guition board (ticket #3)

Status: **done (see section 9)** · Branch `feature/guition-native-ui` (worktree `.worktrees/guition-native-ui`, on main 96d3de3)

## 1. Today (verified in code)

- LVGL renders a fixed 280x456 UI (`HW_DISPLAY_WIDTH_PX/HEIGHT_PX` in `src/config/boards/guition_jc8048w550.h`). `RgbPanelDriver::write_ui_area()` copies each flushed block into the 800x480 framebuffer at a fixed offset, turned 90°/270° for portrait mounting; `ui_point_from_panel()` is the exact inverse for touch (bars = no touch).
- Orientation (Menu → Display): LANDSCAPE, PORTRAIT, LANDSCAPE_FLIPPED, PORTRAIT_FLIPPED, applied live (driver only, the UI never changes size).
- The UI is laid out with literal pixels: ~250 size/pad/offset literals across 16 files (menu_screen 60, ui_helpers 34, profile_editor_pages 30, autotune 22, calibration 16, ready 14, ...), and 6 fonts: Montserrat 24, 28, 32, 36 (LVGL built-in) and 56, 60 (custom files in `src/font`).
- Draw buffer: 40 rows x 280 px in internal RAM (22.4 KB). Internal RAM on the bench at boot: ~19 KB free, so the buffer must not grow.
- Flash: Waveshare 2.21 MB (70% of the 3 MB app slot), Guition 2.18 MB (69%).

## 2. Agreed approach (not reopened)

Render natively: the LVGL resolution follows the orientation (480x800 portrait, 800x480 landscape), the driver stops centering a fixed block, screens lay out from the display size, bigger fonts on the Guition only, Waveshare unchanged.

## 3. Decisions for the user (recommendation first)

1. **Layout strategy.**
   - **A (recommended): one adaptive layout.** Every UI size goes through `UI_PX(n)` and every font through `UI_FONT(n)` (new `src/ui/ui_metrics.h`). On the Waveshare both are compile-time identities (`UI_PX(260)` is the literal `260`), so its code is unchanged. On the Guition they scale at runtime from the display size: **portrait x1.71** (480/280), so portrait looks like today's UI, only bigger, filling the panel. **Landscape** keeps a x1.05 scale (480/456, the height is the limit) and the four main screens (ready, edit, grinding arc + chart) switch their flex layout from one column to two columns; menu and list pages stretch to a centered 600 px column.
   - B: a hand-designed layout per orientation for every screen. Best look, roughly twice the UI code, much harder to keep the Waveshare identical.
   - C: portrait only now; landscape shows the portrait column centered with side bars. Fastest, but "a landscape layout" would be weak.
2. **Orientation change at runtime.**
   - **Recommended:** a 180° flip (landscape ↔ landscape flipped, portrait ↔ portrait flipped) stays live, as today. Switching between portrait and landscape changes the LVGL resolution, so the device asks "Restart to apply?" and restarts (the setting is saved first).
   - Alternative: rebuild every screen live. All controllers keep pointers to screen objects, so this is a large, risky change for a setting that is used once at mounting.
3. **Fonts (Guition only; the Waveshare build references the same fonts as today, so its flash does not change).** Scaled set for portrait: 24→40, 28→48, 32→56, 36→60, 56/60 (big weight numbers)→96.
   - **Recommended:** bitmap fonts. 40 and 48 are LVGL built-ins, 56 and 60 already exist in `src/font`, plus one new **96 px digits-only font** (0-9 . , g s - % : space) generated with lv_font_conv from the Montserrat file LVGL ships. Measured sizes of the existing fonts: 24 = 28 KB, 32 = 44 KB, 36 = 56 KB, 56 = 126 KB, 60 = 145 KB. Estimate for the Guition: **about +0.45 MB, from 69% to about 84% of its app slot.**
   - Alternative: LVGL TinyTTF (renders the TTF at any size at runtime, ~0.25 MB). Smaller and more flexible, but new code in the render path, and the symbol font (FontAwesome) is a WOFF file it cannot use.

## 4. Touch mapping

The driver keeps the transform and its exact inverse (as proven in #1), only without offsets and bars: landscape = identity, landscape flipped = 180°, portrait = 90°, portrait flipped = 270°, over the whole panel. Every panel point maps to a UI point (no dead bars any more). LVGL's own display rotation is not used, because the driver's double buffering and dirty-area copy-back work on panel coordinates.

## 5. Display / driver changes

- `HW_DISPLAY_WIDTH_PX/HEIGHT_PX` become the panel size for the active orientation; `DisplayManager` creates the LVGL display with 480x800 or 800x480 from the saved orientation (read before `lv_display_create`).
- Draw buffer stays at 22.4 KB: rows = buffer bytes / (width x 2) → 23 rows in portrait, 14 in landscape.
- `RgbPanelDriver::write_ui_area()` / `ui_point_from_panel()`: full-panel transforms without offsets.
- New config flag `HW_DISPLAY_NATIVE_LAYOUT` (1 on the Guition, 0 on the Waveshare) selects the scaled `UI_PX`/`UI_FONT`; no board `#if` in the UI code.

## 6. Risks

- **Rendering cost:** portrait is ~3x the pixels of today's view, and every pixel is turned on the way into PSRAM. Full-screen redraws (screen changes) get slower; grind updates stay partial. Measured with the `UIRender` heartbeat and checked by you during grinds (no tearing, lines or lag). If portrait is too slow, the first lever is to turn rows in 2x2 tiles (fewer PSRAM cache misses).
- **Internal RAM:** unchanged draw buffer; more LVGL objects by size, not count (objects go to PSRAM on the Guition).
- **Merge:** #5 (`fix/waveshare-boot-heap`) changes `profile_editor_pages.cpp` and `main.cpp`; I convert the profile pages last, after rebasing on main.

## 7. Waveshare unchanged: evidence

Build the Waveshare env before and after with the same build number seed and compare `xtensa-esp32s3-elf-size -A` per section and the disassembly of `.text` (`objdump -d`, addresses stripped). Expected: identical except the build-info strings.

## 8. Milestones (commit after your OK on each)

1. Driver + display: native resolution, full-panel transforms + touch, adaptive draw-buffer rows, restart prompt for portrait ↔ landscape. (UI still at old sizes in the top-left corner: bench check of touch and grind smoothness only.)
2. `ui_metrics.h` + fonts; convert ui_helpers, ready, edit, grinding (arc + chart), confirm, purge, calibration, autotune, OTA, overlays, status indicator, menu. Portrait done.
3. Landscape: two-column flex for ready, edit and grinding; centered column for menu/lists.
4. After #5 merges: rebase, convert the profile editor pages, docs (CLAUDE.md, DEVELOPMENT.md, DOC.md), Waveshare identity proof, final bench test.

Builds: Waveshare + both Guition envs after each milestone, build numbers reported. Every flash only after you say yes.

## 9. Outcome (2026-11-30)

- Implemented as planned for the display/driver part (native resolution, full-panel transforms and touch, restart for portrait <-> landscape, 180° flips live).
- Layout decision changed on the bench: the x1.71 scaling looked like a magnified phone UI, so **no scaling** is used. Sizes and fonts stay at the design values; only full-width elements stretch (`UI_WIDTH`). The 40 px and 96 px fonts were dropped (the 96 px font also caused line artifacts on the first grind). Landscape uses the same layout at 800x480; no extra columns ("unused space is for later").
- Performance work: copy-back skipped where the next frame redraws, one-step profile swipe, no idle redraw from the Bluetooth icon. Rejected after bench tests: UI on core 0 (flicker), LVGL parallel draw threads (no gain, too little internal RAM).
- Bench-checked by the user: portrait fill, touch, swipe, screen changes, grinds (no lines), profile pages, restart prompt, landscape touch + grind.
- Waveshare: identical to main except the branch name in the build info (same build number, per-object compare).
