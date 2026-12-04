#include "profile_editor_controller.h"

#include <stdio.h>
#include <string.h>
#include "../../config/constants.h"
#include "../screens/name_keyboard_maps.h"
#include "../screens/profile_editor_pages.h"
#include "../../system/heap_log.h"
#include "../ui_manager.h"

namespace {

ProfileEditorController* controller_from(lv_event_t* e) {
    return static_cast<ProfileEditorController*>(lv_event_get_user_data(e));
}

ProfileEditorItem make_item(const ProfileController& profiles, int index) {
    ProfileEditorItem item;
    item.name = profiles.get_profile_name(index);
    item.weight = profiles.get_profile_weight(index);
    item.time_seconds = profiles.get_profile_time(index);
    item.selected = (index == profiles.get_current_profile());
    item.on_home_screen = (index < profiles.get_home_profile_count());
    return item;
}

// Shown instead of the add button once the board's profile limit is reached.
void format_limit_note(const ProfileController& profiles, char* buffer, size_t size) {
    const int hidden = profiles.get_hidden_profile_count();
    if (hidden > 0) {
        snprintf(buffer, size, "Only %d profiles fit on the main screen. Delete %d to show all and to add new ones.",
                 HW_MAX_PROFILES, hidden);
    } else {
        snprintf(buffer, size, "Maximum of %d profiles reached.", HW_MAX_PROFILES);
    }
}

}  // namespace

ProfileEditorController::ProfileEditorController(UIManager* manager)
    : ui_manager_(manager) {}

ProfileEditorPages* ProfileEditorController::pages() const {
    return ui_manager_ ? &ui_manager_->menu_screen.get_profile_pages() : nullptr;
}

lv_obj_t* ProfileEditorController::menu() const {
    return ui_manager_ ? ui_manager_->menu_screen.get_tabview() : nullptr;
}

void ProfileEditorController::register_events() {
    ProfileEditorPages* editor = pages();
    if (!editor || !menu()) {
        return;
    }

    lv_obj_add_event_cb(menu(), menu_page_changed_cb, LV_EVENT_VALUE_CHANGED, this);
}

void ProfileEditorController::refresh_visible_page() {
    if (!menu() || !pages()) {
        return;
    }
    lv_obj_t* current = lv_menu_get_cur_main_page(menu());
    if (current == pages()->get_list_page()) {
        populate_list();
    } else if (pages()->has_detail_page() && current == pages()->get_detail_page()) {
        populate_detail();
    }
    schedule_cleanup();
}

bool ProfileEditorController::is_detail_page_needed(lv_obj_t* current) const {
    // The profile page is also the back target of the name page above it.
    return current == pages()->get_detail_page() ||
           (pages()->has_name_page() && current == pages()->get_name_page());
}

void ProfileEditorController::schedule_cleanup() {
    lv_obj_t* current = lv_menu_get_cur_main_page(menu());
    if (current != pages()->get_list_page() && pages()->has_list_rows()) {
        schedule_once(list_cleanup_pending_, list_cleanup_cb);
    }
    if (current != pages()->get_name_page() && pages()->has_name_page()) {
        schedule_once(name_cleanup_pending_, name_cleanup_cb);
    }
    if (pages()->has_detail_page() && !is_detail_page_needed(current)) {
        schedule_once(detail_cleanup_pending_, detail_cleanup_cb);
    }
}

void ProfileEditorController::schedule_once(bool& pending, lv_async_cb_t callback) {
    if (pending) {
        return;
    }
    pending = (lv_async_call(callback, this) == LV_RESULT_OK);
}

void ProfileEditorController::list_cleanup_cb(void* user_data) {
    auto* controller = static_cast<ProfileEditorController*>(user_data);
    controller->list_cleanup_pending_ = false;
    ProfileEditorPages* editor = controller->pages();
    if (lv_menu_get_cur_main_page(controller->menu()) == editor->get_list_page()) {
        return;  // shown again in the meantime
    }
    editor->clear_list();
    log_internal_heap("profile list closed");
}

void ProfileEditorController::name_cleanup_cb(void* user_data) {
    auto* controller = static_cast<ProfileEditorController*>(user_data);
    controller->name_cleanup_pending_ = false;
    ProfileEditorPages* editor = controller->pages();
    if (!editor->has_name_page() || lv_menu_get_cur_main_page(controller->menu()) == editor->get_name_page()) {
        return;
    }
    editor->destroy_name_page();
    log_internal_heap("name keyboard closed");
}

