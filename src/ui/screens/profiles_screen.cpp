#include "profiles_screen.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include <cstdio>
#include "../../controllers/grind_mode_traits.h"
#include "../ui_helpers.h"
#include "landscape_page.h"
#include "name_keyboard_maps.h"
#include "profiles_screen_styles.h"

namespace page = landscape_page;
namespace style = profiles_style;
using landscape_page::create_container;
using landscape_page::create_label;
using landscape_page::create_page_button;
using landscape_page::set_label_text_if_changed;

namespace {
// States that switch a constant style on (no style list change, no redraw when unchanged).
constexpr lv_state_t kEditingState = LV_STATE_CHECKED;   // the row being edited
constexpr lv_state_t kNameErrorState = LV_STATE_USER_1;  // empty name: red border
constexpr lv_state_t kNotSetState = LV_STATE_USER_1;     // no grinder setting: grey text

// Part | state as a plain selector (or-ing the two enum types is deprecated in C++20).
constexpr lv_style_selector_t kKeyPressed = static_cast<lv_style_selector_t>(LV_PART_ITEMS) | LV_STATE_PRESSED;
constexpr lv_style_selector_t kKeyChecked = static_cast<lv_style_selector_t>(LV_PART_ITEMS) | LV_STATE_CHECKED;

constexpr name_keyboard::LastRow kKeyboardLastRow = name_keyboard::LastRow::SPACE_ONLY;  // OK sits in the top bar

constexpr size_t kValueTextSize = 12;  // "1000.0g", "60.0s"
constexpr size_t kRowTargetsTextSize = 2 * kValueTextSize + sizeof(" " LV_SYMBOL_BULLET " ");

// One line ending with "..." when too long (names), in the width its flex row gives it.
void make_single_line(lv_obj_t* label) {
    lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
    lv_label_set_max_lines(label, 1);
}

// "18.0g • 10.0s" (the EDIT screen's value format); the time only without a load cell.
void format_row_targets(char* buffer, size_t size, float weight, float time_seconds, bool time_only) {
    char time_text[kValueTextSize];
    format_ready_value(time_text, sizeof(time_text), GrindMode::TIME, time_seconds);
    if (time_only) {
        std::snprintf(buffer, size, "%s", time_text);
        return;
    }
    char weight_text[kValueTextSize];
    format_ready_value(weight_text, sizeof(weight_text), GrindMode::WEIGHT, weight);
    std::snprintf(buffer, size, "%s " LV_SYMBOL_BULLET " %s", weight_text, time_text);
}

void set_value_label(lv_obj_t* label, GrindMode mode, float value) {
    char text[kValueTextSize];
    format_ready_value(text, sizeof(text), mode, value);
    set_label_text_if_changed(label, text);
}
}  // namespace

void ProfilesScreen::create(lv_event_cb_t on_event, void* user_data, bool time_only) {
    destroy();  // a second create() replaces the page
    on_event_ = on_event;
    time_only_ = time_only;

    // The page's one event registration, the keyboard included (a child of the root).
    lv_obj_t* root = page::create_root(on_root_event, this, user_data);
    widgets_.root = root;

    create_top_bar(root);
    lv_obj_t* body = create_container(root, style::kBody);
    widgets_.list = create_container(body, style::kList);
    create_editor(body);
}

void ProfilesScreen::destroy() {
    if (widgets_.root) {
        lv_obj_delete(widgets_.root);  // also deletes the rows and the keyboard
    }
    widgets_ = Widgets{};
    keyboard_ = Keyboard{};
    row_count_ = 0;
    editing_index_ = -1;
}

void ProfilesScreen::set_back_to_home(bool home) {
    if (is_created()) {
        page::set_back_to_home(widgets_.back_button, home);
    }
}

void ProfilesScreen::create_top_bar(lv_obj_t* parent) {
    lv_obj_t* bar = create_container(parent, page::kTopBar);
    widgets_.back_button = create_page_button(bar, LV_SYMBOL_LEFT " Settings", page::kBackButton);
    create_label(bar, "Profiles", &page::kTitle);
    create_container(bar, page::kSpacer);  // pushes the limit note and "+ Add" to the right

    widgets_.limit_note = create_label(bar, "", &style::kLimitNote);
    lv_obj_set_hidden(widgets_.limit_note, true);
    widgets_.add_button = create_page_button(bar, LV_SYMBOL_PLUS " Add", style::kPrimaryButton);
    lv_obj_add_style(widgets_.add_button, &page::kUnavailable, LV_STATE_DISABLED);
}

