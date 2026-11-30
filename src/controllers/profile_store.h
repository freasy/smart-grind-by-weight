#pragma once
#include <Preferences.h>
#include <cstdint>
#include "../config/constants.h"

// One grind profile. `id` is stable for the lifetime of the profile and is
// what grind logs record, so deleting or adding profiles never changes the
// meaning of an older log entry.
struct Profile {
    uint8_t id;
    char name[USER_PROFILE_NAME_MAX_LENGTH];
    float weight;
    float time_seconds;
};

// The user's ordered profile list plus the selection and the id allocator.
struct ProfileList {
    Profile entries[USER_PROFILE_MAX_COUNT];
    uint8_t count;
    uint8_t current_index;
    uint8_t next_id;
};

// Persistence of the profile list in NVS (namespace of the passed Preferences).
//
// Layout: a single versioned blob under key "profiles". Devices that still
// carry the legacy 3-slot layout ("profile", "weight0-2", "time0-2") are
// migrated on first boot; the legacy keys are left untouched so an older
// firmware can still read them.
namespace profile_store {

// Reads the blob. Returns false when it is missing, has an unknown version or
// a wrong size; structural fields (count, selection) are validated, values are
// left to the caller to clamp.
bool load(Preferences& prefs, ProfileList& out);

// Writes the whole list atomically.
void save(Preferences& prefs, const ProfileList& list);

// Builds the initial list: SINGLE/DOUBLE/CUSTOM (ids 0-2, legacy values when
// present, factory defaults otherwise) followed by MOKA 4 (id 3).
void build_initial(Preferences& prefs, ProfileList& out);

}  // namespace profile_store
