#pragma once
#include <lvgl.h>
#include "../../config/constants.h"

// Values shown for one profile in the editor pages.
struct ProfileEditorItem {
    const char* name;
    float weight;
    float time_seconds;
    bool selected;        // the profile currently active on the ready screen
    bool on_home_screen;  // has a ready-screen tab (false past the board limit)
};

// Menu → Settings → Profiles: three lv_menu sub-pages (profile list, one
// profile, name keyboard). Pure view: the ProfileEditorController fills the
// pages and attaches the event callbacks.
//
// Memory: on the Waveshare board LVGL objects live in internal RAM, so only the
// empty list page exists permanently. The list rows exist while the list is
// shown, the profile page while it (or the name page above it) is open, and the
// name page (text field + keyboard) only while it is open.
class ProfileEditorPages {
public:
    // Label of the space bar; the controller inserts ' ' for it.
    static constexpr const char* kSpaceKeyLabel = "space";

    void create(lv_obj_t* menu);
    // Time-only mode (no load cell): rows show the time target only and the
    // Weight row is greyed. Set before the pages are populated.
    void set_time_only(bool enabled) { time_only_ = enabled; }

    lv_obj_t* get_list_page() const { return list_page_; }
    lv_obj_t* get_detail_page() const { return detail_page_; }
    lv_obj_t* get_name_page() const { return name_page_; }

    // Profile list page. Rows are recreated on every call; each row carries its
    // profile index as LVGL user data. clear_list() frees them again. Without
    // `can_add`, `limit_note` replaces the add button.
    void populate_list(const ProfileEditorItem items[], int count, bool can_add, const char* limit_note);
    void clear_list();
    bool has_list_rows() const { return list_populated_; }
    lv_obj_t* get_list_row(int index) const;
    lv_obj_t* get_add_button() const { return add_button_; }

    // Single profile page, created on demand.
    lv_obj_t* create_detail_page();
    void destroy_detail_page();
    bool has_detail_page() const { return detail_page_ != nullptr; }
    void populate_detail(const ProfileEditorItem& item, bool can_delete);
    lv_obj_t* get_name_row() const { return name_row_; }
    lv_obj_t* get_weight_row() const { return weight_row_; }
    lv_obj_t* get_time_row() const { return time_row_; }
    lv_obj_t* get_delete_button() const { return delete_button_; }

    // Name page (text field + smartphone-style keyboard), created on demand.
    lv_obj_t* create_name_page();
    void destroy_name_page();
    bool has_name_page() const { return name_page_ != nullptr; }
    void prepare_name_editor(const char* name);
    void set_keyboard_upper_case(bool upper_case);
    void set_name_error(bool error);
    const char* get_name_text() const;
    lv_obj_t* get_keyboard() const { return keyboard_; }
    lv_obj_t* get_name_textarea() const { return name_textarea_; }

private:
    lv_obj_t* menu_ = nullptr;
    bool time_only_ = false;
    lv_obj_t* list_page_ = nullptr;
    lv_obj_t* list_rows_[USER_PROFILE_MAX_COUNT] = {};
    bool list_populated_ = false;
    lv_obj_t* add_button_ = nullptr;

    lv_obj_t* detail_page_ = nullptr;
    lv_obj_t* name_row_ = nullptr;
    lv_obj_t* name_value_label_ = nullptr;
    lv_obj_t* weight_row_ = nullptr;
    lv_obj_t* weight_value_label_ = nullptr;
    lv_obj_t* time_row_ = nullptr;
    lv_obj_t* time_value_label_ = nullptr;
    lv_obj_t* delete_button_ = nullptr;
    lv_obj_t* last_profile_hint_ = nullptr;

    lv_obj_t* name_page_ = nullptr;
    lv_obj_t* name_textarea_ = nullptr;
    lv_obj_t* keyboard_ = nullptr;

    void create_list_page(lv_obj_t* menu);
};