void ProfileEditorController::detail_cleanup_cb(void* user_data) {
    auto* controller = static_cast<ProfileEditorController*>(user_data);
    controller->detail_cleanup_pending_ = false;
    ProfileEditorPages* editor = controller->pages();
    if (!editor->has_detail_page() || controller->is_detail_page_needed(lv_menu_get_cur_main_page(controller->menu()))) {
        return;  // already gone, or shown again in the meantime
    }
    editor->destroy_detail_page();
    log_internal_heap("profile page closed");
}

void ProfileEditorController::populate_list() {
    const ProfileController* profiles = ui_manager_->profile_controller;
    if (!profiles) {
        return;
    }

    ProfileEditorItem items[USER_PROFILE_MAX_COUNT];
    const int count = profiles->get_profile_count();
    for (int i = 0; i < count; ++i) {
        items[i] = make_item(*profiles, i);
    }
    char limit_note[96];
    format_limit_note(*profiles, limit_note, sizeof(limit_note));
    pages()->populate_list(items, count, profiles->can_add_profile(), limit_note);

    for (int i = 0; i < count; ++i) {
        lv_obj_t* row = pages()->get_list_row(i);
        if (row) {
            lv_obj_add_event_cb(row, list_row_clicked_cb, LV_EVENT_CLICKED, this);
        }
    }
    if (lv_obj_t* add_button = pages()->get_add_button()) {
        lv_obj_add_event_cb(add_button, add_clicked_cb, LV_EVENT_CLICKED, this);
    }
    log_internal_heap("profile list opened");
}

void ProfileEditorController::populate_detail() {
    const ProfileController* profiles = ui_manager_->profile_controller;
    if (!profiles || !pages()->has_detail_page()) {
        return;
    }
    if (selected_index_ >= profiles->get_profile_count()) {
        selected_index_ = profiles->get_profile_count() - 1;
    }
    pages()->populate_detail(make_item(*profiles, selected_index_), profiles->can_delete_profile());
}

void ProfileEditorController::ensure_detail_page() {
    ProfileEditorPages* editor = pages();
    if (editor->has_detail_page()) {
        return;
    }
    editor->create_detail_page();
    lv_obj_add_event_cb(editor->get_name_row(), name_row_clicked_cb, LV_EVENT_CLICKED, this);
    lv_obj_add_event_cb(editor->get_weight_row(), weight_row_clicked_cb, LV_EVENT_CLICKED, this);
    lv_obj_add_event_cb(editor->get_time_row(), time_row_clicked_cb, LV_EVENT_CLICKED, this);
    lv_obj_add_event_cb(editor->get_delete_button(), delete_clicked_cb, LV_EVENT_CLICKED, this);
}

void ProfileEditorController::open_profile(int index) {
    selected_index_ = index;
    ensure_detail_page();
    populate_detail();  // sets the page title before the menu shows it
    lv_menu_set_page(menu(), pages()->get_detail_page());
}

void ProfileEditorController::open_name_editor() {
    if (!pages()->has_name_page()) {
        pages()->create_name_page();
        lv_obj_add_event_cb(pages()->get_keyboard(), keyboard_cb, LV_EVENT_VALUE_CHANGED, this);
    }
    upper_case_ = true;
    pages()->set_keyboard_upper_case(upper_case_);
    pages()->prepare_name_editor(ui_manager_->profile_controller->get_profile_name(selected_index_));
    lv_menu_set_page(menu(), pages()->get_name_page());
    log_internal_heap("name keyboard opened");
}

void ProfileEditorController::edit_target(GrindMode mode) {
    // Back on the profile page afterwards (the menu keeps it while EDIT shows).
    ui_manager_->begin_profile_edit(selected_index_, mode, UIState::MENU);
}

void ProfileEditorController::request_delete() {
    ProfileController* profiles = ui_manager_->profile_controller;
    if (!profiles || !profiles->can_delete_profile()) {
        return;
    }

    char message[64];
    snprintf(message, sizeof(message), "Delete profile \"%s\"?", profiles->get_profile_name(selected_index_));
    const int index = selected_index_;
    ui_manager_->show_confirmation(
        "Delete Profile",
        message,
        "DELETE",
        lv_color_hex(THEME_COLOR_ERROR),
        [this, index]() {
            if (ui_manager_->profile_controller->delete_profile(index)) {
                on_profiles_changed();
                go_back();  // the profile page no longer exists: return to the list
            }
        });
}

