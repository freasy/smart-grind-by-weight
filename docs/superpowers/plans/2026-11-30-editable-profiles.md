# Plan: editable profile list on the device + MOKA 4 (ticket #2)

Status: **fix round done; bench-tested on Guition (build 114, mock env); Waveshare build 115 compiles clean** · Branch `feature/editable-profiles` (worktree `.worktrees/editable-profiles`, on top of `main` 308ab47)

## 1. What exists today (verified in code)

| Area | Today | Coupling to "3 profiles" |
|---|---|---|
| `ProfileController` | fixed `Profile profiles[3]`, names hard-coded SINGLE/DOUBLE/CUSTOM, NVS ns `grinder`: `profile`, `weight0-2`, `time0-2` | full |
| `src/config/user.h` | `USER_PROFILE_COUNT 3`, name buffer 8 (= 7 chars), `USER_MAX_TARGET_TIME_S 25` | full |
| Ready screen | tabview with 3 profile tabs + MENU tab, tab buttons hidden (swipe only), no page indicator | arrays `[3]`/`[4]`, loops `< 3` |
| "Menu tab = index 3" | hard-coded in `ready_controller`, `grinding_controller` (2x), `calibration_controller` (2x), `menu_controller` (2x), `ui_manager` auto-start | 8 places |
| Edit screen | long-press on ready value edits the *current* profile in the *current* mode, always returns to READY | current profile only |
| Grind logs | `GrindSession.profile_id` (uint8, offset 56, 80-byte packed struct, schema v2) = profile **index** | index |
| Lifetime stats | single/double/custom counters are **weight buckets** (≤10 g / ≤22 g / more), not profile ids | none |
| BLE `info` | prints compile-time defaults of the 3 profiles | constants |
| Streamlit | `PROFILE_MAP = {0: SINGLE, 1: DOUBLE, 2: CUSTOM}` in `data_loader.py`, `grind_report.py`, `grind_report_orig.py`; unknown ids become NaN and vanish from the profile filter | full |
| Timeout | `GRIND_TIMEOUT_SEC = 60` (incl. tare); CLAUDE.md wrongly says 30 s | – |

LVGL is 9.6.0; `lv_keyboard`, `lv_textarea`, `lv_buttonmatrix` are enabled in `include/lv_conf.h` (API checked in the installed headers: `lv_keyboard_set_map`, `lv_keyboard_set_textarea`, `lv_textarea_set_max_length`, `lv_textarea_set_one_line`).

## 2. Decisions (taken by the user, 2026-11-30)

1. **Rename UX** – smartphone-style keyboard, no special characters. Layout on 280 px (keys ~26 x 52 px, LVGL popovers enlarge the pressed key like a phone):
   ```
   Q W E R T Y U I O P
    A S D F G H J K L
   ⇧  Z X C V B N M  ⌫
   123 [   space   ] OK
   ```
   `⇧` toggles upper/lower case (starts in upper case), `123` page = digits 0-9, space, ⌫, ABC, OK. Accepted characters: A-Z, a-z, 0-9, space. Name max **10 characters**, empty or all-space names refused.
2. **Max profiles / ready screen** – max **8**. Ready screen keeps swipe tabs (profiles in list order, MENU last) plus a small **page-dot row**. At least 1 profile always remains.
3. **Logged `profile_id` + stats** – each profile gets a **stable id** (uint8, never reused while the profile exists; SINGLE=0, DOUBLE=1, CUSTOM=2, MOKA 4=3 so old logs keep their meaning). Logs store that id, not the list position. Lifetime stats stay as they are (weight buckets, not profile-based). BLE `info` prints the live profile table (id, name, weight, time); Streamlit maps 0-3 and shows unknown ids as "Profile N" instead of dropping them. No log schema change.
4. **Time limit** – `USER_MAX_TARGET_TIME_S = 60 s`, and `GRIND_TIMEOUT_SEC` raised **60 → 75 s** (proposed: keeps the same 15 s margin for tare + settling).
   Side effects checked: the PSRAM measurement buffer grows 72 KB → 90 KB (3750 samples, uint16 counter fine); worst-case session file ~90 KB x 10 stored sessions ≈ 0.9 MB of the 3 MB spiffs partition. Weight-mode grinds also get the longer timeout.

