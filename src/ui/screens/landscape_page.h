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

// The stepper (create_stepper) and other boxes with its look (LANDSCAPE_CARD).
constexpr int32_t kStepperHeightPx = 112;
constexpr int32_t kStepperPadHorPx = 12;
constexpr int32_t kStepButtonSizePx = 76;  // - and +
constexpr int32_t kCardRadiusPx = 14;      // the box and its - / +
constexpr int32_t kCardBorderPx = 1;
constexpr uint32_t kCardColor = 0x111111;
constexpr uint32_t kCardBorderColor = 0x2C2C2C;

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
extern const lv_style_t kBackButton;   // kPageButton role: "< Settings", "< Cancel" left of the title, flat text
extern const lv_style_t kTitle;        // page title (Montserrat 28)
extern const lv_style_t kHint;         // warning-coloured note, e.g. "Needs a load cell"
extern const lv_style_t kUnavailable;  // greyed (half opacity): style_as_unavailable_shared(), or for LV_STATE_DISABLED

// The stepper's parts (create_stepper). The caption and value looks also suit
// other captioned values.
extern const lv_style_t kStepper;       // the box: full width, - value + side by side
extern const lv_style_t kStepperValue;  // caption above the value, between - and +
extern const lv_style_t kStepButton;    // kPageButton role: - and +
extern const lv_style_t kValueCaption;  // "WEIGHT", "KNOWN WEIGHT": grey, letter-spaced
extern const lv_style_t kValue;         // large value (Montserrat 56)
extern const lv_style_t kTapValue;      // on top of a value: thin frame, a tap opens the number pad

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
// A stepper, full width:  [ - ]  CAPTION / value  [ + ]  in a dark rounded box.
// `caption` is not copied; the value label starts empty (set_label_text_if_changed).
// Returns the box; - and + pass their input up.
lv_obj_t* create_stepper(lv_obj_t* parent, const char* caption, lv_obj_t** minus, lv_obj_t** value,
                         lv_obj_t** plus);
// The touch area of a stepper's value (between - and +): the target of a tap on the number.
lv_obj_t* stepper_value_area(lv_obj_t* value);
// A back button's text: "< Home" when the page was opened from the main screen, else "< Settings".
void set_back_to_home(lv_obj_t* back_button, bool home);
// lv_label_set_text() copies and redraws even the same text; this skips that.
void set_label_text_if_changed(lv_obj_t* label, const char* text);
// For a fixed text that changes (e.g. with a step): not copied, and not redrawn
// when it already shows (lv_label_set_text_static() redraws even the same text).
// `text` must outlive the label (string literals).
void set_static_text_if_changed(lv_obj_t* label, const char* text);

// ---- Input -------------------------------------------------------------------
// For pages whose controller handles all their input. In the root's callback
// (create_root), page_of<Page>(e) is the page, and forward_input() passes the
// input codes to the controller's callback: CLICKED, SHORT_CLICKED,
// LONG_PRESSED, RELEASED, PRESS_LOST and VALUE_CHANGED, with the root's event
// user data. Drawing, layout and every other code stop there.
bool is_input_event(lv_event_code_t code);
void forward_input(lv_event_t* e, lv_event_cb_t on_input);
// Call it when something that covers the page opens or closes (number pad, name
// keyboard): for a moment, forward_input() then drops a tap in the same place, so that the
// second half of a double tap does not hit what appears under the finger. RELEASED and
// PRESS_LOST still pass.
void drop_double_tap();
template <typename Page>
Page* page_of(lv_event_t* e) {
    return static_cast<Page*>(lv_obj_get_user_data(lv_event_get_current_target_obj(e)));
}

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

// The stepper's dark rounded box with a thin border, for boxes that look like it.
#define LANDSCAPE_CARD                                                                              \
    LANDSCAPE_FILL(landscape_page::kCardColor), LV_STYLE_CONST_RADIUS(UI_PX(landscape_page::kCardRadiusPx)), \
        LANDSCAPE_BORDER(LV_BORDER_SIDE_FULL, landscape_page::kCardBorderPx, landscape_page::kCardBorderColor)

// Defines the constant style `name` from its property list.
#define LANDSCAPE_STYLE(name, ...)                                                                  \
    namespace {                                                                                     \
    constexpr lv_style_const_prop_t name##Props[] = {__VA_ARGS__, LV_STYLE_CONST_PROPS_END};        \
    }                                                                                               \
    LV_STYLE_CONST_INIT(name, name##Props)

#endif  // HW_DISPLAY_NATIVE_LAYOUT
