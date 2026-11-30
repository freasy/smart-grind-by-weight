#include "ready_controller.h"

#include <Preferences.h>
#include <lvgl.h>
#include "../../config/constants.h"
#include "../../controllers/grind_mode_traits.h"
#include "../event_bridge_lvgl.h"
#include "../ui_manager.h"

ReadyUIController::ReadyUIController(UIManager* manager)
    : ui_manager_(manager) {}

void ReadyUIController::update() {}

void ReadyUIController::rebuild_profiles() {
    if (!ui_manager_ || !ui_manager_->profile_controller) {
        return;
    }

    const ProfileController& profiles = *ui_manager_->profile_controller;
    const char* names[USER_PROFILE_MAX_COUNT];
    const int count = profiles.get_home_profile_count();
    for (int i = 0; i < count; ++i) {
        names[i] = profiles.get_profile_name(i);
    }
    ui_manager_->ready_screen.rebuild_profiles(names, count);
    ui_manager_->ready_screen.set_active_tab(ui_manager_->current_tab <= count ? ui_manager_->current_tab : count);
    refresh_profiles();
}

void ReadyUIController::refresh_profiles() {
    if (!ui_manager_ || !ui_manager_->profile_controller) {
        return;
    }

    const ProfileController& profiles = *ui_manager_->profile_controller;
    float values[USER_PROFILE_MAX_COUNT];
    const int count = profiles.get_home_profile_count();
    for (int i = 0; i < count; ++i) {
        values[i] = get_profile_target(profiles, ui_manager_->current_mode, i);
    }
    ui_manager_->ready_screen.update_profile_values(values, count, ui_manager_->current_mode);
}

void ReadyUIController::handle_tab_change(int tab) {
    // Only a swipe on the visible ready screen selects a profile; ignore tab
    // events caused by rebuilding the tabs while another screen is shown.
    if (!ui_manager_ || !ui_manager_->state_machine || !ui_manager_->state_machine->is_state(UIState::READY)) {
        return;
    }

    ui_manager_->current_tab = tab;
    ui_manager_->ready_screen.update_page_indicator(tab);
    if (ui_manager_->profile_controller && !ui_manager_->is_menu_tab_active()) {
        ui_manager_->profile_controller->set_current_profile(tab);
        refresh_profiles();
    }

    if (ui_manager_->grinding_controller_) {
        ui_manager_->grinding_controller_->update_grind_button_icon();
    }
}

#if HW_DISPLAY_SLOW_FULL_REDRAW
void ReadyUIController::step_tab(int direction) {
    if (!ui_manager_) {
        return;
    }
    const int target = ui_manager_->current_tab + direction;
    if (target < 0 || target > ui_manager_->menu_tab_index()) {
        return;
    }
    ui_manager_->ready_screen.set_active_tab(target);
    handle_tab_change(target);
}
#endif

void ReadyUIController::handle_profile_long_press() {
    if (!ui_manager_ || !ui_manager_->state_machine) {
        return;
    }

    if (!ui_manager_->state_machine->is_state(UIState::READY) || ui_manager_->is_menu_tab_active()) {
        return;
    }

    ui_manager_->begin_profile_edit(ui_manager_->profile_controller->get_current_profile(),
                                    ui_manager_->current_mode, UIState::READY);
}

