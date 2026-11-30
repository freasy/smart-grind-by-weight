#pragma once
#include <stdint.h>

// How the display panel is mounted. The UI keeps its logical 280x456 portrait
// layout; the panel driver turns it so it appears upright for the viewer.
// Values are stored in preferences (display/orientation), keep them stable.
enum class DisplayOrientation : uint8_t {
    LANDSCAPE = 0,          // panel lying wide (default)
    PORTRAIT = 1,           // panel standing, UI turned 90°
    LANDSCAPE_FLIPPED = 2,  // panel lying wide, upside down
    PORTRAIT_FLIPPED = 3,   // panel standing, UI turned 270°
};

constexpr uint8_t kDisplayOrientationCount = 4;

inline bool display_orientation_is_portrait(DisplayOrientation orientation) {
    return orientation == DisplayOrientation::PORTRAIT || orientation == DisplayOrientation::PORTRAIT_FLIPPED;
}
