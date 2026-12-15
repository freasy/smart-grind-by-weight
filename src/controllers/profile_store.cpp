#include "profile_store.h"
#include <Arduino.h>
#include <stddef.h>
#include <string.h>

namespace {

constexpr char kProfilesKey[] = "profiles";
constexpr char kBackupKey[] = "profiles_bak";
constexpr char kSelectionKey[] = "prof_sel";
constexpr char kNextIdKey[] = "prof_next";

// Version 1 was a pre-release layout without a self-describing header; it is
// treated as unparsable (backed up, then rebuilt from the legacy keys).
constexpr uint8_t kBlobVersion = 2;

// Legacy 3-slot layout (firmware before the editable profile list)
constexpr char kLegacyCurrentKey[] = "profile";
constexpr char kLegacyWeightKeys[3][8] = {"weight0", "weight1", "weight2"};
constexpr char kLegacyTimeKeys[3][6] = {"time0", "time1", "time2"};

#pragma pack(push, 1)
struct BlobHeader {
    uint8_t version;
    uint8_t header_size;
    uint8_t entry_size;
    uint8_t count;
};

struct BlobEntry {
    uint8_t id;
    char name[USER_PROFILE_NAME_MAX_LENGTH];
    float weight;
    float time_seconds;
    uint8_t grinder_setting;
};
#pragma pack(pop)

static_assert(sizeof(BlobHeader) == 4, "Profile blob header layout changed");
static_assert(sizeof(BlobEntry) == 21, "Profile blob entry layout changed");

// Entries of the first firmware with this layout end before grinder_setting. They
// must stay readable: rejecting them would replace the user's profiles.
constexpr size_t kMinEntrySize = offsetof(BlobEntry, grinder_setting);

// Upper bound for blobs written by newer firmware with appended fields.
constexpr size_t kMaxHeaderSize = 64;
constexpr size_t kMaxEntrySize = 64;
constexpr size_t kMaxBlobSize = kMaxHeaderSize + USER_PROFILE_MAX_COUNT * kMaxEntrySize;

void log_write_failure(const char* key) {
    LOG_BLE("[PROFILES] ERROR: NVS write failed for key '%s'\n", key);
}

// The factory profiles; the index is the profile id.
struct FactoryProfile {
    const char* name;
    uint8_t grinder_setting;
};
constexpr FactoryProfile kFactoryProfiles[] = {
    {"SINGLE", USER_SINGLE_ESPRESSO_GRINDER_SETTING},
    {"DOUBLE", USER_DOUBLE_ESPRESSO_GRINDER_SETTING},
    {"CUSTOM", USER_CUSTOM_PROFILE_GRINDER_SETTING},
    {"MOKA 4", USER_MOKA4_PROFILE_GRINDER_SETTING},
};

void set_factory_profile(Profile& profile, uint8_t id, float weight, float time_seconds) {
    profile.id = id;
    strncpy(profile.name, kFactoryProfiles[id].name, sizeof(profile.name) - 1);
    profile.name[sizeof(profile.name) - 1] = '\0';
    profile.weight = weight;
    profile.time_seconds = time_seconds;
    profile.grinder_setting = kFactoryProfiles[id].grinder_setting;
}

// For a list without settings: a profile with a factory name gets that name's
// default, every other profile none. The id does not matter: renaming CUSTOM to
// "MOKA 4" makes it a moka pot profile.
uint8_t default_grinder_setting(const char* name) {
    for (const FactoryProfile& factory : kFactoryProfiles) {
        if (strcmp(name, factory.name) == 0) {
            return factory.grinder_setting;
        }
    }
    return 0;
}

}  // namespace