MOKA 4 = 21.2 g / 32.0 s.

## 3. NVS layout + migration

- New key `profiles` (NVS ns `grinder`) = one versioned blob, written atomically with `putBytes`:
  `{ uint8 version=1; uint8 count; uint8 current_index; uint8 next_id; entries[8]{ uint8 id; char name[11]; float weight; float time } }` ≈ 164 bytes.
- **Boot:** blob present and valid (version, count 1..8, values clamped) → use it. Otherwise migrate:
  1. SINGLE / DOUBLE / CUSTOM with ids 0/1/2, values from legacy `weight0-2` / `time0-2` (or the compile-time defaults on a fresh device), times clamped to the new max,
  2. append **MOKA 4** (id 3, 21.2 g, 32 s),
  3. current selection from legacy `profile` (default DOUBLE), `next_id = 4`, write the blob.
- Legacy keys stay untouched (read-only), so flashing an older firmware still finds the old 3 values.
- Factory reset erases NVS, so the device comes back with the 4 defaults.
- A corrupt/unknown blob falls back to migration instead of crashing.

## 4. On-device UX

```
Menu ─ Settings ─ Profiles ───────────────┐
  SINGLE            9.0g · 5.0s   >        │  list rebuilt on every visit
  DOUBLE           18.0g · 10.0s  >        │
  CUSTOM           21.5g · 12.0s  >        │
  MOKA 4           21.2g · 32.0s  >        │
  [ + Add profile ]  (hidden at 8)         │
                                           │
Profile page (title = name)                │
  Name      MOKA 4   >   → keyboard page (OK saves, back = cancel; empty name refused)
  Weight    21.2g    >   → existing EDIT screen (+/- and jog), weight mode, returns to this page
  Time      32.0s    >   → existing EDIT screen, time mode, returns to this page
  [ Delete ]  red, confirmation dialog, hidden when only 1 profile is left
```

- **Add** copies the selected profile's weight/time, names it `PROFILE n`, and opens the keyboard directly.
- **Delete** of the selected profile selects its neighbour; ready screen is rebuilt.
- Ready-screen long-press editing keeps working as today.
- Reordering is out of scope (could be a follow-up).

## 5. Code changes (layer by layer)

**Config** – `src/config/user.h`: `USER_PROFILE_MAX_COUNT 8`, `USER_PROFILE_NAME_MAX_LENGTH 11` (10 + NUL), `USER_MOKA4_WEIGHT_G 21.2f`, `USER_MOKA4_TIME_S 32.0f`, `USER_MAX_TARGET_TIME_S 60.0f`; drop `USER_PROFILE_COUNT`. `src/config/grind_control.h`: `GRIND_TIMEOUT_SEC 75`.

**Control layer**
- `src/controllers/profile_store.h/.cpp` (new): blob serialisation, validation, legacy migration. Keeps `ProfileController` small.
- `src/controllers/profile_controller.h/.cpp`: dynamic list; `count()`, `get_profile_id(i)`, `add_profile()`, `delete_profile(i)` (refuses the last one), `rename_profile(i, name)` (trim, upper-case, length check), existing weight/time getters/setters keep their index API.
- `grind_mode_traits.*`: unchanged API.

**UI layer**
- `ready_screen.*`: tabs built from the profile list, `rebuild(...)`, page dots.
- `ready_controller.*`: no fixed counts; re-registers long-press handlers after a rebuild.
- `ui_manager.*`: `menu_tab_index()` replaces every literal `3`; edit context (profile index, mode, return state); `rebuild_ready_screen()`.
- `grinding_controller.cpp`, `calibration_controller.cpp`, `menu_controller.cpp`: use `menu_tab_index()`; grind start logs the stable id.
- `edit_controller.*`: saves to the edit-context profile/mode and returns to READY or MENU.
- `screens/profile_editor_pages.h/.cpp` (new) + `controllers/profile_editor_controller.h/.cpp` (new): the Profiles list, profile page and keyboard page as `lv_menu` sub-pages (menu_screen.cpp is already 1200 lines, so this lives in its own files).
- `menu_screen.*`: one "Profiles" entry under Settings that hands the pages to the new class.
- `event_bridge_lvgl.h`: new event types.

