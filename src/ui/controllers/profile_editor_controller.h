#pragma once
#include <lvgl.h>
#include "../../controllers/grind_mode.h"

class UIManager;
class ProfileEditorPages;

// Menu → Settings → Profiles: list, add, rename (keyboard), edit weight/time
// (via the shared EDIT screen) and delete profiles.
class ProfileEditorController {
public:
    explicit ProfileEditorController(UIManager* manager);

    void register_events();
    // Re-reads the profile list into whichever profile page is visible.
    // Called when the MENU state is shown again (after EDIT or CONFIRM).
    void refresh_visible_page();

private:
    UIManager* ui_manager_;
    int selected_index_ = 0;
    bool upper_case_ = true;
    bool list_cleanup_pending_ = false;
    bool name_cleanup_pending_ = false;
    bool detail_cleanup_pending_ = false;

    ProfileEditorPages* pages() const;
    lv_obj_t* menu() const;

    void populate_list();
    void populate_detail();
    // Creates the profile page (and its event callbacks) when it is first needed.
    void ensure_detail_page();
    void open_profile(int index);
    void open_name_editor();
    void edit_target(GrindMode mode);
    void request_delete();
    void add_profile();
    void handle_key();
    void save_name();
    void go_back();
    void on_profiles_changed();
    // Frees pages the user has left. Deferred to the next LVGL cycle because
    // the event that left the page may still be running on one of its objects.
    void schedule_cleanup();
    // Queues `callback` for the next LVGL cycle unless it is already queued.
    void schedule_once(bool& pending, lv_async_cb_t callback);
    // True while `current` is the profile page or the name page above it.
    bool is_detail_page_needed(lv_obj_t* current) const;
    static void list_cleanup_cb(void* user_data);
    static void name_cleanup_cb(void* user_data);
    static void detail_cleanup_cb(void* user_data);

    static void menu_page_changed_cb(lv_event_t* e);
    static void list_row_clicked_cb(lv_event_t* e);
    static void add_clicked_cb(lv_event_t* e);
    static void name_row_clicked_cb(lv_event_t* e);
    static void weight_row_clicked_cb(lv_event_t* e);
    static void time_row_clicked_cb(lv_event_t* e);
    static void delete_clicked_cb(lv_event_t* e);
    static void keyboard_cb(lv_event_t* e);
};
