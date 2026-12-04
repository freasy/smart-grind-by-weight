#pragma once
#include <lvgl.h>
#include <cstdint>
#include "../../config/constants.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include "../ui_metrics.h"

// Building blocks of the landscape pages of the big display (800x480, Guition):
// SettingsScreen, ProfilesScreen and the pages that follow them.
//
// On the Guition every allocation of 32 B or less stays in internal RAM
// (HW_MALLOC_INTERNAL_BELOW_BYTES), which Bluetooth needs, and LVGL's local
// styles, style lists, label texts and event descriptors are exactly that size.
// So every page follows the same rules:
// - Look: shared constant styles (LV_STYLE_CONST_INIT, in flash, no heap), never
//   lv_obj_set_style_*(). The generic ones are below; a page defines its own in
//   <page>_screen_styles.cpp with LANDSCAPE_STYLE().
// - Texts: fixed texts are string literals, not copied (create_label);
//   changing texts are copied only when they change (set_label_text_if_changed).
// - Input: one LVGL event registration per page, on its root. Every container
//   and button made here passes its input up to it (event bubbling); labels take
//   no touch, so a tap on a label belongs to its parent. The control is
//   lv_event_get_target_obj(e), not the current target.
// - Pressing a control also puts every container above it in LV_STATE_PRESSED
//   (LVGL's class handler runs on each bubbling level): give a container a
//   PRESSED style only if it is a control itself (e.g. a list row).
// - Nothing scrolls: containers are not scrollable and every page fits the screen.
// - Toggles are states (lv_obj_set_state with a style for that state), so no
//   style list changes after an object is created.
// - A page exists only while it is shown: create it on entering its UI state,
//   delete its root on leaving, never from inside its own event (lv_async_call).
namespace landscape_page {

// Sizes in real pixels of the 800x480 panel (UI_PX marks them as design sizes).
constexpr int32_t kTouchSizePx = 44;  // smallest touch target
constexpr int32_t kTopBarHeightPx = 52;
constexpr int32_t kStatusIconSpacePx = 80;  // the BLE and warning icons sit in the top bar's right corner
constexpr int32_t kSeparatorWidthPx = 1;
constexpr uint32_t kSeparatorColor = 0x333333;

// lv_color_hex() is not constexpr; constant styles need their colours at compile time.
constexpr lv_color_t rgb(uint32_t hex) {
    return lv_color_t{static_cast<uint8_t>(hex & 0xFF), static_cast<uint8_t>((hex >> 8) & 0xFF),
                      static_cast<uint8_t>((hex >> 16) & 0xFF)};
}

// ---- Generic styles ----------------------------------------------------------
// Text font and colour are inherited: the root sets Montserrat 16 and kPlain
// white text, so only labels with their own look get a style.
extern const lv_style_t kPlain;        // every container: no card look (bg, border, radius, padding, gaps), white text
extern const lv_style_t kRoot;         // page root: full screen, flex column, Montserrat 16
extern const lv_style_t kTopBar;       // title row: kTopBarHeightPx, right corner free for the status icons
extern const lv_style_t kSpacer;       // takes the free width of a flex row (pushes what follows to the right)
extern const lv_style_t kPageButton;   // flat dark button, centred label; add a role style for size and colour
extern const lv_style_t kTitle;        // page title (Montserrat 28)
extern const lv_style_t kHint;         // warning-coloured note, e.g. "Needs a load cell"
extern const lv_style_t kUnavailable;  // greyed (half opacity): style_as_unavailable_shared(), or for LV_STATE_DISABLED

// ---- Widgets -----------------------------------------------------------------

// The page root on the active screen: kPlain + kRoot, not scrollable, behind
// the screens created at boot (all hidden while a page shows), so the status
// icons, the blocking overlay and the dialogs stay on top. It carries the
// page's one event registration (`on_event` for every code, LV_EVENT_ALL,
// with `user_data` as event user data) and `page` as object user data, so
// on_event finds its page with lv_obj_get_user_data(lv_event_get_current_target_obj(e)).
// Input does not bubble past it. Delete it to delete the page.
lv_obj_t* create_root(lv_event_cb_t on_event, void* page, void* user_data);
// A container with kPlain + `look`: not scrollable, passes input up.
lv_obj_t* create_container(lv_obj_t* parent, const lv_style_t& look);
// `text` must outlive the label (string literals): it is not copied. A label
// whose text changes starts with "" and gets set_label_text_if_changed().
lv_obj_t* create_label(lv_obj_t* parent, const char* text, const lv_style_t* look = nullptr);
// A kPageButton + `role` button with a label (`text` not copied); passes input up.
lv_obj_t* create_page_button(lv_obj_t* parent, const char* text, const lv_style_t& role);
// lv_label_set_text() copies and redraws even the same text; this skips that.
void set_label_text_if_changed(lv_obj_t* label, const char* text);

}  // namespace landscape_page