void ProfilesScreen::create_editor(lv_obj_t* parent) {
    lv_obj_t* editor = create_container(parent, style::kEditor);

    lv_obj_t* name_row = create_container(editor, style::kNameRow);
    widgets_.editor_name = create_label(name_row, "", &style::kEditorName);
    make_single_line(widgets_.editor_name);
    widgets_.rename_button = create_page_button(name_row, LV_SYMBOL_EDIT " Rename", style::kRenameButton);

    lv_obj_t* weight_block = create_value_stepper(editor, "WEIGHT", &widgets_.weight_minus, &widgets_.weight_value,
                                                  &widgets_.weight_plus);
    if (time_only_) {
        style_as_unavailable_shared(weight_block);  // greyed, - and + no longer react
        create_label(editor, "Weight needs a load cell.", &page::kHint);
    }
    create_value_stepper(editor, "TIME", &widgets_.time_minus, &widgets_.time_value, &widgets_.time_plus);
    create_value_stepper(editor, "GRINDER", &widgets_.grinder_minus, &widgets_.grinder_value, &widgets_.grinder_plus);
    lv_obj_add_style(widgets_.grinder_value, &style::kValueNotSet, kNotSetState);

    // Delete, or for the last profile the note why it is missing (show_editor).
    lv_obj_t* footer = create_container(editor, style::kFooter);
    create_label(footer, "Saved automatically.", &style::kNote);
    widgets_.last_profile_note = create_label(footer, "The last profile cannot be deleted.", &style::kNote);
    lv_obj_set_hidden(widgets_.last_profile_note, true);
    widgets_.delete_button = create_page_button(footer, LV_SYMBOL_TRASH " Delete", style::kDeleteButton);
}

// The shared stepper, lower, so that three of them fit the editor.
lv_obj_t* ProfilesScreen::create_value_stepper(lv_obj_t* parent, const char* caption, lv_obj_t** minus,
                                               lv_obj_t** value, lv_obj_t** plus) {
    lv_obj_t* stepper = page::create_stepper(parent, caption, minus, value, plus);
    lv_obj_add_style(stepper, &style::kLowStepper, 0);
    lv_obj_add_style(*minus, &style::kLowStepButton, 0);
    lv_obj_add_style(*value, &style::kLowStepperValue, 0);
    lv_obj_add_style(*value, &page::kTapValue, 0);
    lv_obj_add_style(*plus, &style::kLowStepButton, 0);
    return stepper;
}

void ProfilesScreen::show_list(const ProfileEditorItem items[], int count, int editing_index, bool can_add) {
    if (!is_created()) {
        return;
    }
    lv_obj_clean(widgets_.list);
    for (int i = 0; i < USER_PROFILE_MAX_COUNT; ++i) {
        widgets_.rows[i] = nullptr;
        widgets_.row_targets[i] = nullptr;
    }

    row_count_ = 0;
    if (items && count > 0) {
        row_count_ = count < USER_PROFILE_MAX_COUNT ? count : USER_PROFILE_MAX_COUNT;
    }
    editing_index_ = is_row(editing_index) ? editing_index : -1;
    for (int i = 0; i < row_count_; ++i) {
        create_row(i, items[i]);
    }
    set_add_available(can_add, count);
}

void ProfilesScreen::create_row(int index, const ProfileEditorItem& item) {
    // Labels take no touch: a tap anywhere on the row is the row's.
    lv_obj_t* row = create_container(widgets_.list, style::kRow);
    lv_obj_add_style(row, &style::kRowPressed, LV_STATE_PRESSED);
    lv_obj_add_style(row, &style::kRowEditing, kEditingState);
    lv_obj_set_state(row, kEditingState, index == editing_index_);

    // The dashboard's active profile: blue, with a dot after the name.
    lv_obj_t* name = create_label(row, "", &style::kRowName);
    make_single_line(name);
    if (item.selected) {
        lv_obj_add_style(name, &style::kRowNameActive, 0);
        char name_text[USER_PROFILE_NAME_MAX_LENGTH + sizeof(" " LV_SYMBOL_BULLET)];
        std::snprintf(name_text, sizeof(name_text), "%s " LV_SYMBOL_BULLET, item.name ? item.name : "");
        lv_label_set_text(name, name_text);
    } else {
        lv_label_set_text(name, item.name ? item.name : "");
    }

    lv_obj_t* targets = create_label(row, "");  // the row's look
    char targets_text[kRowTargetsTextSize];
    format_row_targets(targets_text, sizeof(targets_text), item.weight, item.time_seconds, time_only_);
    lv_label_set_text(targets, targets_text);

    widgets_.rows[index] = row;
    widgets_.row_targets[index] = targets;
}

