#include "settings_controller.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include <cstdio>
#include <utility>
#include "../../system/heap_log.h"
#include "../components/blocking_overlay.h"
#include "../ui_manager.h"
#include "menu_controller.h"
#include "settings_actions.h"

namespace {
constexpr float kPercentPerUnit = 100.0f;  // brightness sliders count percent

// The page's input reaches the handlers through one callback on its root, so
// the control is the event's target, not its current target.
bool is_checked(lv_event_t* e) {
    return lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED);
}

int32_t slider_value(lv_event_t* e) {
    return lv_slider_get_value(lv_event_get_target_obj(e));
}

// Sliders report LV_EVENT_VALUE_CHANGED while dragging and LV_EVENT_RELEASED at the end.
bool is_release(lv_event_t* e) {
    return lv_event_get_code(e) == LV_EVENT_RELEASED;
}
}  // namespace

SettingsUIController::SettingsUIController(UIManager* manager)
    : ui_manager_(manager) {}

void SettingsUIController::on_state_changed(UIState new_state) {
    if (new_state != UIState::SETTINGS) {
        close_page();
    } else if (screen_.is_created()) {
        show_values();  // e.g. the Motor Test ending, which runs on top of the page
    } else {
        open_page();
    }
}

void SettingsUIController::update() {
    if (screen_.is_created()) {
        show_bluetooth_status();
    }
}

void SettingsUIController::open_page() {
    const HardwareManager* hardware = ui_manager_->hardware_manager;
    const bool time_only = hardware && !hardware->has_load_cell();
    screen_.create(make_handlers(), time_only);
    show_values();
    log_internal_heap("settings page opened");
}

void SettingsUIController::close_page() {
    if (!screen_.is_created()) {
        return;
    }
    screen_.destroy();
    log_internal_heap("settings page closed");
}

// Read on every entry: the menu, a dialog or Bluetooth may have changed them.
void SettingsUIController::show_values() {
    screen_.show_values(actions().read());
    show_bluetooth_status();
}

void SettingsUIController::show_bluetooth_status() {
    if (BlockingOperationOverlay::getInstance().is_operation_active()) {
        return;  // Bluetooth is being switched on: the switch stays as tapped
    }
    const BluetoothStatus status = SettingsActions::bluetooth_status(ui_manager_->bluetooth_manager);
    char text[48] = "";
    if (status.enabled) {
        std::snprintf(text, sizeof(text), "%s\nAuto-off in %lu min", status.link, status.minutes_left);
    }
    screen_.set_ble_enabled(status.enabled);  // the 30-minute timer turns it off
    screen_.set_ble_status(text);             // redraws only when the text changes
}

SettingsActions& SettingsUIController::actions() {
    return ui_manager_->settings_actions();
}

SettingsScreenHandlers SettingsUIController::make_handlers() {
    SettingsScreenHandlers h;
    h.user_data = this;

    h.on_load_cell_changed = [](lv_event_t* e) { from(e)->request_load_cell(is_checked(e)); };
    h.on_grind_mode_changed = [](lv_event_t* e) {
        SettingsUIController* self = from(e);
        self->actions().set_grind_mode(self->screen_.selected_grind_mode());
    };
    h.on_swipe_changed = [](lv_event_t* e) { from(e)->actions().set_swipe(is_checked(e)); };
    h.on_auto_start_changed = [](lv_event_t* e) { from(e)->actions().set_auto_start(is_checked(e)); };
    h.on_auto_return_changed = [](lv_event_t* e) { from(e)->actions().set_auto_return(is_checked(e)); };

    h.on_purge_mode_changed = [](lv_event_t* e) {
        SettingsUIController* self = from(e);
        const int mode = self->screen_.selected_purge_mode();
        if (mode >= 0) {
            self->actions().set_purge_mode(mode);
        }
    };
    h.on_purge_amount_changed = [](lv_event_t* e) { from(e)->change_purge_amount(slider_value(e), is_release(e)); };
    h.on_freshness_changed = [](lv_event_t* e) { from(e)->change_freshness(slider_value(e), is_release(e)); };

    h.on_brightness_changed = [](lv_event_t* e) { from(e)->change_brightness(slider_value(e), is_release(e)); };
    h.on_dimmed_changed = [](lv_event_t* e) { from(e)->change_dimmed(slider_value(e), is_release(e)); };
    h.on_orientation_changed = [](lv_event_t* e) {
        SettingsUIController* self = from(e);
        self->request_orientation(self->screen_.selected_orientation());
    };

    // The status line follows in update(), also after switching Bluetooth on.
    h.on_ble_changed = [](lv_event_t* e) { from(e)->actions().set_ble_enabled(is_checked(e)); };
    h.on_ble_startup_changed = [](lv_event_t* e) { from(e)->actions().set_ble_startup(is_checked(e)); };

    // Bar: the menu's pages, and its tools through the menu's own entry points.
    // The buttons that need a load cell are disabled in time-only mode.
    h.on_scale_clicked = [](lv_event_t* e) { from(e)->open_scale(); };
    h.on_calibrate_clicked = [](lv_event_t* e) { from(e)->open_calibrate(); };
    h.on_tune_pulses_clicked = [](lv_event_t* e) { from(e)->start_tool(&MenuUIController::handle_autotune); };
    h.on_motor_test_clicked = [](lv_event_t* e) { from(e)->start_tool(&MenuUIController::handle_motor_test); };
    h.on_profiles_clicked = [](lv_event_t* e) { from(e)->open_profiles(); };
    h.on_diagnostics_clicked = [](lv_event_t* e) { from(e)->open_menu_page(MenuPage::DIAGNOSTICS); };
    h.on_system_info_clicked = [](lv_event_t* e) { from(e)->open_menu_page(MenuPage::SYSTEM_INFO); };
    h.on_logs_data_clicked = [](lv_event_t* e) { from(e)->open_menu_page(MenuPage::LOGS_DATA); };
    h.on_stats_clicked = [](lv_event_t* e) { from(e)->open_menu_page(MenuPage::STATS); };
    h.on_done_clicked = [](lv_event_t* e) { from(e)->return_to_dashboard(); };
    return h;
}

