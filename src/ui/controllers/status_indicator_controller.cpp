#include "status_indicator_controller.h"

#include <Arduino.h>
#include <cstdio>
#include <cstring>

#include "../../config/constants.h"
#include "../../controllers/grind_events.h"
#include "../../system/diagnostics_controller.h"
#include "../ui_manager.h"
#include "../ui_metrics.h"

StatusIndicatorController::StatusIndicatorController(UIManager* manager)
    : ui_manager_(manager) {}

void StatusIndicatorController::build() {
    if (!ui_manager_) {
        return;
    }

    if (ble_status_icon_) {
        return;
    }

    // Create BLE status icon (rightmost)
    ble_status_icon_ = lv_label_create(lv_scr_act());
    lv_label_set_text(ble_status_icon_, LV_SYMBOL_BLUETOOTH);
    lv_obj_set_style_text_font(ble_status_icon_, UI_FONT(24), 0);
    lv_obj_set_style_text_color(ble_status_icon_, lv_color_hex(THEME_COLOR_ACCENT), 0);
    lv_obj_align(ble_status_icon_, LV_ALIGN_TOP_RIGHT, UI_PX(-10), UI_PX(10));
    lv_obj_add_flag(ble_status_icon_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(ble_status_icon_, LV_OBJ_FLAG_CLICKABLE);

    // Create warning icon (left of BLE icon)
    warning_icon_ = lv_label_create(lv_scr_act());
    lv_label_set_text(warning_icon_, LV_SYMBOL_WARNING);
    lv_obj_set_style_text_font(warning_icon_, UI_FONT(24), 0);
    lv_obj_set_style_text_color(warning_icon_, lv_color_hex(THEME_COLOR_WARNING), 0);
    lv_obj_align(warning_icon_, LV_ALIGN_TOP_RIGHT, UI_PX(-45), UI_PX(10));
    lv_obj_add_flag(warning_icon_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(warning_icon_, LV_OBJ_FLAG_CLICKABLE);

#if DEBUG_ENABLE_LOADCELL_MOCK
    // Grind time (top left), the marker of mock builds
    grind_clock_label_ = lv_label_create(lv_scr_act());
    lv_label_set_text(grind_clock_label_, "");
    lv_obj_set_style_text_font(grind_clock_label_, UI_FONT(24), 0);
    lv_obj_set_style_text_color(grind_clock_label_, lv_color_hex(THEME_COLOR_TEXT_SECONDARY), 0);
    lv_obj_align(grind_clock_label_, LV_ALIGN_TOP_LEFT, UI_PX(10), UI_PX(10));
    lv_obj_add_flag(grind_clock_label_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(grind_clock_label_, LV_OBJ_FLAG_CLICKABLE);
#endif

    update_ble_status_icon();
    update_warning_icon();
}

void StatusIndicatorController::update() {
    update_ble_status_icon();
    update_warning_icon();
#if DEBUG_ENABLE_LOADCELL_MOCK
    update_grind_clock();
#endif
}

#if DEBUG_ENABLE_LOADCELL_MOCK
void StatusIndicatorController::on_grind_event(const GrindEventData& event_data) {
    switch (event_data.event) {
        case UIGrindEvent::PHASE_CHANGED:
        case UIGrindEvent::PROGRESS_UPDATED:
        case UIGrindEvent::COMPLETED:
        case UIGrindEvent::TIMEOUT:
        case UIGrindEvent::STOPPED:
            grind_clock_.update(event_data.phase, millis());
            break;
        default:
            break;  // motor/pulse events come from the grinder and carry no grind phase
    }
}

void StatusIndicatorController::update_grind_clock() {
    GrindController* grind = ui_manager_ ? ui_manager_->grind_controller : nullptr;
    if (!grind || !grind_clock_label_) {
        return;
    }

    const uint32_t now = millis();
    // The landscape dashboard shows the grind time itself, where this label
    // would cover the profile name.
    if (!grind_clock_.is_started() || ui_manager_->is_dashboard_active()) {
        lv_obj_add_flag(grind_clock_label_, LV_OBJ_FLAG_HIDDEN);
        return;
    }

    const GrindSessionDescriptor& session = grind->get_session_descriptor();
    const uint32_t limit_ms = session.mode == GrindMode::TIME ? session.target_time_ms : 0;
    char text[16];
    std::snprintf(text, sizeof(text), "%.1fs", grind_clock_.elapsed_ms(now, limit_ms) / 1000.0f);
    if (std::strcmp(lv_label_get_text(grind_clock_label_), text) != 0) {
        lv_label_set_text(grind_clock_label_, text);
    }
    lv_obj_clear_flag(grind_clock_label_, LV_OBJ_FLAG_HIDDEN);
}
#endif

void StatusIndicatorController::update_ble_status_icon() {
    if (!ui_manager_ || !ble_status_icon_) {
        return;
    }

    auto* bluetooth = ui_manager_->bluetooth_manager;
    if (bluetooth && bluetooth->is_enabled()) {
        lv_obj_clear_flag(ble_status_icon_, LV_OBJ_FLAG_HIDDEN);
#if HW_DISPLAY_SLOW_FULL_REDRAW
        // Setting a style redraws the icon; on the big display that would cost
        // a frame on every UI loop, so only set it when the state changes.
        const int8_t connected = bluetooth->is_connected() ? 1 : 0;
        if (connected == ble_icon_connected_state_) {
            return;
        }
        ble_icon_connected_state_ = connected;
#endif
        lv_obj_set_style_text_color(ble_status_icon_,
                                    bluetooth->is_connected() ? lv_color_hex(THEME_COLOR_SUCCESS)
                                                              : lv_color_hex(THEME_COLOR_ACCENT),
                                    0);
    } else {
        lv_obj_add_flag(ble_status_icon_, LV_OBJ_FLAG_HIDDEN);
#if HW_DISPLAY_SLOW_FULL_REDRAW
        ble_icon_connected_state_ = -1;
#endif
    }
}

void StatusIndicatorController::update_warning_icon() {
    if (!ui_manager_ || !warning_icon_) {
        return;
    }

    // Check if there are any diagnostic warnings
    if (ui_manager_->diagnostics_controller_) {
        DiagnosticCode diagnostic = ui_manager_->diagnostics_controller_->get_highest_priority_warning();
        if (diagnostic != DiagnosticCode::NONE) {
            lv_obj_clear_flag(warning_icon_, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(warning_icon_, LV_OBJ_FLAG_HIDDEN);
        }
    } else {
        lv_obj_add_flag(warning_icon_, LV_OBJ_FLAG_HIDDEN);
    }
}
