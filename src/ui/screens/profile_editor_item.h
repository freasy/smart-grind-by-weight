#pragma once

// Values shown for one profile in the profile editor pages.
struct ProfileEditorItem {
    const char* name;
    float weight;
    float time_seconds;
    bool selected;        // the profile currently active on the ready screen
    bool on_home_screen;  // has a ready-screen tab (false past the board limit)
};