// ---- Style definitions (for <page>_screen_styles.cpp) ------------------------

// Flex layout; rows centre their items vertically. A row that does not wrap has
// one track, only as tall as its tallest child: cross_place centres the items in
// that track, and the track place CENTER puts the track in the middle of the box,
// so a label in a taller button or row sits in its vertical middle. (Content-sized
// boxes have no free space: LVGL places their track at the start anyway.)
#define LANDSCAPE_FLEX(flow, main_place, cross_place)                                               \
    LV_STYLE_CONST_LAYOUT(LV_LAYOUT_FLEX), LV_STYLE_CONST_FLEX_FLOW(flow),                          \
        LV_STYLE_CONST_FLEX_MAIN_PLACE(main_place), LV_STYLE_CONST_FLEX_CROSS_PLACE(cross_place),   \
        LV_STYLE_CONST_FLEX_TRACK_PLACE(LV_FLEX_ALIGN_CENTER)
#define LANDSCAPE_FLEX_ROW(main_place) LANDSCAPE_FLEX(LV_FLEX_FLOW_ROW, main_place, LV_FLEX_ALIGN_CENTER)
#define LANDSCAPE_FLEX_COLUMN(cross_place) LANDSCAPE_FLEX(LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_START, cross_place)

#define LANDSCAPE_PAD(top, bottom, left, right)                                                     \
    LV_STYLE_CONST_PAD_TOP(UI_PX(top)), LV_STYLE_CONST_PAD_BOTTOM(UI_PX(bottom)),                   \
        LV_STYLE_CONST_PAD_LEFT(UI_PX(left)), LV_STYLE_CONST_PAD_RIGHT(UI_PX(right))

#define LANDSCAPE_BORDER(side, width, color)                                                        \
    LV_STYLE_CONST_BORDER_SIDE(side), LV_STYLE_CONST_BORDER_WIDTH(UI_PX(width)),                    \
        LV_STYLE_CONST_BORDER_COLOR(landscape_page::rgb(color))
// The thin line between the parts of a page.
#define LANDSCAPE_SEPARATOR(side)                                                                   \
    LANDSCAPE_BORDER(side, landscape_page::kSeparatorWidthPx, landscape_page::kSeparatorColor)

// An opaque background.
#define LANDSCAPE_FILL(color) LV_STYLE_CONST_BG_COLOR(landscape_page::rgb(color)), LV_STYLE_CONST_BG_OPA(LV_OPA_COVER)

// Defines the constant style `name` from its property list.
#define LANDSCAPE_STYLE(name, ...)                                                                  \
    namespace {                                                                                     \
    constexpr lv_style_const_prop_t name##Props[] = {__VA_ARGS__, LV_STYLE_CONST_PROPS_END};        \
    }                                                                                               \
    LV_STYLE_CONST_INIT(name, name##Props)

#endif  // HW_DISPLAY_NATIVE_LAYOUT
