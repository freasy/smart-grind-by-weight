#pragma once
#include <lvgl.h>
#include "../../config/constants.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include "profile_editor_item.h"

// What a touch on the Profiles page hit (ProfilesScreen::control_of).
enum class ProfilesControl {
    NONE,          // no control, or one that is greyed out ("+ Add" at the limit, Weight without a load cell)
    BACK,          // "< Settings" or "< Home"
    ADD,           // "+ Add"
    ROW,           // a profile row; control_of() reports its index
    RENAME,
    WEIGHT_MINUS,
    WEIGHT_PLUS,
    TIME_MINUS,
    TIME_PLUS,
    GRINDER_MINUS,
    GRINDER_PLUS,
    WEIGHT_VALUE,  // the number between - and +: opens the number pad
    TIME_VALUE,
    GRINDER_VALUE,
    DELETE,
    KEY_CANCEL,    // keyboard top bar: "< Cancel"
    KEY_OK,        // keyboard top bar: OK
    KEYBOARD,      // a key: LV_EVENT_VALUE_CHANGED; lv_buttonmatrix_get_selected_button(keyboard()) tells which
};

// Landscape Profiles page of the big display (800x480): every profile in a
// list on the left, the one being edited on the right (name + Rename, Weight,
// Time and Grinder with - / +, Delete), and a full-width name keyboard over the page.
//
//   < Settings   Profiles                            [8 of 8] [+ Add]  (icons)
//   SINGLE           9.0g • 5.0s | DOUBLE                      [Rename]
//  |DOUBLE •        18.0g • 10.0s| [ - ]     WEIGHT 18.0g        [ + ]
//   CUSTOM          21.5g • 12.0s| [ - ]     TIME   10.0s        [ + ]
//                                | [ - ]     GRINDER  30         [ + ]
//                                | Saved automatically.        [Delete]
//
// Pure view: the page exists only while it is shown (create / destroy), the
// keyboard only while it is open; ProfilesUIController fills both and reacts
// to input. It is built from the landscape page blocks (landscape_page.h:
// constant styles, fixed texts not copied, one event registration, nothing
// scrolls) and its own styles (profiles_screen_styles.h): the page costs as
// little internal RAM and drawing as possible.
//
// Input: one LVGL event registration on the page root; every control passes
// its input up to it (event bubbling), the keyboard included (it is a child of
// the root). `on_event` gets LV_EVENT_CLICKED, SHORT_CLICKED, LONG_PRESSED,
// RELEASED, PRESS_LOST and VALUE_CHANGED with `user_data` as event user data;
// control_of(lv_event_get_target_obj(e), &row) tells what was hit. - / + step
// on SHORT_CLICKED (a hold sends LONG_PRESSED, then RELEASED or PRESS_LOST),
// keys on VALUE_CHANGED, everything else on CLICKED.
// Never call destroy() or close_keyboard() inside that event, nor show_list()
// inside a row's: they delete the object the event is running on. Defer them
// (lv_async_call), as SettingsUIController does.
class ProfilesScreen {
public:
    // Builds the page on the active screen, behind the boot-time screens (all
    // hidden while it shows), so the status icons and dialogs stay on top.
    // `time_only` (no load cell) greys the Weight block with a hint, and the
    // rows show the time only. The list and the editor stay empty until
    // show_list() / show_editor().
    void create(lv_event_cb_t on_event, void* user_data, bool time_only);
    // Deletes the page and the keyboard. Safe before create() and when called twice.
    void destroy();
    bool is_created() const { return widgets_.root != nullptr; }
    // Where the number pad opens.
    lv_obj_t* root() const { return widgets_.root; }
    // "< Home" instead of "< Settings": opened from the dashboard.
    void set_back_to_home(bool home);

    // The control `target` belongs to. For ROW, `row_index` (may be null) gets
    // the row's profile index; it is -1 for every other control.
    ProfilesControl control_of(lv_obj_t* target, int* row_index) const;