void ReadyUIController::toggle_mode() {
    if (!ui_manager_ || ui_manager_->is_menu_tab_active()) {
        return;
    }
    if (ui_manager_->profile_controller && ui_manager_->profile_controller->is_time_only()) {
        return;  // no load cell: time mode only
    }

    Preferences prefs;
    prefs.begin("swipe", true); // read-only
    bool swipe_enabled = prefs.getBool("enabled", false);
    prefs.end();

    if (!swipe_enabled) {
        return;
    }

    ui_manager_->current_mode = (ui_manager_->current_mode == GrindMode::WEIGHT)
                                    ? GrindMode::TIME
                                    : GrindMode::WEIGHT;

    if (ui_manager_->profile_controller) {
        ui_manager_->profile_controller->set_grind_mode(ui_manager_->current_mode);
    }

    refresh_profiles();
    ui_manager_->edit_target = get_current_profile_target(*ui_manager_->profile_controller, ui_manager_->current_mode);
    if (ui_manager_->state_machine && ui_manager_->state_machine->is_state(UIState::EDIT)) {
        if (ui_manager_->edit_controller_) {
            ui_manager_->edit_controller_->update_display();
        }
    }

    ui_manager_->grinding_screen.set_mode(ui_manager_->current_mode);
    if (ui_manager_->state_machine &&
        (ui_manager_->state_machine->is_state(UIState::GRINDING) ||
         ui_manager_->state_machine->is_state(UIState::GRIND_COMPLETE))) {
        if (ui_manager_->grinding_controller_) {
            ui_manager_->grinding_controller_->update_grinding_targets();
        }
    }

    if (ui_manager_->grinding_controller_) {
        ui_manager_->grinding_controller_->update_grind_button_icon();
    }
}

void ReadyUIController::register_events() {
    if (!ui_manager_) {
        return;
    }

    lv_obj_t* ready_screen_obj = ui_manager_->ready_screen.get_screen();
    lv_obj_t* tabview = ui_manager_->ready_screen.get_tabview();

    if (tabview) {
        lv_obj_add_event_cb(tabview, EventBridgeLVGL::dispatch_event, LV_EVENT_VALUE_CHANGED,
                            reinterpret_cast<void*>(static_cast<intptr_t>(EventBridgeLVGL::EventType::TAB_CHANGE)));
    }

    auto gesture_handler = [](lv_event_t* e) {
        if (lv_event_get_code(e) != LV_EVENT_GESTURE) {
            return;
        }
        lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_get_act());
#if HW_DISPLAY_SLOW_FULL_REDRAW
        if (dir == LV_DIR_LEFT || dir == LV_DIR_RIGHT) {
            // Tabs do not follow the finger on the big display (a full-screen
            // redraw per scroll step is too slow); a swipe moves one page.
            // LVGL delivers a gesture to one object only (the first ancestor
            // without GESTURE_BUBBLE: the active screen), so this runs once.
            // The landscape dashboard picks profiles from its list instead.
            UIManager* ui = static_cast<UIManager*>(lv_event_get_user_data(e));
            if (ui && !ui->is_dashboard_active() && ui->state_machine->is_state(UIState::READY) &&
                ui->ready_controller_) {
                ui->ready_controller_->step_tab(dir == LV_DIR_LEFT ? 1 : -1);
            }
            return;
        }
#endif
        if (dir != LV_DIR_TOP && dir != LV_DIR_BOTTOM) {
            return;
        }
        UIManager* ui = static_cast<UIManager*>(lv_event_get_user_data(e));
        if (ui && ui->state_machine->is_state(UIState::READY) && ui->ready_controller_) {
            ui->ready_controller_->toggle_mode();
        }
    };

    if (tabview) {
        lv_obj_add_event_cb(tabview, gesture_handler, LV_EVENT_GESTURE, ui_manager_);
    }
    if (ready_screen_obj) {
        lv_obj_add_event_cb(ready_screen_obj, gesture_handler, LV_EVENT_GESTURE, ui_manager_);
    }
    lv_obj_add_event_cb(lv_scr_act(), gesture_handler, LV_EVENT_GESTURE, ui_manager_);

    EventBridgeLVGL::register_handler(EventBridgeLVGL::EventType::TAB_CHANGE,
                                      [this](lv_event_t* event) {
                                          lv_obj_t* tabview_obj = static_cast<lv_obj_t*>(lv_event_get_target(event));
                                          uint32_t tab_id = lv_tabview_get_tab_act(tabview_obj);
                                          handle_tab_change(static_cast<int>(tab_id));
                                      });

    EventBridgeLVGL::register_handler(EventBridgeLVGL::EventType::PROFILE_LONG_PRESS,
                                      [this](lv_event_t*) { handle_profile_long_press(); });

    ui_manager_->ready_screen.set_profile_long_press_handler(EventBridgeLVGL::profile_long_press_handler);

}