void SettingsUIController::change_purge_amount(int32_t position, bool save) {
    const float amount_g = SettingsActions::purge_amount_from_slider(position);
    screen_.update_purge_amount_label(amount_g);
    actions().set_purge_amount(amount_g, save);
}

void SettingsUIController::change_freshness(int32_t step, bool save) {
    const float hours = SettingsActions::freshness_hours_at_step(step);
    screen_.update_freshness_label(hours);
    actions().set_freshness_hours(hours, save);
}

// The slider range starts at the minimum brightness: no clamping needed.
void SettingsUIController::change_brightness(int32_t percent, bool save) {
    screen_.update_brightness_label(percent);
    actions().set_brightness_normal(percent / kPercentPerUnit, save);
}

// Previews the dimmed level; saving it restores the normal brightness.
void SettingsUIController::change_dimmed(int32_t percent, bool save) {
    screen_.update_dimmed_label(percent);
    actions().set_brightness_dimmed(percent / kPercentPerUnit, save);
}

// The restart dialog (CONFIRM) deletes the page. A cancel comes back to
// SETTINGS (the dialog's previous state), which rebuilds the page with the
// setting in effect: nothing to restore here.
void SettingsUIController::request_load_cell(bool installed) {
    run_after_event([this, installed]() { actions().request_load_cell_installed(installed, nullptr); });
}

// A 180 degree flip applies at once; portrait <-> landscape asks for a restart
// (cancelled as for the load cell).
void SettingsUIController::request_orientation(int orientation) {
    if (orientation < 0) {
        return;
    }
    run_after_event([this, orientation]() { actions().request_orientation(orientation, nullptr); });
}

// The page of a previous visit is closed first, so showing the menu refreshes
// nothing stale; the page then refreshes itself once (statistics need the
// visible menu). Its root back returns to SETTINGS (MenuUIController::handle_back).
void SettingsUIController::open_menu_page(MenuPage page) {
    run_after_event([this, page]() {
        MenuScreen& menu = ui_manager_->menu_screen;
        menu.close_page();
        ui_manager_->switch_to_state(UIState::MENU);
        menu.open_page(page);
    });
}

// Scale and Calibrate: the landscape Scale page, or (kLandscapeScalePage off)
// the menu's Scale page and the menu's calibration entry as before.
void SettingsUIController::open_scale() {
    if (!UIManager::kLandscapeScalePage) {
        open_menu_page(MenuPage::SCALE);
        return;
    }
    run_after_event([this]() { ui_manager_->open_scale_page(ScaleEntrance::AT_REST); });
}

void SettingsUIController::open_calibrate() {
    if (!UIManager::kLandscapeScalePage) {
        start_tool(&MenuUIController::handle_calibrate);
        return;
    }
    run_after_event([this]() { ui_manager_->open_scale_page(ScaleEntrance::CALIBRATE); });
}

// Calibrate, Tune Pulses and Motor Test start exactly as from the menu's Tools
// items and come back to settings_home_state(), i.e. this page. The Motor Test
// runs on top of the page (its dialog returns to SETTINGS).
void SettingsUIController::start_tool(void (MenuUIController::*menu_entry)()) {
    run_after_event([this, menu_entry]() {
        if (MenuUIController* menu = ui_manager_->menu_controller_.get()) {
            (menu->*menu_entry)();
        }
    });
}

// Leaving SETTINGS deletes this page before the profiles page is built; its
// "< Settings" comes back to SETTINGS, which builds this page again.
void SettingsUIController::open_profiles() {
    run_after_event([this]() { ui_manager_->switch_to_state(UIState::PROFILES); });
}

void SettingsUIController::return_to_dashboard() {
    run_after_event([this]() { ui_manager_->switch_to_state(UIState::READY); });
}

void SettingsUIController::run_after_event(std::function<void()> action) {
    if (pending_action_) {
        return;
    }
    pending_action_ = std::move(action);
    if (lv_async_call(run_pending_action, this) != LV_RESULT_OK) {
        pending_action_ = nullptr;
    }
}

void SettingsUIController::run_pending_action(void* user_data) {
    auto* self = static_cast<SettingsUIController*>(user_data);
    std::function<void()> action = std::move(self->pending_action_);
    self->pending_action_ = nullptr;
    if (action && self->screen_.is_created()) {  // not when something else left the page meanwhile
        action();
    }
}

SettingsUIController* SettingsUIController::from(lv_event_t* e) {
    return static_cast<SettingsUIController*>(lv_event_get_user_data(e));
}

#endif  // HW_DISPLAY_NATIVE_LAYOUT
