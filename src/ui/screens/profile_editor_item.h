#pragma once
#include "../../controllers/profile_controller.h"

// Values shown for one profile in the profile editor pages.
struct ProfileEditorItem {
    const char* name;
    float weight;
    float time_seconds;
    uint8_t grinder_setting;  // clicks from zero, 0 = not set (landscape page only)
    bool selected;        // the profile currently active on the ready screen
    bool on_home_screen;  // has a ready-screen tab (false past the board limit)
};

// The item of profile `index` (the portrait pages and the landscape Profiles page).
inline ProfileEditorItem make_profile_editor_item(const ProfileController& profiles, int index) {
    ProfileEditorItem item;
    item.name = profiles.get_profile_name(index);
    item.weight = profiles.get_profile_weight(index);
    item.time_seconds = profiles.get_profile_time(index);
    item.grinder_setting = profiles.get_grinder_setting(index);
    item.selected = (index == profiles.get_current_profile());
    item.on_home_screen = (index < profiles.get_home_profile_count());
    return item;
}
