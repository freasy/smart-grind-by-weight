#pragma once
#include <Preferences.h>
#include <cstdint>
#include "../config/constants.h"
#include "grind_mode.h"
#include "profile_store.h"

// Owns the user's editable profile list (1..USER_PROFILE_MAX_COUNT entries).
// Profiles are addressed by list index for the UI; `get_profile_id()` returns
// the stable id that grind logs record.
//
// New profiles can be added up to the board limit HW_MAX_PROFILES, and only
// that many become ready-screen tabs. A stored list with more profiles (saved by
// a build with a higher limit) is kept as it is: the profiles past the limit stay
// editable in the profile list until enough are deleted.
class ProfileController {
private:
    ProfileList list;
    GrindMode current_grind_mode;  // the stored choice (key "grind_mode")
    bool time_only = false;        // no load cell: the effective mode is always TIME
    Preferences* preferences;
    uint16_t last_grinder = 0;     // last grind: profile id (high byte) and grinder setting (low byte), 0 = none

    bool is_index_valid(int index) const { return index >= 0 && index < list.count; }
    bool is_id_in_use(uint8_t id) const;
    uint8_t allocate_id();
    void sanitize_loaded_list();
    void make_unique_default_name(char* out, size_t out_size) const;

public:
    void init(Preferences* prefs);
    void load_profiles();
    void save_profiles();

    // List management
    int get_profile_count() const { return list.count; }
    // Profiles shown as ready-screen tabs: the first HW_MAX_PROFILES of the list.
    int get_home_profile_count() const { return list.count < HW_MAX_PROFILES ? list.count : HW_MAX_PROFILES; }
    // Stored profiles past the board limit (only after a build with a higher limit).
    int get_hidden_profile_count() const { return list.count - get_home_profile_count(); }
    bool can_add_profile() const { return list.count < HW_MAX_PROFILES; }
    bool can_delete_profile() const { return list.count > 1; }
    // Appends a copy of the selected profile's targets under a free default
    // name ("PROFILE n"). Returns the new index, or -1 when the list is full.
    int add_profile();
    // Same, copying the targets of the profile at `source_index` instead.
    int add_profile(int source_index);
    // Removes a profile; the last remaining profile cannot be deleted.
    bool delete_profile(int index);
    // Applies a user-entered name (trimmed, allowed characters only).
    bool rename_profile(int index, const char* name);
    // Copies `name` into `out` trimmed and filtered to the allowed characters
    // (A-Z, a-z, 0-9, space). Returns false when nothing usable is left.
    static bool normalize_name(const char* name, char* out, size_t out_size);

    // Selection
    void set_current_profile(int index);
    int get_current_profile() const { return list.current_index; }
    uint8_t get_current_profile_id() const { return list.entries[list.current_index].id; }
    float get_current_weight() const { return list.entries[list.current_index].weight; }
    float get_current_time() const { return list.entries[list.current_index].time_seconds; }
    const char* get_current_name() const { return list.entries[list.current_index].name; }

    // Per-profile access by list index
    uint8_t get_profile_id(int index) const;
    const char* get_profile_name(int index) const;
    // `persist = false` only updates the value (the caller saves later).
    void set_profile_weight(int index, float weight, bool persist = true);
    float get_profile_weight(int index) const;
    void set_profile_time(int index, float seconds, bool persist = true);
    float get_profile_time(int index) const;

    // Grinder setting: clicks from zero, 0 = not set. Only a hint for the user, the
    // firmware can neither turn nor read the grinder.
    uint8_t get_grinder_setting(int index) const;
    void set_grinder_setting(int index, uint8_t setting, bool persist = true);
    // The selected profile needs another setting than the last grind had. Changing
    // the setting of the profile ground last does not count: the user is dialing in.
    bool is_grinder_change_needed() const;
    uint8_t get_last_grinder_setting() const { return static_cast<uint8_t>(last_grinder); }
    const char* get_last_grinder_profile_name() const;  // nullptr when that profile was deleted
    // Remembers the selected profile's setting as the grinder's; call it when a grind starts.
    void note_grinder_set();

    void update_current_weight(float weight);
    void update_current_time(float seconds);

    // Weight validation methods - single authority for all weight constraints
    bool is_weight_valid(float weight) const;
    float clamp_weight(float weight) const;

    bool is_time_valid(float seconds) const;
    float clamp_time(float seconds) const;

    // Grind mode persistence methods
    // Time-only mode (no load cell): the effective grind mode is TIME and mode
    // changes are ignored. The stored mode is kept and applies again once a load
    // cell is installed.
    void set_time_only(bool enabled) { time_only = enabled; }
    bool is_time_only() const { return time_only; }

    void set_grind_mode(GrindMode mode);
    GrindMode get_grind_mode() const { return time_only ? GrindMode::TIME : current_grind_mode; }
    void save_grind_mode();
};
