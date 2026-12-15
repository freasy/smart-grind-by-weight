#pragma once
#include <lvgl.h>
#include "../../config/constants.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include <cstdint>
#include "../../controllers/grind_mode.h"
#include "../screens/number_pad.h"
#include "../screens/profiles_screen.h"

class UIManager;
class ProfileController;
enum class UIState;

// Drives the landscape Profiles page (ProfilesScreen) of the big display: pick
// a profile on the left, then rename it, change its weight, time and grinder setting with - / +
// (a tap is one step, a hold repeats like the EDIT screen) or type them on the
// number pad (a tap on the number), add or delete
// profiles. A row tap only picks the profile to edit; the dashboard's active
// profile stays. The page exists only while UIState::PROFILES shows: it is
// built from ProfileController on entry and deleted when the state is left.
//
// Saving: a target changes in ProfileController at once and is written to NVS
// USER_PROFILE_AUTOSAVE_DELAY_MS after the last change, or at once when
// another profile is picked, Rename / Add / Delete is used or the page is left
// (a running hold stops first). The ready-screen tabs follow once, when the
// page is left after a change. Only created together with the landscape dashboard.
class ProfilesUIController {
public:
    explicit ProfilesUIController(UIManager* manager);

    // Builds the page on PROFILES and deletes it on every other state.
    void on_state_changed(UIState new_state);
    // True while the name keyboard or the number pad is open (the screensaver stays off).
    bool keyboard_open() const { return screen_.is_keyboard_open() || number_pad_.is_open(); }

private:
    // Leaving the page or closing the keyboard deletes the object whose event
    // asked for it, so these run on the next LVGL cycle (run_after_event).
    enum class DeferredAction : uint8_t {
        NONE,
        BACK,            // to the settings page, or to the dashboard when opened there
        CONFIRM_DELETE,  // the Delete dialog (UIState::CONFIRM)
        CLOSE_KEYBOARD,  // Cancel, or OK without a new name
        FINISH_RENAME,   // OK with a new name: close the keyboard, show the name
    };

    void open_page();
    void close_page();
    // Fills the list and the editor from ProfileController.
    void show_profiles();
    // Brings the (hidden) ready-screen tabs up to date once the page is left.
    void apply_changes_to_ready_screen();

    void handle_event(lv_event_t* e);
    void handle_click(ProfilesControl control, int row);
    void select_profile(int index);

    // What a - / + pair changes.
    enum class Value : uint8_t { WEIGHT, TIME, GRINDER };

    // - / +: which value and direction a control steps (false: not a step
    // control, or Weight without a load cell).
    bool step_of(ProfilesControl control, Value* value, int* direction) const;
    void change_value(Value value, int steps);
    void change_target(GrindMode mode, int steps);
    void change_grinder_setting(int steps);
    // The new value shows at once; NVS is written by the autosave.
    void set_target(GrindMode mode, float target);
    void set_grinder_setting(int setting);
    void open_number_pad(Value value);
    void apply_typed_number();
    void start_jog(Value value, int direction);
    void stop_jog();
    static void on_jog_steps(void* context, int signed_steps);

    // Autosave: a one-shot LVGL timer, restarted by every change; flush writes
    // a pending change at once. The timer lives only while the page shows.
    void schedule_save();
    void flush_pending_save();
    void delete_save_timer();
    static void on_save_timer(lv_timer_t* timer);

    void add_profile();
    void open_keyboard();
    void close_keyboard();
    void handle_key();
    void save_name();
    void request_delete();

    // Runs `action` on the next LVGL cycle, if the page still shows. One at a
    // time: until it has run, the page takes no other input.
    void run_after_event(DeferredAction action);
    static void run_deferred_action(void* user_data);
    static void on_page_event(lv_event_t* e);

    ProfileController& profiles() const;

    UIManager* ui_manager_;
    ProfilesScreen screen_;
    NumberPad number_pad_;
    Value typed_value_ = Value::WEIGHT;  // what the number pad changes
    bool time_only_ = false;      // no load cell: Weight is greyed
    int editing_index_ = 0;       // the profile in the editor (the highlighted row)
    bool upper_case_ = true;      // name keyboard shift
    Value jog_value_ = Value::WEIGHT;
    bool jog_active_ = false;     // this page's hold of - / + drives the shared jog
    lv_timer_t* save_timer_ = nullptr;
    bool save_pending_ = false;   // a value changed and is not written yet
    bool list_changed_ = false;     // names or count changed: the ready tabs are rebuilt on leaving
    bool targets_changed_ = false;  // a target changed: the ready tab values are refreshed on leaving
    // The Delete dialog (CONFIRM) returns to this page: it keeps the edited
    // profile (Cancel) or the active one (deleted) instead of starting over.
    bool returning_from_delete_ = false;
    DeferredAction deferred_action_ = DeferredAction::NONE;
};

#endif  // HW_DISPLAY_NATIVE_LAYOUT