namespace profile_store {

LoadResult load_list(Preferences& prefs, ProfileList& out) {
    if (!prefs.isKey(kProfilesKey)) {
        return LoadResult::MISSING;
    }

    const size_t length = prefs.getBytesLength(kProfilesKey);
    if (length < sizeof(BlobHeader) || length > kMaxBlobSize) {
        LOG_BLE("[PROFILES] Stored list has unexpected size %u\n", static_cast<unsigned>(length));
        return LoadResult::UNPARSABLE;
    }

    uint8_t buffer[kMaxBlobSize];
    if (prefs.getBytes(kProfilesKey, buffer, length) != length) {
        return LoadResult::UNPARSABLE;
    }

    BlobHeader header;
    memcpy(&header, buffer, sizeof(header));
    const bool header_ok = header.version >= kBlobVersion &&
                           header.header_size >= sizeof(BlobHeader) &&
                           header.entry_size >= kMinEntrySize &&
                           header.count >= 1 && header.count <= USER_PROFILE_MAX_COUNT &&
                           length >= static_cast<size_t>(header.header_size) + header.count * header.entry_size;
    if (!header_ok) {
        LOG_BLE("[PROFILES] Stored list not readable (version %u, header %u, entry %u, count %u)\n",
                header.version, header.header_size, header.entry_size, header.count);
        return LoadResult::UNPARSABLE;
    }

    memset(&out, 0, sizeof(out));
    out.count = header.count;
    for (uint8_t i = 0; i < header.count; ++i) {
        // Read only the known prefix of each entry; newer fields are skipped, fields
        // an older firmware did not write stay 0.
        BlobEntry entry = {};
        const size_t known_size = header.entry_size < sizeof(entry) ? header.entry_size : sizeof(entry);
        memcpy(&entry, buffer + header.header_size + i * header.entry_size, known_size);
        Profile& profile = out.entries[i];
        profile.id = entry.id;
        memcpy(profile.name, entry.name, sizeof(profile.name));
        profile.name[sizeof(profile.name) - 1] = '\0';
        profile.weight = entry.weight;
        profile.time_seconds = entry.time_seconds;
        profile.grinder_setting =
            header.entry_size > kMinEntrySize ? entry.grinder_setting : default_grinder_setting(profile.name);
    }
    return LoadResult::OK;
}

bool save_list(Preferences& prefs, const ProfileList& list) {
    uint8_t buffer[sizeof(BlobHeader) + USER_PROFILE_MAX_COUNT * sizeof(BlobEntry)];
    const uint8_t count = list.count <= USER_PROFILE_MAX_COUNT ? list.count : USER_PROFILE_MAX_COUNT;

    BlobHeader header = {kBlobVersion, sizeof(BlobHeader), sizeof(BlobEntry), count};
    memcpy(buffer, &header, sizeof(header));
    for (uint8_t i = 0; i < count; ++i) {
        const Profile& profile = list.entries[i];
        BlobEntry entry;
        memset(&entry, 0, sizeof(entry));
        entry.id = profile.id;
        memcpy(entry.name, profile.name, sizeof(entry.name));
        entry.weight = profile.weight;
        entry.time_seconds = profile.time_seconds;
        entry.grinder_setting = profile.grinder_setting;
        memcpy(buffer + sizeof(header) + i * sizeof(BlobEntry), &entry, sizeof(entry));
    }

    const size_t length = sizeof(BlobHeader) + count * sizeof(BlobEntry);
    if (prefs.putBytes(kProfilesKey, buffer, length) != length) {
        log_write_failure(kProfilesKey);
        return false;
    }
    return true;
}

void backup_blob(Preferences& prefs) {
    const size_t length = prefs.getBytesLength(kProfilesKey);
    if (length == 0 || length > kMaxBlobSize) {
        LOG_BLE("[PROFILES] Unparsable list (%u bytes) too large to back up\n", static_cast<unsigned>(length));
        return;
    }
    uint8_t buffer[kMaxBlobSize];
    if (prefs.getBytes(kProfilesKey, buffer, length) != length) {
        return;
    }
    if (prefs.putBytes(kBackupKey, buffer, length) != length) {
        log_write_failure(kBackupKey);
        return;
    }
    LOG_BLE("[PROFILES] Unparsable list (%u bytes) copied to '%s'\n", static_cast<unsigned>(length), kBackupKey);
}

size_t backup_size(Preferences& prefs) {
    return prefs.isKey(kBackupKey) ? prefs.getBytesLength(kBackupKey) : 0;
}

void build_initial(Preferences& prefs, ProfileList& out) {
    memset(&out, 0, sizeof(out));

    // Ids 0-2 keep the meaning the legacy firmware gave profile_id in grind logs.
    // Each legacy key is optional: firmware before grind-by-time had no time keys.
    set_factory_profile(out.entries[0], 0,
                        prefs.getFloat(kLegacyWeightKeys[0], USER_SINGLE_ESPRESSO_WEIGHT_G),
                        prefs.getFloat(kLegacyTimeKeys[0], USER_SINGLE_ESPRESSO_TIME_S));
    set_factory_profile(out.entries[1], 1,
                        prefs.getFloat(kLegacyWeightKeys[1], USER_DOUBLE_ESPRESSO_WEIGHT_G),
                        prefs.getFloat(kLegacyTimeKeys[1], USER_DOUBLE_ESPRESSO_TIME_S));
    set_factory_profile(out.entries[2], 2,
                        prefs.getFloat(kLegacyWeightKeys[2], USER_CUSTOM_PROFILE_WEIGHT_G),
                        prefs.getFloat(kLegacyTimeKeys[2], USER_CUSTOM_PROFILE_TIME_S));
    set_factory_profile(out.entries[3], 3, USER_MOKA4_PROFILE_WEIGHT_G, USER_MOKA4_PROFILE_TIME_S);

    out.count = 4;
    out.next_id = 4;

    int legacy_current = prefs.getInt(kLegacyCurrentKey, USER_DEFAULT_PROFILE_INDEX);
    out.current_index = (legacy_current >= 0 && legacy_current < 3)
                            ? static_cast<uint8_t>(legacy_current)
                            : USER_DEFAULT_PROFILE_INDEX;
}

bool has_selection(Preferences& prefs) {
    return prefs.isKey(kSelectionKey);
}

uint8_t load_selection(Preferences& prefs) {
    return prefs.getUChar(kSelectionKey, USER_DEFAULT_PROFILE_INDEX);
}

bool save_selection(Preferences& prefs, uint8_t index) {
    if (prefs.putUChar(kSelectionKey, index) != sizeof(uint8_t)) {
        log_write_failure(kSelectionKey);
        return false;
    }
    return true;
}

uint8_t load_next_id(Preferences& prefs, uint8_t fallback) {
    return prefs.isKey(kNextIdKey) ? prefs.getUChar(kNextIdKey, fallback) : fallback;
}

bool save_next_id(Preferences& prefs, uint8_t next_id) {
    if (prefs.putUChar(kNextIdKey, next_id) != sizeof(uint8_t)) {
        log_write_failure(kNextIdKey);
        return false;
    }
    return true;
}

}  // namespace profile_store
