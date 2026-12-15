/* PC test of what can be typed on the number pad. From the repository root:

   g++ -std=gnu++17 -o /tmp/number_entry_test \
       test/number_entry/number_entry_test.cpp src/ui/number_entry.cpp &&
   /tmp/number_entry_test
*/
#include <cstdio>
#include <cstring>
#include "../../src/ui/number_entry.h"

namespace {
int failures = 0;

#define CHECK(condition)                                               \
    do {                                                               \
        if (!(condition)) {                                            \
            ++failures;                                                \
            std::printf("FAILED line %d: %s\n", __LINE__, #condition); \
        }                                                              \
    } while (0)

const NumberEntry::Limits kWeight{5.0f, 1000.0f, true};
const NumberEntry::Limits kTime{0.5f, 60.0f, true};
const NumberEntry::Limits kGrinder{0.0f, 240.0f, false};

// Types `keys` ('<' = backspace) over `value` and returns the entry.
NumberEntry typed(float value, const NumberEntry::Limits& limits, const char* keys) {
    NumberEntry entry;
    entry.begin(value, limits);
    for (const char* key = keys; *key; ++key) {
        if (*key == '<') {
            entry.erase();
        } else {
            entry.type(*key);
        }
    }
    return entry;
}

bool shows(const NumberEntry& entry, const char* text) { return std::strcmp(entry.text(), text) == 0; }

bool gives(const NumberEntry& entry, float expected) {
    float value = -1.0f;
    return entry.value(&value) && value == expected;
}

bool refused(const NumberEntry& entry) {
    float value = -1.0f;
    return !entry.value(&value) && value == -1.0f;
}

void the_old_number_is_replaced_or_edited() {
    CHECK(shows(typed(22.0f, kWeight, ""), "22.0"));
    CHECK(typed(22.0f, kWeight, "").untouched());
    CHECK(gives(typed(22.0f, kWeight, ""), 22.0f));
    CHECK(shows(typed(22.0f, kWeight, "7"), "7"));
    CHECK(!typed(22.0f, kWeight, "7").untouched());
    CHECK(shows(typed(22.0f, kWeight, "<"), "22."));
    CHECK(gives(typed(22.0f, kWeight, "<5"), 22.5f));
    CHECK(shows(typed(80.0f, kGrinder, ""), "80"));
    CHECK(shows(typed(80.0f, kGrinder, "<"), "8"));
}

void one_decimal_place() {
    CHECK(gives(typed(22.0f, kWeight, "126.1"), 126.1f));
    CHECK(shows(typed(22.0f, kWeight, "126.19"), "126.1"));
    CHECK(shows(typed(22.0f, kWeight, "1.2.3"), "1.2"));
    CHECK(shows(typed(5.0f, kTime, ".5"), "0.5"));
    CHECK(gives(typed(5.0f, kTime, ".5"), 0.5f));
    CHECK(gives(typed(5.0f, kTime, "12."), 12.0f));
    CHECK(shows(typed(80.0f, kGrinder, "3.5"), "35"));  // clicks are whole numbers
}

void no_more_digits_than_the_limit_has() {
    CHECK(gives(typed(22.0f, kWeight, "10000"), 1000.0f));
    CHECK(gives(typed(22.0f, kWeight, "1000.0"), 1000.0f));
    CHECK(shows(typed(5.0f, kTime, "123"), "12"));
    CHECK(shows(typed(80.0f, kGrinder, "2401"), "240"));
    CHECK(shows(typed(80.0f, kGrinder, "007"), "7"));
}

void outside_the_limits_is_refused() {
    CHECK(refused(typed(22.0f, kWeight, "4.9")));
    CHECK(refused(typed(22.0f, kWeight, "1000.1")));
    CHECK(refused(typed(5.0f, kTime, "60.1")));
    CHECK(refused(typed(5.0f, kTime, "0.4")));
    CHECK(refused(typed(80.0f, kGrinder, "241")));
    CHECK(gives(typed(80.0f, kGrinder, "0"), 0.0f));  // not set
    CHECK(refused(typed(22.0f, kWeight, "<<<<")));    // empty
    CHECK(refused(typed(80.0f, kGrinder, "<<<")));
    CHECK(refused(typed(5.0f, kTime, ".")));          // "0."
    CHECK(shows(typed(22.0f, kWeight, "<<<<<<3"), "3"));
}

// A typed number must be the one the rest of the firmware shows for it.
void every_weight_step_survives() {
    for (int tenths = 50; tenths <= 10000; ++tenths) {
        char text[12];
        std::snprintf(text, sizeof(text), "%d.%d", tenths / 10, tenths % 10);
        float value = 0.0f;
        char shown[12] = "";
        if (typed(22.0f, kWeight, text).value(&value)) {
            std::snprintf(shown, sizeof(shown), "%.1f", value);
        }
        if (std::strcmp(shown, text) != 0) {
            CHECK(!"a typed weight changed");
            std::printf("  %s became %s\n", text, shown);
            return;
        }
    }
}
}  // namespace

int main() {
    the_old_number_is_replaced_or_edited();
    one_decimal_place();
    no_more_digits_than_the_limit_has();
    outside_the_limits_is_refused();
    every_weight_step_survives();
    std::printf(failures ? "%d checks failed\n" : "all checks passed\n", failures);
    return failures ? 1 : 0;
}