void ProfileEditorController::add_profile() {
    const int index = ui_manager_->profile_controller->add_profile();
    if (index < 0) {
        return;
    }
    on_profiles_changed();
    open_profile(index);
    open_name_editor();  // a new profile is named right away
}

void ProfileEditorController::handle_key() {
    lv_obj_t* keyboard = pages()->get_keyboard();
    lv_obj_t* textarea = pages()->get_name_textarea();
    const uint32_t button = lv_buttonmatrix_get_selected_button(keyboard);
    if (button == LV_BUTTONMATRIX_BUTTON_NONE) {
        return;
    }
    const char* key = lv_buttonmatrix_get_button_text(keyboard, button);
    if (!key) {
        return;
    }

    if (strcmp(key, LV_SYMBOL_OK) == 0) {
        save_name();
        return;
    }

    pages()->set_name_error(false);
    if (strcmp(key, LV_SYMBOL_UP) == 0) {
        upper_case_ = !upper_case_;
        pages()->set_keyboard_upper_case(upper_case_);
    } else if (strcmp(key, LV_SYMBOL_BACKSPACE) == 0) {
        lv_textarea_delete_char(textarea);
    } else if (strcmp(key, name_keyboard::kSpaceKeyLabel) == 0) {
        lv_textarea_add_char(textarea, ' ');
    } else {
        lv_textarea_add_text(textarea, key);
    }
}

void ProfileEditorController::save_name() {
    if (!ui_manager_->profile_controller->rename_profile(selected_index_, pages()->get_name_text())) {
        pages()->set_name_error(true);  // empty name: stay on the keyboard
        return;
    }
    on_profiles_changed();
    populate_detail();  // new title must be set before the menu header reads it
    go_back();
}

void ProfileEditorController::go_back() {
    // Same path as the header back button, so the menu history stays consistent.
    lv_obj_t* back_button = lv_menu_get_main_header_back_button(menu());
    if (back_button) {
        lv_obj_send_event(back_button, LV_EVENT_CLICKED, nullptr);
    }
}

void ProfileEditorController::on_profiles_changed() {
    // The ready screen tabs mirror the list; while the menu is open the MENU
    // tab (which moves with the profile count) is the active one.
    ui_manager_->set_current_tab(ui_manager_->menu_tab_index());
    if (ui_manager_->ready_controller_) {
        ui_manager_->ready_controller_->rebuild_profiles();
    }
}

void ProfileEditorController::menu_page_changed_cb(lv_event_t* e) {
    if (auto* controller = controller_from(e)) {
        controller->refresh_visible_page();
    }
}

void ProfileEditorController::list_row_clicked_cb(lv_event_t* e) {
    auto* controller = controller_from(e);
    lv_obj_t* row = static_cast<lv_obj_t*>(lv_event_get_current_target(e));
    if (controller && row) {
        controller->open_profile(static_cast<int>(reinterpret_cast<intptr_t>(lv_obj_get_user_data(row))));
    }
}

void ProfileEditorController::add_clicked_cb(lv_event_t* e) {
    if (auto* controller = controller_from(e)) {
        controller->add_profile();
    }
}

void ProfileEditorController::name_row_clicked_cb(lv_event_t* e) {
    if (auto* controller = controller_from(e)) {
        controller->open_name_editor();
    }
}

void ProfileEditorController::weight_row_clicked_cb(lv_event_t* e) {
    if (auto* controller = controller_from(e)) {
        controller->edit_target(GrindMode::WEIGHT);
    }
}

void ProfileEditorController::time_row_clicked_cb(lv_event_t* e) {
    if (auto* controller = controller_from(e)) {
        controller->edit_target(GrindMode::TIME);
    }
}

void ProfileEditorController::delete_clicked_cb(lv_event_t* e) {
    if (auto* controller = controller_from(e)) {
        controller->request_delete();
    }
}

void ProfileEditorController::keyboard_cb(lv_event_t* e) {
    if (auto* controller = controller_from(e)) {
        controller->handle_key();
    }
}
