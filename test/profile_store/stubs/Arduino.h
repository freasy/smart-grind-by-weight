#pragma once
// Just enough of Arduino for the profile code on the PC: LOG_BLE prints to Serial.
#include <cstdint>
#include <cstdio>
#include <cstring>

struct SerialStub {
    template <class... Args>
    void printf(const char*, Args...) {}
};
inline SerialStub Serial;
