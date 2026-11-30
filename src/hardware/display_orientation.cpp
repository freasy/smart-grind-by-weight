#include "display_orientation.h"
#include "../config/constants.h"

#if HW_DISPLAY_SUPPORTS_ORIENTATION
#include <Preferences.h>

namespace {
constexpr char kDisplayPrefsNamespace[] = "display";
constexpr char kOrientationKey[] = "orientation";
}  // namespace

DisplayOrientation load_saved_display_orientation() {
    Preferences prefs;
    prefs.begin(kDisplayPrefsNamespace, false);  // writable so the namespace exists on first boot
    uint8_t stored = prefs.getUChar(kOrientationKey, static_cast<uint8_t>(DisplayOrientation::LANDSCAPE));
    prefs.end();

    if (stored >= kDisplayOrientationCount) {
        stored = static_cast<uint8_t>(DisplayOrientation::LANDSCAPE);
    }
    return static_cast<DisplayOrientation>(stored);
}

void save_display_orientation(DisplayOrientation orientation) {
    Preferences prefs;
    prefs.begin(kDisplayPrefsNamespace, false);
    prefs.putUChar(kOrientationKey, static_cast<uint8_t>(orientation));
    prefs.end();
}
#endif  // HW_DISPLAY_SUPPORTS_ORIENTATION
