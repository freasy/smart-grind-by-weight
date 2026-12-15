#include "number_entry.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {
// Digits before the decimal point of `value`: 60 -> 2, 1000 -> 4.
size_t whole_digits(float value) {
    size_t digits = 1;
    for (; value >= 10.0f; value /= 10.0f) {
        ++digits;
    }
    return digits;
}
}  // namespace

void NumberEntry::begin(float value, const Limits& limits) {
    limits_ = limits;
    std::snprintf(text_, sizeof(text_), limits.decimals ? "%.1f" : "%.0f", value);
    length_ = std::strlen(text_);
    untouched_ = true;
}

void NumberEntry::type(char key) {
    const bool is_digit = key >= '0' && key <= '9';
    if (!is_digit && !(key == '.' && limits_.decimals)) {
        return;
    }
    if (untouched_) {
        untouched_ = false;
        length_ = 0;
        text_[0] = '\0';
    }

    const char* point = std::strchr(text_, '.');
    if (key == '.') {
        if (point) {
            return;
        }
        if (length_ == 0) {
            text_[length_++] = '0';  // ".5" is 0.5
        }
    } else if (point) {
        if (point[1] != '\0') {
            return;  // one decimal place
        }
    } else if (std::strcmp(text_, "0") == 0) {
        length_ = 0;  // "07" is 7
    } else if (length_ >= whole_digits(limits_.max)) {
        return;
    }
    text_[length_++] = key;
    text_[length_] = '\0';
}

void NumberEntry::erase() {
    untouched_ = false;
    if (length_ > 0) {
        text_[--length_] = '\0';
    }
}

bool NumberEntry::value(float* out) const {
    if (length_ == 0) {
        return false;
    }
    const float typed = std::strtof(text_, nullptr);
    if (typed < limits_.min || typed > limits_.max) {
        return false;
    }
    *out = typed;
    return true;
}
