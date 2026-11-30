#include "profile_controller.h"
#include <Arduino.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

static_assert(USER_MAX_TARGET_TIME_S < GRIND_TIMEOUT_SEC,
              "Maximum target time must leave room for tare/settling before the grind timeout");
static_assert(USER_PROFILE_MAX_COUNT >= 4, "Default profile list needs at least 4 slots");

namespace {
constexpr char kDefaultNamePrefix[] = "PROFILE";

bool is_allowed_name_char(char c) {
    return isalnum(static_cast<unsigned char>(c)) || c == ' ';
}
}  // namespace

void ProfileController::init(Preferences* prefs) {
    preferences = prefs;
    current_grind_mode = GrindMode::WEIGHT;
    load_profiles();
}

void ProfileController::load_profiles() {
    if (!profile_store::load(*preferences, list)) {
        // First boot of this firmware (or unreadable data): migrate the legacy
        // 3-slot layout and add MOKA 4, then persist the new layout.
        profile_store::build_initial(*preferences, list);
        sanitize_loaded_list();
        save_profiles();
    } else {
        sanitize_loaded_list();
    }

    int stored_mode = preferences->getInt("grind_mode", static_cast<int>(GrindMode::WEIGHT));
    current_grind_mode = static_cast<GrindMode>(stored_mode);
}

void ProfileController::sanitize_loaded_list() {
    for (uint8_t i = 0; i < list.count; ++i) {
        Profile& profile = list.entries[i];
        profile.weight = clamp_weight(profile.weight);
        profile.time_seconds = clamp_time(profile.time_seconds);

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
    if (list.current_index >= list.count) {
        list.current_index = 0;
    }
}

void ProfileController::save_profiles() {
    profile_store::save(*preferences, list);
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
    if (!can_add_profile()) {
        return -1;
    }

    const Profile& source = list.entries[list.current_index];
    Profile& created = list.entries[list.count];
    created.id = allocate_id();
    make_unique_default_name(created.name, sizeof(created.name));
    created.weight = source.weight;
    created.time_seconds = source.time_seconds;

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
        save_profiles();
    }
}

uint8_t ProfileController::get_profile_id(int index) const {
    return is_index_valid(index) ? list.entries[index].id : 0;
}

const char* ProfileController::get_profile_name(int index) const {
    return is_index_valid(index) ? list.entries[index].name : "UNKNOWN";
}

void ProfileController::set_profile_weight(int index, float weight) {
    if (is_index_valid(index) && is_weight_valid(weight)) {
        list.entries[index].weight = weight;
        save_profiles();
    }
}

float ProfileController::get_profile_weight(int index) const {
    return is_index_valid(index) ? list.entries[index].weight : 0.0f;
}

void ProfileController::set_profile_time(int index, float seconds) {
    if (is_index_valid(index) && is_time_valid(seconds)) {
        list.entries[index].time_seconds = seconds;
        save_profiles();
    }
}

float ProfileController::get_profile_time(int index) const {
    return is_index_valid(index) ? list.entries[index].time_seconds : 0.0f;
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
    current_grind_mode = mode;
    save_grind_mode();
}

void ProfileController::save_grind_mode() {
    preferences->putInt("grind_mode", static_cast<int>(current_grind_mode));
}
