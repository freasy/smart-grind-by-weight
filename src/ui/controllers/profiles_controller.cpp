#include "profiles_controller.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include <cstdio>
#include <cstring>
#include "../../controllers/grind_mode_traits.h"
#include "../../system/heap_log.h"
#include "../screens/name_keyboard_maps.h"
#include "../ui_manager.h"
#include "jog_adjust_controller.h"
#include "ready_controller.h"

ProfilesUIController::ProfilesUIController(UIManager* manager)
    : ui_manager_(manager) {}

ProfileController& ProfilesUIController::profiles() const {
    return *ui_manager_->get_profile_controller();
}

void ProfilesUIController::on_state_changed(UIState new_state) {
    if (new_state == UIState::PROFILES) {
        if (!screen_.is_created()) {
            open_page();
        }
        return;
    }

    close_page();
    if (new_state == UIState::CONFIRM && returning_from_delete_) {
        return;  // the Delete dialog comes back here: the ready screen waits for the final leave
    }
    returning_from_delete_ = false;
    apply_changes_to_ready_screen();
}

// ---- Page ---------------------------------------------------------------------

void ProfilesUIController::open_page() {
    const HardwareManager* hardware = ui_manager_->get_hardware_manager();
    time_only_ = hardware && !hardware->has_load_cell();
    if (!returning_from_delete_) {
        editing_index_ = profiles().get_current_profile();  // the dashboard's active profile
    }
    returning_from_delete_ = false;

    screen_.create(on_page_event, this, time_only_);
    screen_.set_back_to_home(ui_manager_->profiles_opened_from_dashboard());
    show_profiles();
    log_internal_heap("profiles page opened");
}

// Every way out of PROFILES ends here (Back, the Delete dialog, the OTA /
// export screen, ...): nothing of the page survives it.
void ProfilesUIController::close_page() {
    if (!screen_.is_created()) {
        return;
    }
    stop_jog();
    flush_pending_save();
    delete_save_timer();
    if (deferred_action_ != DeferredAction::NONE) {
        lv_async_call_cancel(run_deferred_action, this);
        deferred_action_ = DeferredAction::NONE;
    }
    close_keyboard();
    number_pad_.close();
    screen_.destroy();
    log_internal_heap("profiles page closed");
}

void ProfilesUIController::show_profiles() {
    const ProfileController& profiles = this->profiles();
    int count = profiles.get_profile_count();
    if (count > USER_PROFILE_MAX_COUNT) {
        count = USER_PROFILE_MAX_COUNT;
    }
    if (count <= 0) {
        return;  // the list always keeps one profile
    }
    if (editing_index_ < 0 || editing_index_ >= count) {
        editing_index_ = profiles.get_current_profile();
    }

    ProfileEditorItem items[USER_PROFILE_MAX_COUNT];
    for (int i = 0; i < count; ++i) {
        items[i] = make_profile_editor_item(profiles, i);
    }
    screen_.show_list(items, count, editing_index_, profiles.can_add_profile());
    screen_.show_editor(items[editing_index_], profiles.can_delete_profile());
}

// The landscape layout shows the dashboard instead of the ready screen, but
// the dashboard's profile selection goes through the ready screen's tabs.
void ProfilesUIController::apply_changes_to_ready_screen() {
    ReadyUIController* ready = ui_manager_->ready_controller_.get();
    if (ready && list_changed_) {
        // Same selection as the dashboard (DashboardUIController::enter_ready).
        ui_manager_->set_current_tab(profiles().get_current_profile());
        ready->rebuild_profiles();  // names and count, then the targets
    } else if (ready && targets_changed_) {
        ready->refresh_profiles();
    }
    list_changed_ = false;
    targets_changed_ = false;
}

// ---- Input --------------------------------------------------------------------

void ProfilesUIController::on_page_event(lv_event_t* e) {
    if (auto* controller = static_cast<ProfilesUIController*>(lv_event_get_user_data(e))) {
        controller->handle_event(e);
    }
}

void ProfilesUIController::handle_event(lv_event_t* e) {
    const lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
        stop_jog();  // a hold of - / + ends (any other control: nothing running)
        return;
    }
    if (deferred_action_ != DeferredAction::NONE) {
        return;  // leaving or closing the keyboard on the next cycle
    }
    if (number_pad_.is_open()) {
        if (number_pad_.handle_event(e) == NumberPad::Result::OK) {
            apply_typed_number();
        }
        return;
    }

    int row = -1;
    const ProfilesControl control = screen_.control_of(lv_event_get_target_obj(e), &row);
    Value value = Value::WEIGHT;
    int direction = 0;

    switch (code) {
        case LV_EVENT_SHORT_CLICKED:  // - / +: one step (a hold sends LONG_PRESSED instead)
            if (step_of(control, &value, &direction)) {
                change_value(value, direction);
            }
            break;
        case LV_EVENT_LONG_PRESSED:
            if (step_of(control, &value, &direction)) {
                start_jog(value, direction);
            }
            break;
        case LV_EVENT_CLICKED:
            handle_click(control, row);
            break;
        case LV_EVENT_VALUE_CHANGED:
            if (control == ProfilesControl::KEYBOARD) {
                handle_key();
            }
            break;
        default:
            break;
    }
}

