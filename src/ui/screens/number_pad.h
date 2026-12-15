#pragma once
#include <lvgl.h>
#include "../../config/constants.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include "../number_entry.h"

// Full-screen number pad of the landscape pages (800x480), opened by a tap on a
// number between - and +:
//
//   < Cancel   Weight                              [ OK ]  (icons)
//              MOKA 4            [  1  ] [  2  ] [  3  ]
//        [      22.5      ]      [  4  ] [  5  ] [  6  ]
//            5 to 1000 g         [  7  ] [  8  ] [  9  ]
//                                [  .  ] [  0  ] [ del ]
//
// It lies on the page's root, so its input reaches the page's one event
// callback: while is_open(), the page passes its events to handle_event() and
// does nothing else with them. It exists only while it is open.
class NumberPad {
public:
    enum class Result {
        NONE,    // still open
        CANCEL,  // closed, nothing to change
        OK,      // closed, value() is the new number (within the limits)
    };

    // `title` must outlive the pad (a string literal); the other texts are copied.
    void open(lv_obj_t* page_root, const char* title, const char* subject, const char* limits_text, float value,
              const NumberEntry::Limits& limits);
    // Safe inside the pad's own events. Call it before the page's root is deleted.
    void close();
    bool is_open() const { return root_ != nullptr; }

    Result handle_event(lv_event_t* e);
    float value() const { return value_; }
    // What the field shows.
    const char* text() const { return entry_.text(); }

private:
    void type_selected_key();
    void show_entry();

    NumberEntry entry_;
    float value_ = 0.0f;
    lv_obj_t* root_ = nullptr;
    lv_obj_t* cancel_button_ = nullptr;
    lv_obj_t* ok_button_ = nullptr;
    lv_obj_t* field_ = nullptr;
    lv_obj_t* keys_ = nullptr;
};

#endif  // HW_DISPLAY_NATIVE_LAYOUT
