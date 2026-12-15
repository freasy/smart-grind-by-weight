#include "profile_controller.h"
#include <Arduino.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

static_assert(USER_MAX_TARGET_TIME_S + GRIND_TIMEOUT_TIME_MODE_MARGIN_SEC <= GRIND_TIMEOUT_SEC,
              "GRIND_TIMEOUT_SEC sizes the log buffers and must cover the longest time-mode grind");
static_assert(HW_MAX_PROFILES >= 4, "The 4 default profiles must all fit on the ready screen");
static_assert(HW_MAX_PROFILES <= USER_PROFILE_MAX_COUNT, "The board limit cannot exceed the stored list size");

namespace {
constexpr char kDefaultNamePrefix[] = "PROFILE";
constexpr char kLastGrinderKey[] = "grinder_last";

bool is_allowed_name_char(char c) {
    return isalnum(static_cast<unsigned char>(c)) || c == ' ';
}
}  // namespace

void ProfileController::init(Preferences* prefs) {
    preferences = prefs;
    current_grind_mode = GrindMode::WEIGHT;
    last_grinder = preferences->getUShort(kLastGrinderKey, 0);
    load_profiles();
}

void ProfileController::load_profiles() {
    const profile_store::LoadResult result = profile_store::load_list(*preferences, list);
    const bool rebuilt = (result != profile_store::LoadResult::OK);
    if (rebuilt) {
        if (result == profile_store::LoadResult::UNPARSABLE) {
            profile_store::backup_blob(*preferences);  // never overwrite data we cannot read
        }
        // First boot of this firmware (or unreadable data): migrate the legacy
        // 3-slot layout and add MOKA 4.
        profile_store::build_initial(*preferences, list);
    } else {
        list.current_index = profile_store::load_selection(*preferences);
    }

    // Ids handed out before (stored separately) must not be reused, even when
    // the list itself had to be rebuilt.
    uint8_t next_id = profile_store::load_next_id(*preferences, list.next_id);
    for (uint8_t i = 0; i < list.count; ++i) {
        if (list.entries[i].id >= next_id && list.entries[i].id < UINT8_MAX) {
            next_id = list.entries[i].id + 1;
        }
    }
    list.next_id = next_id;

    sanitize_loaded_list();

    if (rebuilt) {
        save_profiles();
        profile_store::save_selection(*preferences, list.current_index);
        profile_store::save_next_id(*preferences, list.next_id);
    }

    const char* source = "loaded";
    if (result == profile_store::LoadResult::MISSING) {
        source = "migrated from the legacy keys";
    } else if (result == profile_store::LoadResult::UNPARSABLE) {
        source = "rebuilt, unreadable list backed up";
    }
    LOG_BLE("[PROFILES] %u profiles (%s), %d on the ready screen (limit %d), selected %u, next id %u, backup %u B\n",
            list.count, source, get_home_profile_count(), HW_MAX_PROFILES, list.current_index, list.next_id,
            static_cast<unsigned>(profile_store::backup_size(*preferences)));

    int stored_mode = preferences->getInt("grind_mode", static_cast<int>(GrindMode::WEIGHT));
    current_grind_mode = static_cast<GrindMode>(stored_mode);
}

void ProfileController::sanitize_loaded_list() {
    for (uint8_t i = 0; i < list.count; ++i) {
        Profile& profile = list.entries[i];
        profile.weight = clamp_weight(profile.weight);
        profile.time_seconds = clamp_time(profile.time_seconds);
        if (profile.grinder_setting > USER_GRINDER_SETTING_MAX) {
            profile.grinder_setting = 0;
        }

        char normalized[USER_PROFILE_NAME_MAX_LENGTH];
        if (normalize_name(profile.name, normalized, sizeof(normalized))) {
            strcpy(profile.name, normalized);
        } else {
            char fallback[USER_PROFILE_NAME_MAX_LENGTH];
            make_unique_default_name(fallback, sizeof(fallback));
            strcpy(profile.name, fallback);
        }

        // Ids must be unique; repair a duplicate instead of dropping the profile.
        for (uint8_t j = 0; j < i; ++j) {
            if (list.entries[j].id == profile.id) {
                profile.id = allocate_id();
                break;
            }
        }
    }
    // Only profiles with a ready-screen tab can be selected. A selection past the
    // board limit falls back to the first profile (the profiles themselves stay).
    if (list.current_index >= get_home_profile_count()) {
        list.current_index = 0;
    }
}