void ProfilesUIController::handle_click(ProfilesControl control, int row) {
    switch (control) {
        case ProfilesControl::BACK:
            flush_pending_save();
            run_after_event(DeferredAction::BACK);
            break;
        case ProfilesControl::ADD:
            add_profile();
            break;
        case ProfilesControl::ROW:
            select_profile(row);
            break;
        case ProfilesControl::RENAME:
            flush_pending_save();
            open_keyboard();
            break;
        case ProfilesControl::WEIGHT_VALUE:
            open_number_pad(Value::WEIGHT);
            break;
        case ProfilesControl::TIME_VALUE:
            open_number_pad(Value::TIME);
            break;
        case ProfilesControl::GRINDER_VALUE:
            open_number_pad(Value::GRINDER);
            break;
        case ProfilesControl::DELETE:
            flush_pending_save();
            run_after_event(DeferredAction::CONFIRM_DELETE);
            break;
        case ProfilesControl::KEY_CANCEL:
            run_after_event(DeferredAction::CLOSE_KEYBOARD);
            break;
        case ProfilesControl::KEY_OK:
            save_name();
            break;
        default:
            break;  // - / + step on SHORT_CLICKED, keys on VALUE_CHANGED
    }
}

// Picks the profile to edit; the dashboard's active profile stays.
void ProfilesUIController::select_profile(int index) {
    const ProfileController& profiles = this->profiles();
    if (index < 0 || index >= profiles.get_profile_count() || index == editing_index_) {
        return;
    }
    flush_pending_save();
    editing_index_ = index;
    screen_.set_editing_row(index);
    screen_.show_editor(make_profile_editor_item(profiles, index), profiles.can_delete_profile());
}

// ---- Weight, time and grinder setting ------------------------------------------

bool ProfilesUIController::step_of(ProfilesControl control, Value* value, int* direction) const {
    switch (control) {
        case ProfilesControl::WEIGHT_MINUS:
        case ProfilesControl::WEIGHT_PLUS:
            if (time_only_) {
                return false;  // greyed: no load cell
            }
            *value = Value::WEIGHT;
            *direction = (control == ProfilesControl::WEIGHT_PLUS) ? 1 : -1;
            return true;
        case ProfilesControl::TIME_MINUS:
        case ProfilesControl::TIME_PLUS:
            *value = Value::TIME;
            *direction = (control == ProfilesControl::TIME_PLUS) ? 1 : -1;
            return true;
        case ProfilesControl::GRINDER_MINUS:
        case ProfilesControl::GRINDER_PLUS:
            *value = Value::GRINDER;
            *direction = (control == ProfilesControl::GRINDER_PLUS) ? 1 : -1;
            return true;
        default:
            return false;
    }
}

void ProfilesUIController::change_value(Value value, int steps) {
    if (value == Value::GRINDER) {
        change_grinder_setting(steps);
    } else {
        change_target(value == Value::WEIGHT ? GrindMode::WEIGHT : GrindMode::TIME, steps);
    }
}

// `steps` fine steps of the EDIT screen, clamped to the target limits. The
// value changes at once; NVS is written by the autosave.
void ProfilesUIController::change_target(GrindMode mode, int steps) {
    const ProfileController& profiles = this->profiles();
    const float current = get_profile_target(profiles, mode, editing_index_);
    set_target(mode, clamp_profile_target(profiles, mode, current + steps * get_grind_mode_traits(mode).fine_increment));
}

void ProfilesUIController::set_target(GrindMode mode, float target) {
    ProfileController& profiles = this->profiles();
    if (target == get_profile_target(profiles, mode, editing_index_)) {
        return;  // at a limit, or the same number typed
    }
    set_profile_target(profiles, mode, editing_index_, target, false);
    screen_.update_targets(editing_index_, profiles.get_profile_weight(editing_index_),
                           profiles.get_profile_time(editing_index_));
    targets_changed_ = true;
    schedule_save();
}