void ProfilesScreen::set_add_available(bool available, int count) {
    lv_obj_set_state(widgets_.add_button, LV_STATE_DISABLED, !available);  // disabled: no input events
    if (!available) {
        char text[16];
        std::snprintf(text, sizeof(text), "%d of %d", count, HW_MAX_PROFILES);
        set_label_text_if_changed(widgets_.limit_note, text);
    }
    lv_obj_set_hidden(widgets_.limit_note, available);
}

void ProfilesScreen::set_editing_row(int index) {
    if (!is_created() || index == editing_index_) {
        return;
    }
    if (is_row(editing_index_)) {
        lv_obj_set_state(widgets_.rows[editing_index_], kEditingState, false);
    }
    editing_index_ = is_row(index) ? index : -1;
    if (is_row(editing_index_)) {
        lv_obj_set_state(widgets_.rows[editing_index_], kEditingState, true);
    }
}

void ProfilesScreen::show_editor(const ProfileEditorItem& item, bool can_delete) {
    if (!is_created()) {
        return;
    }
    set_label_text_if_changed(widgets_.editor_name, item.name ? item.name : "");
    show_values(item.weight, item.time_seconds);
    show_grinder_setting(item.grinder_setting);
    lv_obj_set_hidden(widgets_.delete_button, !can_delete);
    lv_obj_set_hidden(widgets_.last_profile_note, can_delete);
}

void ProfilesScreen::show_values(float weight, float time_seconds) {
    set_value_label(widgets_.weight_value, GrindMode::WEIGHT, weight);
    set_value_label(widgets_.time_value, GrindMode::TIME, time_seconds);
}

void ProfilesScreen::show_grinder_setting(uint8_t setting) {
    if (!is_created()) {
        return;
    }
    char text[kValueTextSize] = "not set";
    if (setting != 0) {
        std::snprintf(text, sizeof(text), "%u", setting);
    }
    lv_obj_set_state(widgets_.grinder_value, kNotSetState, setting == 0);
    set_label_text_if_changed(widgets_.grinder_value, text);
}

void ProfilesScreen::update_targets(int index, float weight, float time_seconds) {
    if (!is_created() || !is_row(index)) {
        return;
    }
    char text[kRowTargetsTextSize];
    format_row_targets(text, sizeof(text), weight, time_seconds, time_only_);
    set_label_text_if_changed(widgets_.row_targets[index], text);
    if (index == editing_index_) {
        show_values(weight, time_seconds);
    }
}

ProfilesControl ProfilesScreen::control_of(lv_obj_t* target, int* row_index) const {
    if (row_index) {
        *row_index = -1;
    }
    if (!is_created() || !target || lv_obj_has_state(target, LV_STATE_DISABLED)) {
        return ProfilesControl::NONE;  // greyed controls send no input, but be sure
    }

    for (int i = 0; i < row_count_; ++i) {
        if (target == widgets_.rows[i]) {
            if (row_index) {
                *row_index = i;
            }
            return ProfilesControl::ROW;
        }
    }

    const struct {
        const lv_obj_t* object;
        ProfilesControl control;
    } controls[] = {
        {widgets_.back_button, ProfilesControl::BACK},
        {widgets_.add_button, ProfilesControl::ADD},
        {widgets_.rename_button, ProfilesControl::RENAME},
        {widgets_.weight_minus, ProfilesControl::WEIGHT_MINUS},
        {widgets_.weight_plus, ProfilesControl::WEIGHT_PLUS},
        {widgets_.time_minus, ProfilesControl::TIME_MINUS},
        {widgets_.time_plus, ProfilesControl::TIME_PLUS},
        {widgets_.grinder_minus, ProfilesControl::GRINDER_MINUS},
        {widgets_.grinder_plus, ProfilesControl::GRINDER_PLUS},
        {page::stepper_value_area(widgets_.weight_value), ProfilesControl::WEIGHT_VALUE},
        {page::stepper_value_area(widgets_.time_value), ProfilesControl::TIME_VALUE},
        {page::stepper_value_area(widgets_.grinder_value), ProfilesControl::GRINDER_VALUE},
        {widgets_.delete_button, ProfilesControl::DELETE},
        {keyboard_.cancel_button, ProfilesControl::KEY_CANCEL},
        {keyboard_.ok_button, ProfilesControl::KEY_OK},
        {keyboard_.keys, ProfilesControl::KEYBOARD},
    };
    for (const auto& entry : controls) {
        if (entry.object && entry.object == target) {
            return entry.control;
        }
    }
    return ProfilesControl::NONE;
}