void ProfileController::save_profiles() {
    profile_store::save_list(*preferences, list);
}

bool ProfileController::is_id_in_use(uint8_t id) const {
    for (uint8_t i = 0; i < list.count; ++i) {
        if (list.entries[i].id == id) {
            return true;
        }
    }
    return false;
}

uint8_t ProfileController::allocate_id() {
    // Ids only wrap after 256 creations; skip ids still held by a profile.
    uint8_t id = list.next_id;
    while (is_id_in_use(id)) {
        ++id;
    }
    list.next_id = static_cast<uint8_t>(id + 1);
    profile_store::save_next_id(*preferences, list.next_id);
    return id;
}

void ProfileController::make_unique_default_name(char* out, size_t out_size) const {
    for (int number = list.count + 1; number < 100; ++number) {
        snprintf(out, out_size, "%s %d", kDefaultNamePrefix, number);
        bool taken = false;
        for (uint8_t i = 0; i < list.count; ++i) {
            if (strcmp(list.entries[i].name, out) == 0) {
                taken = true;
                break;
            }
        }
        if (!taken) {
            return;
        }
    }
}

bool ProfileController::normalize_name(const char* name, char* out, size_t out_size) {
    if (!out || out_size == 0) {
        return false;
    }
    out[0] = '\0';
    if (!name) {
        return false;
    }

    const size_t max_chars = (out_size - 1 < USER_PROFILE_NAME_MAX_CHARS) ? out_size - 1 : USER_PROFILE_NAME_MAX_CHARS;
    size_t length = 0;
    for (const char* c = name; *c != '\0' && length < max_chars; ++c) {
        if (!is_allowed_name_char(*c)) {
            continue;
        }
        if (*c == ' ' && length == 0) {
            continue;  // drop leading spaces
        }
        out[length++] = *c;
    }
    while (length > 0 && out[length - 1] == ' ') {
        --length;  // drop trailing spaces
    }
    out[length] = '\0';
    return length > 0;
}

int ProfileController::add_profile() {
    return add_profile(list.current_index);
}

int ProfileController::add_profile(int source_index) {
    if (!can_add_profile() || !is_index_valid(source_index)) {
        return -1;
    }

    const Profile& source = list.entries[source_index];
    Profile& created = list.entries[list.count];
    created.id = allocate_id();
    make_unique_default_name(created.name, sizeof(created.name));
    created.weight = source.weight;
    created.time_seconds = source.time_seconds;
    created.grinder_setting = source.grinder_setting;

    int new_index = list.count;
    list.count++;
    save_profiles();
    return new_index;
}

bool ProfileController::delete_profile(int index) {
    if (!is_index_valid(index) || !can_delete_profile()) {
        return false;
    }

    for (int i = index; i < list.count - 1; ++i) {
        list.entries[i] = list.entries[i + 1];
    }
    list.count--;

    // Keep the same profile selected; if it was the deleted one, its
    // neighbour (the next one, or the new last one) takes over.
    if (index < list.current_index) {
        list.current_index--;
    } else if (list.current_index >= list.count) {
        list.current_index = list.count - 1;
    }

    save_profiles();
    profile_store::save_selection(*preferences, list.current_index);
    return true;
}

bool ProfileController::rename_profile(int index, const char* name) {
    if (!is_index_valid(index)) {
        return false;
    }
    char normalized[USER_PROFILE_NAME_MAX_LENGTH];
    if (!normalize_name(name, normalized, sizeof(normalized))) {
        return false;
    }
    strcpy(list.entries[index].name, normalized);
    save_profiles();
    return true;
}

void ProfileController::set_current_profile(int index) {
    if (is_index_valid(index) && index != list.current_index) {
        list.current_index = static_cast<uint8_t>(index);
        profile_store::save_selection(*preferences, list.current_index);  // small key, not the whole list
    }
}

uint8_t ProfileController::get_profile_id(int index) const {
    return is_index_valid(index) ? list.entries[index].id : 0;
}