// One click per step, down to "not set". The first + on a profile without a
// setting starts at USER_GRINDER_SETTING_START instead of counting up from 1.
void ProfilesUIController::change_grinder_setting(int steps) {
    const int current = profiles().get_grinder_setting(editing_index_);
    int setting = current + steps;
    if (current == 0 && steps > 0) {
        setting = USER_GRINDER_SETTING_START;
    }
    if (setting < 0) {
        setting = 0;
    } else if (setting > USER_GRINDER_SETTING_MAX) {
        setting = USER_GRINDER_SETTING_MAX;
    }
    set_grinder_setting(setting);
}

void ProfilesUIController::set_grinder_setting(int setting) {
    ProfileController& profiles = this->profiles();
    if (setting == profiles.get_grinder_setting(editing_index_)) {
        return;  // at a limit, or the same number typed
    }
    profiles.set_grinder_setting(editing_index_, static_cast<uint8_t>(setting), false);
    screen_.show_grinder_setting(static_cast<uint8_t>(setting));
    schedule_save();
}

// ---- Number pad ---------------------------------------------------------------

void ProfilesUIController::open_number_pad(Value value) {
    const ProfileController& profiles = this->profiles();
    const char* title = "Weight";
    const char* format = "%g to %g g";
    NumberEntry::Limits limits{USER_MIN_TARGET_WEIGHT_G, USER_MAX_TARGET_WEIGHT_G, true};
    float current = profiles.get_profile_weight(editing_index_);
    if (value == Value::TIME) {
        title = "Time";
        format = "%g to %g s";
        limits = {USER_MIN_TARGET_TIME_S, USER_MAX_TARGET_TIME_S, true};
        current = profiles.get_profile_time(editing_index_);
    } else if (value == Value::GRINDER) {
        title = "Grinder";
        format = "%g to %g clicks, 0 = not set";
        limits = {0.0f, USER_GRINDER_SETTING_MAX, false};
        current = profiles.get_grinder_setting(editing_index_);
    }
    char limits_text[48];
    std::snprintf(limits_text, sizeof(limits_text), format, value == Value::GRINDER ? 1.0f : limits.min, limits.max);

    typed_value_ = value;
    number_pad_.open(screen_.root(), title, profiles.get_profile_name(editing_index_), limits_text, current, limits);
}

void ProfilesUIController::apply_typed_number() {
    switch (typed_value_) {
        case Value::WEIGHT:
            set_target(GrindMode::WEIGHT, number_pad_.value());
            break;
        case Value::TIME:
            set_target(GrindMode::TIME, number_pad_.value());
            break;
        case Value::GRINDER:
            set_grinder_setting(static_cast<int>(number_pad_.value()));
            break;
    }
}

// ---- Hold of - / + ------------------------------------------------------------

void ProfilesUIController::start_jog(Value value, int direction) {
    JogAdjustController* jog = ui_manager_->jog_adjust_controller_.get();
    if (!jog) {
        return;
    }
    jog_value_ = value;
    jog_active_ = true;
    jog->start(direction, on_jog_steps, this);
}

void ProfilesUIController::stop_jog() {
    if (!jog_active_) {
        return;
    }
    jog_active_ = false;
    if (JogAdjustController* jog = ui_manager_->jog_adjust_controller_.get()) {
        jog->stop();
    }
}

void ProfilesUIController::on_jog_steps(void* context, int signed_steps) {
    auto* controller = static_cast<ProfilesUIController*>(context);
    if (controller && controller->jog_active_) {
        // The jog speeds up by taking more steps at once. For the grinder, one click
        // each time is fast enough, and the user can still stop on a number.
        const bool single_steps = controller->jog_value_ == Value::GRINDER;
        const int direction = signed_steps > 0 ? 1 : -1;
        controller->change_value(controller->jog_value_, single_steps ? direction : signed_steps);
    }
}

// ---- Autosave -----------------------------------------------------------------

void ProfilesUIController::schedule_save() {
    save_pending_ = true;
    if (!save_timer_) {
        save_timer_ = lv_timer_create(on_save_timer, USER_PROFILE_AUTOSAVE_DELAY_MS, this);
        if (!save_timer_) {
            flush_pending_save();  // no timer: write at once
            return;
        }
    }
    lv_timer_reset(save_timer_);  // the delay counts from the last change
    lv_timer_resume(save_timer_);
}

void ProfilesUIController::flush_pending_save() {
    if (save_timer_) {
        lv_timer_pause(save_timer_);
    }
    if (!save_pending_) {
        return;
    }
    save_pending_ = false;
    profiles().save_profiles();
}

void ProfilesUIController::delete_save_timer() {
    if (save_timer_) {
        lv_timer_delete(save_timer_);
        save_timer_ = nullptr;
    }
}

void ProfilesUIController::on_save_timer(lv_timer_t* timer) {
    if (auto* controller = static_cast<ProfilesUIController*>(lv_timer_get_user_data(timer))) {
        controller->flush_pending_save();  // also pauses the timer until the next change
    }
}

