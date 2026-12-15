#pragma once
#include <cstddef>

// What is typed on the number pad (NumberPad): a number with at most one
// decimal place. No LVGL here; PC test: test/number_entry/.
class NumberEntry {
public:
    struct Limits {
        float min;
        float max;
        bool decimals;  // false: whole numbers only
    };

    // Starts with `value` shown: the first digit replaces it, erase() edits it.
    void begin(float value, const Limits& limits);
    // '0' to '9' or '.'; keys that do not fit (second point, too many digits) do nothing.
    void type(char key);
    void erase();

    const char* text() const { return text_; }
    // The old number is still shown, nothing has been typed.
    bool untouched() const { return untouched_; }
    // False, and `out` unchanged: nothing typed, or outside the limits.
    bool value(float* out) const;

private:
    char text_[12] = "";
    size_t length_ = 0;
    Limits limits_{0.0f, 0.0f, false};
    bool untouched_ = true;
};