void ProfilesScreen::open_keyboard(const char* name) {
    if (!is_created()) {
        return;
    }
    if (!is_keyboard_open()) {
        create_keyboard();
        page::drop_double_tap();
    }
    reset_keyboard(name);
}

void ProfilesScreen::create_keyboard() {
    // A child of the page root, outside its layout and drawn over it: its
    // input bubbles to the root's callback and destroy() deletes it with the page.
    lv_obj_t* keyboard_page = create_container(widgets_.root, style::kKeyboardPage);
    lv_obj_set_floating(keyboard_page, true);
    keyboard_.root = keyboard_page;

    lv_obj_t* bar = create_container(keyboard_page, page::kTopBar);
    keyboard_.cancel_button = create_page_button(bar, LV_SYMBOL_LEFT " Cancel", page::kBackButton);
    create_label(bar, "Name", &page::kTitle);
    create_container(bar, page::kSpacer);  // pushes OK to the right, left of the status icons
    keyboard_.ok_button = create_page_button(bar, LV_SYMBOL_OK " OK", style::kPrimaryButton);

    lv_obj_t* body = create_container(keyboard_page, style::kKeyboardBody);

    // Takes no touch: it never gets focus (no blinking cursor, no cursor moves),
    // the keys type at the end.
    lv_obj_t* field = lv_textarea_create(body);
    lv_obj_add_style(field, &style::kNameField, 0);
    lv_obj_add_style(field, &style::kNameFieldError, kNameErrorState);
    lv_obj_add_style(field, &style::kNameCursor, LV_PART_CURSOR);
    lv_obj_set_clickable(field, false);
    lv_obj_set_scrollable(field, false);
    lv_textarea_set_max_length(field, USER_PROFILE_NAME_MAX_CHARS);
    lv_textarea_set_accepted_chars_static(field, name_keyboard::kAcceptedChars);
    keyboard_.name_field = field;

    lv_obj_t* keys = lv_buttonmatrix_create(body);
    lv_obj_add_style(keys, &page::kPlain, 0);
    lv_obj_add_style(keys, &style::kKeys, 0);
    lv_obj_add_style(keys, &style::kKey, LV_PART_ITEMS);
    lv_obj_add_style(keys, &style::kKeyActive, kKeyPressed);
    lv_obj_add_style(keys, &style::kKeyActive, kKeyChecked);  // shift on
    lv_obj_set_event_bubble(keys, true);
    keyboard_.keys = keys;
}

void ProfilesScreen::reset_keyboard(const char* name) {
    set_keyboard_upper_case(true);
    set_name_error(false);
    lv_textarea_set_text(keyboard_.name_field, name ? name : "");
    lv_textarea_set_cursor_pos(keyboard_.name_field, LV_TEXTAREA_CURSOR_LAST);
}

void ProfilesScreen::close_keyboard() {
    if (keyboard_.root) {
        lv_obj_delete(keyboard_.root);
        page::drop_double_tap();
    }
    keyboard_ = Keyboard{};
}

void ProfilesScreen::set_keyboard_upper_case(bool upper_case) {
    if (!keyboard_.keys) {
        return;
    }
    lv_buttonmatrix_set_map(keyboard_.keys, name_keyboard::map(upper_case, kKeyboardLastRow));
    lv_buttonmatrix_set_ctrl_map(keyboard_.keys, name_keyboard::ctrl_map(upper_case, kKeyboardLastRow));
}

void ProfilesScreen::set_name_error(bool error) {
    if (keyboard_.name_field) {
        lv_obj_set_state(keyboard_.name_field, kNameErrorState, error);
    }
}

const char* ProfilesScreen::name_text() const {
    return keyboard_.name_field ? lv_textarea_get_text(keyboard_.name_field) : "";
}

void ProfilesScreen::on_root_event(lv_event_t* e) {
    const ProfilesScreen* screen = page::page_of<ProfilesScreen>(e);
    page::forward_input(e, screen ? screen->on_event_ : nullptr);  // the event's user data is the controller's
}

#endif  // HW_DISPLAY_NATIVE_LAYOUT