// ---- Add, rename, delete ------------------------------------------------------

// The new profile copies the targets of the profile being edited, is selected
// and gets its name right away.
void ProfilesUIController::add_profile() {
    ProfileController& profiles = this->profiles();
    if (!profiles.can_add_profile()) {
        return;  // "+ Add" is greyed at the limit
    }
    flush_pending_save();
    const int index = profiles.add_profile(editing_index_);
    if (index < 0) {
        return;
    }
    list_changed_ = true;
    editing_index_ = index;
    show_profiles();
    open_keyboard();
}

void ProfilesUIController::open_keyboard() {
    upper_case_ = true;  // open_keyboard() starts in upper case
    screen_.open_keyboard(profiles().get_profile_name(editing_index_));
    log_internal_heap("profiles keyboard opened");
}

void ProfilesUIController::close_keyboard() {
    if (!screen_.is_keyboard_open()) {
        return;
    }
    screen_.close_keyboard();
    log_internal_heap("profiles keyboard closed");
}

// The landscape keys have no OK key (OK sits in the keyboard's top bar).
void ProfilesUIController::handle_key() {
    using name_keyboard::KeyAction;
    const KeyAction action = name_keyboard::handle_key(screen_.keyboard(), screen_.name_textarea());
    if (action == KeyAction::NONE) {
        return;
    }
    screen_.set_name_error(false);
    if (action == KeyAction::SHIFT) {
        upper_case_ = !upper_case_;
        screen_.set_keyboard_upper_case(upper_case_);
    }
}

// An empty name keeps the keyboard open with a red border.
void ProfilesUIController::save_name() {
    ProfileController& profiles = this->profiles();
    char old_name[USER_PROFILE_NAME_MAX_LENGTH];
    std::snprintf(old_name, sizeof(old_name), "%s", profiles.get_profile_name(editing_index_));
    if (!profiles.rename_profile(editing_index_, screen_.name_text())) {
        screen_.set_name_error(true);
        return;
    }
    if (std::strcmp(old_name, profiles.get_profile_name(editing_index_)) == 0) {
        run_after_event(DeferredAction::CLOSE_KEYBOARD);
        return;
    }
    list_changed_ = true;
    run_after_event(DeferredAction::FINISH_RENAME);
}

// The dialog replaces the page (UIState::CONFIRM) and returns to PROFILES:
// after Cancel on the profile that was being edited, after deleting on the
// dashboard's active profile.
void ProfilesUIController::request_delete() {
    ProfileController& profiles = this->profiles();
    if (!profiles.can_delete_profile()) {
        return;
    }

    char message[64];
    std::snprintf(message, sizeof(message), "Delete profile \"%s\"?", profiles.get_profile_name(editing_index_));
    const int index = editing_index_;
    returning_from_delete_ = true;
    ui_manager_->show_confirmation(
        "Delete Profile",
        message,
        "DELETE",
        lv_color_hex(THEME_COLOR_ERROR),
        [this, index]() {
            ProfileController& profiles = this->profiles();
            if (profiles.delete_profile(index)) {
                list_changed_ = true;
                editing_index_ = profiles.get_current_profile();
            }
        });
}

// ---- Deferred actions ---------------------------------------------------------

void ProfilesUIController::run_after_event(DeferredAction action) {
    if (deferred_action_ != DeferredAction::NONE) {
        return;
    }
    deferred_action_ = action;
    if (lv_async_call(run_deferred_action, this) != LV_RESULT_OK) {
        deferred_action_ = DeferredAction::NONE;
    }
}

void ProfilesUIController::run_deferred_action(void* user_data) {
    auto* controller = static_cast<ProfilesUIController*>(user_data);
    const DeferredAction action = controller->deferred_action_;
    controller->deferred_action_ = DeferredAction::NONE;
    if (!controller->screen_.is_created()) {
        return;  // something else left the page meanwhile
    }

    UIManager* ui = controller->ui_manager_;
    switch (action) {
        case DeferredAction::BACK:
            ui->switch_to_state(ui->profiles_opened_from_dashboard() ? UIState::READY : ui->settings_home_state());
            break;
        case DeferredAction::CONFIRM_DELETE:
            controller->request_delete();
            break;
        case DeferredAction::CLOSE_KEYBOARD:
            controller->close_keyboard();
            break;
        case DeferredAction::FINISH_RENAME:
            controller->close_keyboard();
            controller->show_profiles();  // the new name in the list and the editor
            break;
        case DeferredAction::NONE:
            break;
    }
}

#endif  // HW_DISPLAY_NATIVE_LAYOUT
