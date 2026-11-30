#include "profile_store.h"
#include <string.h>

namespace {

constexpr char kProfilesKey[] = "profiles";
constexpr uint8_t kBlobVersion = 1;

// Legacy 3-slot layout (firmware before the editable profile list)
constexpr char kLegacyCurrentKey[] = "profile";
constexpr char kLegacyWeightKeys[3][8] = {"weight0", "weight1", "weight2"};
constexpr char kLegacyTimeKeys[3][6] = {"time0", "time1", "time2"};

#pragma pack(push, 1)
struct StoredProfile {
    uint8_t id;
    char name[USER_PROFILE_NAME_MAX_LENGTH];
    float weight;
    float time_seconds;
};

struct StoredProfileBlob {
    uint8_t version;
    uint8_t count;
    uint8_t current_index;
    uint8_t next_id;
    StoredProfile entries[USER_PROFILE_MAX_COUNT];
};
#pragma pack(pop)

void set_profile(Profile& profile, uint8_t id, const char* name, float weight, float time_seconds) {
    profile.id = id;
    strncpy(profile.name, name, sizeof(profile.name) - 1);
    profile.name[sizeof(profile.name) - 1] = '\0';
    profile.weight = weight;
    profile.time_seconds = time_seconds;
}

}  // namespace

namespace profile_store {

bool load(Preferences& prefs, ProfileList& out) {
    StoredProfileBlob blob;
    if (!prefs.isKey(kProfilesKey) || prefs.getBytesLength(kProfilesKey) != sizeof(blob)) {
        return false;
    }
    if (prefs.getBytes(kProfilesKey, &blob, sizeof(blob)) != sizeof(blob)) {
        return false;
    }
    if (blob.version != kBlobVersion || blob.count == 0 || blob.count > USER_PROFILE_MAX_COUNT) {
        return false;
    }

    memset(&out, 0, sizeof(out));
    out.count = blob.count;
    out.current_index = (blob.current_index < blob.count) ? blob.current_index : 0;
    out.next_id = blob.next_id;
    for (uint8_t i = 0; i < blob.count; ++i) {
        const StoredProfile& stored = blob.entries[i];
        Profile& profile = out.entries[i];
        profile.id = stored.id;
        memcpy(profile.name, stored.name, sizeof(profile.name));
        profile.name[sizeof(profile.name) - 1] = '\0';
        profile.weight = stored.weight;
        profile.time_seconds = stored.time_seconds;
    }
    return true;
}

void save(Preferences& prefs, const ProfileList& list) {
    StoredProfileBlob blob;
    memset(&blob, 0, sizeof(blob));
    blob.version = kBlobVersion;
    blob.count = list.count;
    blob.current_index = list.current_index;
    blob.next_id = list.next_id;
    for (uint8_t i = 0; i < list.count && i < USER_PROFILE_MAX_COUNT; ++i) {
        const Profile& profile = list.entries[i];
        StoredProfile& stored = blob.entries[i];
        stored.id = profile.id;
        memcpy(stored.name, profile.name, sizeof(stored.name));
        stored.weight = profile.weight;
        stored.time_seconds = profile.time_seconds;
    }
    prefs.putBytes(kProfilesKey, &blob, sizeof(blob));
}

void build_initial(Preferences& prefs, ProfileList& out) {
    memset(&out, 0, sizeof(out));

    // Ids 0-2 keep the meaning the legacy firmware gave profile_id in grind logs.
    set_profile(out.entries[0], 0, "SINGLE",
                prefs.getFloat(kLegacyWeightKeys[0], USER_SINGLE_ESPRESSO_WEIGHT_G),
                prefs.getFloat(kLegacyTimeKeys[0], USER_SINGLE_ESPRESSO_TIME_S));
    set_profile(out.entries[1], 1, "DOUBLE",
                prefs.getFloat(kLegacyWeightKeys[1], USER_DOUBLE_ESPRESSO_WEIGHT_G),
                prefs.getFloat(kLegacyTimeKeys[1], USER_DOUBLE_ESPRESSO_TIME_S));
    set_profile(out.entries[2], 2, "CUSTOM",
                prefs.getFloat(kLegacyWeightKeys[2], USER_CUSTOM_PROFILE_WEIGHT_G),
                prefs.getFloat(kLegacyTimeKeys[2], USER_CUSTOM_PROFILE_TIME_S));
    set_profile(out.entries[3], 3, "MOKA 4", USER_MOKA4_PROFILE_WEIGHT_G, USER_MOKA4_PROFILE_TIME_S);

    out.count = 4;
    out.next_id = 4;

    int legacy_current = prefs.getInt(kLegacyCurrentKey, USER_DEFAULT_PROFILE_INDEX);
    out.current_index = (legacy_current >= 0 && legacy_current < 3)
                            ? static_cast<uint8_t>(legacy_current)
                            : USER_DEFAULT_PROFILE_INDEX;
}

}  // namespace profile_store
