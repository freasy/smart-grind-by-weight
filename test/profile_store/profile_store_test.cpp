/* PC test of the stored profile list: an update must never cost the user their
   profiles. From the repository root, after any firmware build (it generates
   include/git_info.h):

   g++ -std=gnu++17 -I test/profile_store/stubs -o /tmp/profile_store_test \
       test/profile_store/profile_store_test.cpp \
       src/controllers/profile_store.cpp src/controllers/profile_controller.cpp &&
   /tmp/profile_store_test
*/
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "../../src/controllers/profile_controller.h"

namespace {
int failures = 0;

#define CHECK(condition)                                                      \
    do {                                                                      \
        if (!(condition)) {                                                   \
            ++failures;                                                       \
            std::printf("FAILED line %d: %s\n", __LINE__, #condition);        \
        }                                                                     \
    } while (0)

// The entry as the firmware before the grinder setting wrote it, on purpose not
// taken from the code under test.
#pragma pack(push, 1)
struct OldEntry {
    uint8_t id;
    char name[11];
    float weight;
    float time_seconds;
};
#pragma pack(pop)
static_assert(sizeof(OldEntry) == 20, "the old layout");

const std::vector<OldEntry> kOldList = {
    {0, "SINGLE", 9.3f, 5.5f},      // factory profile, own targets
    {1, "Morning", 18.4f, 10.5f},   // factory profile, renamed
    {3, "MOKA 4", 22.5f, 31.0f},
    {2, "Evening", 17.0f, 9.0f},    // factory profile, renamed
    {7, "DOUBLE", 17.5f, 9.5f},     // another profile given a factory name
};

void store_old_list(Preferences& prefs, const std::vector<OldEntry>& list) {
    std::vector<uint8_t> blob = {2, 4, sizeof(OldEntry), static_cast<uint8_t>(list.size())};
    const auto* bytes = reinterpret_cast<const uint8_t*>(list.data());
    blob.insert(blob.end(), bytes, bytes + list.size() * sizeof(OldEntry));
    prefs.entries["profiles"] = blob;
    prefs.entries["prof_sel"] = {2};
    prefs.entries["prof_next"] = {14};
}

ProfileController booted(Preferences& prefs) {
    ProfileController profiles;
    profiles.init(&prefs);
    return profiles;
}

void old_list_keeps_every_profile() {
    Preferences prefs;
    store_old_list(prefs, kOldList);
    const auto stored = prefs.entries["profiles"];
    ProfileController profiles = booted(prefs);

    CHECK(profiles.get_profile_count() == static_cast<int>(kOldList.size()));
    for (size_t i = 0; i < kOldList.size(); ++i) {
        CHECK(profiles.get_profile_id(i) == kOldList[i].id);
        CHECK(std::strcmp(profiles.get_profile_name(i), kOldList[i].name) == 0);
        CHECK(profiles.get_profile_weight(i) == kOldList[i].weight);
        CHECK(profiles.get_profile_time(i) == kOldList[i].time_seconds);
    }
    CHECK(profiles.get_current_profile() == 2);
    CHECK(prefs.entries["profiles"] == stored);  // nothing is written before the first edit
    CHECK(!prefs.isKey("profiles_bak"));
}

void old_list_gets_defaults_by_factory_name() {
    Preferences prefs;
    store_old_list(prefs, kOldList);
    ProfileController profiles = booted(prefs);
    CHECK(profiles.get_grinder_setting(0) == 30);
    CHECK(profiles.get_grinder_setting(1) == 0);  // renamed
    CHECK(profiles.get_grinder_setting(2) == 80);
    CHECK(profiles.get_grinder_setting(3) == 0);
    CHECK(profiles.get_grinder_setting(4) == 30);  // the name counts, not the id
}

void new_device_starts_with_the_defaults() {
    Preferences prefs;
    ProfileController profiles = booted(prefs);
    const int expected[] = {30, 30, 0, 80};
    CHECK(profiles.get_profile_count() == 4);
    for (int i = 0; i < 4; ++i) {
        CHECK(profiles.get_grinder_setting(i) == expected[i]);
    }
}

void settings_survive_a_restart() {
    Preferences prefs;
    store_old_list(prefs, kOldList);
    {
        ProfileController profiles = booted(prefs);
        profiles.set_grinder_setting(0, 0);    // cleared: must not get the default again
        profiles.set_grinder_setting(1, 240);
        profiles.set_grinder_setting(2, 241);  // out of range: ignored
    }
    ProfileController profiles = booted(prefs);
    CHECK(profiles.get_grinder_setting(0) == 0);
    CHECK(profiles.get_grinder_setting(1) == 240);
    CHECK(profiles.get_grinder_setting(2) == 80);
    CHECK(profiles.get_profile_weight(1) == 18.4f);
}

void older_firmware_can_read_the_new_list() {
    Preferences prefs;
    store_old_list(prefs, kOldList);
    booted(prefs).save_profiles();
    const std::vector<uint8_t>& blob = prefs.entries["profiles"];
    // What the older firmware checks and reads (load_list before this field).
    CHECK(blob[0] >= 2 && blob[1] >= 4 && blob[2] >= sizeof(OldEntry) && blob[3] == kOldList.size());
    CHECK(blob.size() >= static_cast<size_t>(blob[1] + blob[3] * blob[2]));
    for (size_t i = 0; i < kOldList.size(); ++i) {
        CHECK(std::memcmp(blob.data() + blob[1] + i * blob[2], &kOldList[i], sizeof(OldEntry)) == 0);
    }
}

void list_from_newer_firmware_keeps_every_profile() {
    // A longer header and longer entries: the known start is read, the rest skipped.
    constexpr uint8_t kHeaderSize = 8;
    constexpr uint8_t kEntrySize = 25;
    std::vector<uint8_t> blob = {3, kHeaderSize, kEntrySize, static_cast<uint8_t>(kOldList.size()), 9, 9, 9, 9};
    for (const OldEntry& entry : kOldList) {
        const auto* bytes = reinterpret_cast<const uint8_t*>(&entry);
        blob.insert(blob.end(), bytes, bytes + sizeof(entry));
        blob.insert(blob.end(), {77, 9, 9, 9, 9});  // the grinder setting and unknown fields
    }
    Preferences prefs;
    store_old_list(prefs, kOldList);
    prefs.entries["profiles"] = blob;
    ProfileController profiles = booted(prefs);
    CHECK(profiles.get_profile_count() == static_cast<int>(kOldList.size()));
    for (size_t i = 0; i < kOldList.size(); ++i) {
        CHECK(std::strcmp(profiles.get_profile_name(i), kOldList[i].name) == 0);
        CHECK(profiles.get_profile_weight(i) == kOldList[i].weight);
        CHECK(profiles.get_profile_time(i) == kOldList[i].time_seconds);
        CHECK(profiles.get_grinder_setting(i) == 77);
    }
}

void damaged_list_is_backed_up_before_it_is_replaced() {
    Preferences prefs;
    store_old_list(prefs, kOldList);
    prefs.entries["profiles"].pop_back();  // cut short by one byte
    const auto damaged = prefs.entries["profiles"];
    ProfileController profiles = booted(prefs);
    CHECK(prefs.entries["profiles_bak"] == damaged);
    CHECK(profiles.get_profile_count() == 4);
    CHECK(std::strcmp(profiles.get_profile_name(0), "SINGLE") == 0);
}

void nonsense_setting_counts_as_not_set() {
    Preferences prefs;
    store_old_list(prefs, kOldList);
    booted(prefs).save_profiles();
    std::vector<uint8_t>& blob = prefs.entries["profiles"];
    blob[blob[1] + sizeof(OldEntry)] = 250;  // the first entry's setting
    CHECK(booted(prefs).get_grinder_setting(0) == 0);
}

void added_profile_copies_the_setting() {
    Preferences prefs;
    ProfileController profiles = booted(prefs);
    const int added = profiles.add_profile(3);
    CHECK(profiles.get_grinder_setting(added) == 80);
}

// Factory list: 0 SINGLE 30, 1 DOUBLE 30, 2 CUSTOM not set, 3 MOKA 4 80
void change_is_needed_for_another_profile_with_another_setting() {
    Preferences prefs;
    {
        ProfileController profiles = booted(prefs);
        profiles.set_current_profile(3);
        CHECK(!profiles.is_grinder_change_needed());  // no grind to compare with yet
        profiles.set_current_profile(1);
        profiles.note_grinder_set();
        CHECK(!profiles.is_grinder_change_needed());

        profiles.set_current_profile(0);
        CHECK(!profiles.is_grinder_change_needed());  // other profile, same setting
        profiles.set_current_profile(2);
        CHECK(!profiles.is_grinder_change_needed());  // not set
        profiles.note_grinder_set();                  // keeps what DOUBLE left
        profiles.set_current_profile(3);
        CHECK(profiles.is_grinder_change_needed());
    }
    ProfileController profiles = booted(prefs);  // still known after a restart
    CHECK(profiles.is_grinder_change_needed());
    CHECK(profiles.get_last_grinder_setting() == 30);
    CHECK(std::strcmp(profiles.get_last_grinder_profile_name(), "DOUBLE") == 0);

    const int writes = prefs.write_count;
    profiles.note_grinder_set();
    CHECK(!profiles.is_grinder_change_needed());
    profiles.note_grinder_set();
    CHECK(prefs.write_count == writes + 1);  // written once, not at every grind
}

void dialing_in_the_same_profile_needs_no_change() {
    Preferences prefs;
    ProfileController profiles = booted(prefs);
    profiles.set_current_profile(1);
    profiles.note_grinder_set();
    profiles.set_grinder_setting(1, 28);
    CHECK(!profiles.is_grinder_change_needed());
    profiles.note_grinder_set();
    profiles.set_current_profile(0);
    CHECK(profiles.is_grinder_change_needed());
    CHECK(profiles.get_last_grinder_setting() == 28);
}

void deleted_last_profile_has_no_name() {
    Preferences prefs;
    ProfileController profiles = booted(prefs);
    profiles.set_current_profile(1);
    profiles.note_grinder_set();
    profiles.delete_profile(1);
    profiles.set_current_profile(2);  // MOKA 4
    CHECK(profiles.is_grinder_change_needed());
    CHECK(profiles.get_last_grinder_profile_name() == nullptr);
}
}  // namespace

int main() {
    old_list_keeps_every_profile();
    old_list_gets_defaults_by_factory_name();
    new_device_starts_with_the_defaults();
    settings_survive_a_restart();
    older_firmware_can_read_the_new_list();
    list_from_newer_firmware_keeps_every_profile();
    damaged_list_is_backed_up_before_it_is_replaced();
    nonsense_setting_counts_as_not_set();
    added_profile_copies_the_setting();
    change_is_needed_for_another_profile_with_another_setting();
    dialing_in_the_same_profile_needs_no_change();
    deleted_last_profile_has_no_name();
    std::printf(failures ? "%d checks failed\n" : "all checks passed\n", failures);
    return failures ? 1 : 0;
}
