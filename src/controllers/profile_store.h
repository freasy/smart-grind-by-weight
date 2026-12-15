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
    uint8_t grinder_setting;  // clicks from zero, 0 = not set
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
// Keys:
//   "profiles"     list blob: self-describing header + one entry per profile
//   "profiles_bak" raw copy of a blob this firmware could not parse
//   "prof_sel"     selected list index (written on every swipe, kept out of the blob)
//   "prof_next"    next profile id; survives a blob reset so ids that grind logs
//                  already used are not handed out again
//
// Blob layout (little endian, packed):
//   header: u8 version, u8 header_size, u8 entry_size, u8 count
//   entry : u8 id, char name[11], f32 weight_g, f32 time_s, u8 grinder_setting
// Newer firmware may only APPEND fields to the header or to the entries and must
// keep the meaning of the existing prefix; readers use header_size/entry_size to
// skip what they do not know. A change that breaks the prefix needs a new key.
// Entries of older firmware end after time_s: they load with the default of their
// factory name, or none. Older firmware drops the setting when it
// saves the list.
//
// Devices that still carry the legacy 3-slot layout ("profile", "weight0-2",
// "time0-2") are migrated on first boot; the legacy keys are left untouched so
// an older firmware can still read them.
namespace profile_store {

enum class LoadResult {
    OK,          // list read into `out`
    MISSING,     // no blob yet (first boot of this firmware)
    UNPARSABLE,  // blob present but not readable by this firmware
};

LoadResult load_list(Preferences& prefs, ProfileList& out);
bool save_list(Preferences& prefs, const ProfileList& list);

// Copies the current (unparsable) blob to "profiles_bak" before it gets replaced.
void backup_blob(Preferences& prefs);
// Size of the stored backup in bytes (0 = none).
size_t backup_size(Preferences& prefs);

// Builds the initial list: SINGLE/DOUBLE/CUSTOM (ids 0-2, legacy values where
// the keys exist, factory defaults otherwise) followed by MOKA 4 (id 3). The
// selection comes from the legacy "profile" key.
void build_initial(Preferences& prefs, ProfileList& out);

bool has_selection(Preferences& prefs);
uint8_t load_selection(Preferences& prefs);
bool save_selection(Preferences& prefs, uint8_t index);

// Returns the stored next id, or `fallback` when none is stored.
uint8_t load_next_id(Preferences& prefs, uint8_t fallback);
bool save_next_id(Preferences& prefs, uint8_t next_id);

}  // namespace profile_store