**BLE / tools**
- `src/bluetooth/manager.cpp`: `info` prints the live profile table.
- `tools/streamlit-reports/data_loader.py`, `grind_report.py`, `grind_report_orig.py`: id 3 = MOKA 4, fallback "Profile N".

**Docs** – CLAUDE.md (profiles section, timeout 30 → 75 s), `docs/DOC.md` (Profiles menu, keyboard, limits).

Not touched: `display_manager*`, `touch_driver*`, `platformio.ini`.

## 6. Merge with ticket #1 (Guition branch)

`feature/jc8048w550-board-support` also edits `menu_screen.*`, `menu_controller.*`, `ui_manager.cpp`, `event_bridge_lvgl.h` (orientation option). Expected conflicts are additive (new enum values, new menu entries, new members) and small; the profile editor lives in new files to keep them that way.

## 7. Verification

- Waveshare env builds clean after each milestone (build number reported).
- On device (only with your go-ahead to flash):
  1. Upgrade from current firmware: SINGLE/DOUBLE/CUSTOM keep their old values, MOKA 4 appears, selected profile unchanged.
  2. Add a profile, rename it with the keyboard, edit weight + time, grind it; delete it; try to delete the last profile (not possible).
  3. MOKA 4: weight mode 21.2 g and time mode 32 s grind without timeout; 60 s is the new upper limit in the edit screen and a 60 s time grind finishes before the 75 s timeout.
  4. Reboot: list, names, values and selection persist.
  5. Export logs: sessions carry stable ids; Streamlit shows MOKA 4 and "Profile N" for new ones.

## 8. Milestones (commit after your OK on each)

1. Storage + controller + migration + max time/timeout; ready screen dynamic with page dots.
2. Profiles menu: list, profile page, weight/time edit, delete, add.
3. Keyboard rename.
4. BLE info + Streamlit + docs.

## 9. Fix round after review (2026-11-30)

Scope chosen by the user: blockers I1, I3, I4 and safety nits #1, #2, #3, #5. QWERTY keyboard unchanged (I2).

| Item | Change |
|---|---|
| I1 memory | Name page (text field + keyboard) created when opened, deleted after leaving; list rows freed after leaving the list (deferred with `lv_async_call`). No PSRAM malloc steering on the Waveshare. Permanent `[HEAP]` log lines (internal + PSRAM free) at boot, around the editor pages and at the end of a grind |
| I3 storage | Blob v2 with self-describing header (version, header size, entry size, count); readers take the known prefix of each entry. An unreadable blob is copied to `profiles_bak` before the list is rebuilt. Next id kept in its own key `prof_next` |
| #1 | Selection in its own key `prof_sel`; a swipe no longer rewrites the list |
| #2 | NVS write failures are logged |
| #3 | Profile names never widen their parent (ready, edit, grind screens, menu header, list rows); ready tab pages are not scrollable |
| #5 | Timeout per mode: weight 60 s, time = target + 15 s; `GRIND_TIMEOUT_SEC` (75 s) only sizes the log buffers |

Bench evidence (Guition, mock env, USB):
- Upgrade from a1cd672 with a pre-release v1 blob present: list rebuilt from the legacy keys, v1 blob backed up (`backup 164 B`), values, selection and MOKA 4 confirmed by the user.
- Rollback to a1cd672 shows the old values; re-upgrade logs `5 profiles (loaded) ... backup 164 B`, the edits made in the new firmware are kept.
- Only some legacy keys present (weight0, weight2, profile): missing keys fall back to the factory defaults.
- MOKA 4 weight mode 21.2 g (final 21.27 g) and time mode 32 s complete, logged with `profile=3`.
- Memory at 8 profiles: list ~5.9 KB internal + ~10.9 KB PSRAM (~17 KB total, i.e. the Waveshare internal cost), keyboard page ~2.5 KB total; both freed on leave. Six open/close cycles return to identical free values (no leak). Lowest internal free seen on the bench: 9184 B.
- PSRAM steering off on the Guition bench is not a usable proxy: the bench then fails at boot in BLE init (`BLE_INIT: Malloc failed`) before the editor exists.
