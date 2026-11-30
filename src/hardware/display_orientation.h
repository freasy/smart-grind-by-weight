#pragma once
#include <stdint.h>

// How the display panel is mounted. On boards with a native layout the UI is
// laid out for the mounted shape (portrait = tall, landscape = wide); the panel
// driver turns the picture so it appears upright for the viewer.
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

// True when both orientations show the UI with the same width and height
// (they only differ by a 180° turn), so the UI does not need a new layout.
inline bool display_orientations_share_axis(DisplayOrientation a, DisplayOrientation b) {
    return display_orientation_is_portrait(a) == display_orientation_is_portrait(b);
}

// Saved mounting orientation (preferences display/orientation; boards with
// HW_DISPLAY_SUPPORTS_ORIENTATION only). Defaults to LANDSCAPE.
DisplayOrientation load_saved_display_orientation();
void save_display_orientation(DisplayOrientation orientation);