const char* ProfileController::get_profile_name(int index) const {
    return is_index_valid(index) ? list.entries[index].name : "UNKNOWN";
}

void ProfileController::set_profile_weight(int index, float weight, bool persist) {
    if (is_index_valid(index) && is_weight_valid(weight)) {
        list.entries[index].weight = weight;
        if (persist) {
            save_profiles();
        }
    }
}

float ProfileController::get_profile_weight(int index) const {
    return is_index_valid(index) ? list.entries[index].weight : 0.0f;
}

void ProfileController::set_profile_time(int index, float seconds, bool persist) {
    if (is_index_valid(index) && is_time_valid(seconds)) {
        list.entries[index].time_seconds = seconds;
        if (persist) {
            save_profiles();
        }
    }
}

float ProfileController::get_profile_time(int index) const {
    return is_index_valid(index) ? list.entries[index].time_seconds : 0.0f;
}

uint8_t ProfileController::get_grinder_setting(int index) const {
    return is_index_valid(index) ? list.entries[index].grinder_setting : 0;
}

void ProfileController::set_grinder_setting(int index, uint8_t setting, bool persist) {
    if (is_index_valid(index) && setting <= USER_GRINDER_SETTING_MAX) {
        list.entries[index].grinder_setting = setting;
        if (persist) {
            save_profiles();
        }
    }
}

bool ProfileController::is_grinder_change_needed() const {
    const Profile& profile = list.entries[list.current_index];
    return last_grinder != 0 && profile.grinder_setting != 0 && profile.id != (last_grinder >> 8) &&
           profile.grinder_setting != get_last_grinder_setting();
}

const char* ProfileController::get_last_grinder_profile_name() const {
    for (uint8_t i = 0; i < list.count; ++i) {
        if (list.entries[i].id == (last_grinder >> 8)) {
            return list.entries[i].name;
        }
    }
    return nullptr;
}

void ProfileController::note_grinder_set() {
    const Profile& profile = list.entries[list.current_index];
    const uint16_t grinder = static_cast<uint16_t>((profile.id << 8) | profile.grinder_setting);
    if (profile.grinder_setting == 0 || grinder == last_grinder) {
        return;  // nothing to remember, or no need for another NVS write
    }
    last_grinder = grinder;
    if (preferences->putUShort(kLastGrinderKey, last_grinder) != sizeof(last_grinder)) {
        LOG_BLE("[PROFILES] ERROR: NVS write failed for key '%s'\n", kLastGrinderKey);
    }
}

bool ProfileController::is_weight_valid(float weight) const {
    return weight >= USER_MIN_TARGET_WEIGHT_G && weight <= USER_MAX_TARGET_WEIGHT_G;
}

float ProfileController::clamp_weight(float weight) const {
    if (!(weight >= USER_MIN_TARGET_WEIGHT_G)) return USER_MIN_TARGET_WEIGHT_G;  // also catches NaN
    if (weight > USER_MAX_TARGET_WEIGHT_G) return USER_MAX_TARGET_WEIGHT_G;
    return weight;
}

void ProfileController::update_current_weight(float weight) {
    if (is_weight_valid(weight)) {
        list.entries[list.current_index].weight = weight;
    }
}

void ProfileController::update_current_time(float seconds) {
    if (is_time_valid(seconds)) {
        list.entries[list.current_index].time_seconds = seconds;
    }
}

bool ProfileController::is_time_valid(float seconds) const {
    return seconds >= USER_MIN_TARGET_TIME_S && seconds <= USER_MAX_TARGET_TIME_S;
}

float ProfileController::clamp_time(float seconds) const {
    if (!(seconds >= USER_MIN_TARGET_TIME_S)) return USER_MIN_TARGET_TIME_S;  // also catches NaN
    if (seconds > USER_MAX_TARGET_TIME_S) return USER_MAX_TARGET_TIME_S;
    return seconds;
}

void ProfileController::set_grind_mode(GrindMode mode) {
    if (time_only) {
        return;  // only time mode exists without a load cell; keep the stored choice
    }
    current_grind_mode = mode;
    save_grind_mode();
}

void ProfileController::save_grind_mode() {
    preferences->putInt("grind_mode", static_cast<int>(current_grind_mode));
}