    // Rebuilds the list: one row per item (at most USER_PROFILE_MAX_COUNT),
    // the item's `selected` profile (the dashboard's active one) in blue with a
    // dot, row `editing_index` highlighted. Without `can_add`, "+ Add" is
    // greyed (control_of() reports NONE for it) with "<count> of
    // HW_MAX_PROFILES" next to it.
    void show_list(const ProfileEditorItem items[], int count, int editing_index, bool can_add);
    // Moves the highlight; only the two rows involved change.
    void set_editing_row(int index);
    // Fills the editor with the profile being edited. Without `can_delete`
    // (the last profile), a note replaces the Delete button.
    void show_editor(const ProfileEditorItem& item, bool can_delete);
    // New targets of profile `index`: its row and, when it is the row being
    // edited, the editor's values. Unchanged texts are not redrawn.
    void update_targets(int index, float weight, float time_seconds);
    // The edited profile's grinder setting in the editor (the rows have no room for it).
    void show_grinder_setting(uint8_t setting);

    // Name keyboard over the whole page: "< Cancel", "Name", OK, a text field
    // (USER_PROFILE_NAME_MAX_CHARS, name_keyboard::kAcceptedChars) holding
    // `name` with the cursor at the end, and the keys (upper case, no error
    // border). Opening it again only resets these.
    void open_keyboard(const char* name);
    // Deletes the keyboard (the page shows again). Safe when it is closed.
    void close_keyboard();
    bool is_keyboard_open() const { return keyboard_.root != nullptr; }
    void set_keyboard_upper_case(bool upper_case);
    // Red border instead of the blue one (empty name).
    void set_name_error(bool error);
    // The text field's text; "" while the keyboard is closed.
    const char* name_text() const;
    // Key matrix and text field while the keyboard is open, else null.
    lv_obj_t* keyboard() const { return keyboard_.keys; }
    lv_obj_t* name_textarea() const { return keyboard_.name_field; }

private:
    // Every object of the page; destroy() resets them all at once.
    struct Widgets {
        lv_obj_t* root = nullptr;
        lv_obj_t* back_button = nullptr;
        lv_obj_t* limit_note = nullptr;
        lv_obj_t* add_button = nullptr;
        lv_obj_t* list = nullptr;
        lv_obj_t* rows[USER_PROFILE_MAX_COUNT] = {};
        lv_obj_t* row_targets[USER_PROFILE_MAX_COUNT] = {};
        lv_obj_t* editor_name = nullptr;
        lv_obj_t* rename_button = nullptr;
        lv_obj_t* weight_minus = nullptr;
        lv_obj_t* weight_value = nullptr;
        lv_obj_t* weight_plus = nullptr;
        lv_obj_t* time_minus = nullptr;
        lv_obj_t* time_value = nullptr;
        lv_obj_t* time_plus = nullptr;
        lv_obj_t* grinder_minus = nullptr;
        lv_obj_t* grinder_value = nullptr;
        lv_obj_t* grinder_plus = nullptr;
        lv_obj_t* delete_button = nullptr;
        lv_obj_t* last_profile_note = nullptr;
    };

    // The keyboard's objects; it exists only while open.
    struct Keyboard {
        lv_obj_t* root = nullptr;
        lv_obj_t* cancel_button = nullptr;
        lv_obj_t* ok_button = nullptr;
        lv_obj_t* name_field = nullptr;
        lv_obj_t* keys = nullptr;
    };

    void create_top_bar(lv_obj_t* parent);
    void create_editor(lv_obj_t* parent);
    lv_obj_t* create_value_stepper(lv_obj_t* parent, const char* caption, lv_obj_t** minus, lv_obj_t** value,
                                   lv_obj_t** plus);
    void create_row(int index, const ProfileEditorItem& item);
    void create_keyboard();
    void reset_keyboard(const char* name);
    void set_add_available(bool available, int count);
    void show_values(float weight, float time_seconds);
    bool is_row(int index) const { return index >= 0 && index < row_count_; }

    // The page's one event callback (on the root): passes the input codes on to
    // on_event_ (landscape_page::forward_input).
    static void on_root_event(lv_event_t* e);

    lv_event_cb_t on_event_ = nullptr;
    Widgets widgets_{};
    Keyboard keyboard_{};
    int row_count_ = 0;
    int editing_index_ = -1;
    bool time_only_ = false;
};

#endif  // HW_DISPLAY_NATIVE_LAYOUT
