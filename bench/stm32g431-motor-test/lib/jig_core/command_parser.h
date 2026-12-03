#pragma once
#include <cstdint>

// Turns one console line into a command and its argument. No hardware access,
// so the host tests cover it (pio test -e native).
namespace command_parser {

enum class Command : uint8_t {
    None,  // empty line
    Help,
    Status,
    Run,
    Stop,
    Pulse,
    StartDuty,
    EndDuty,
    Ramp,
    Freq,
    Limit,
    Dir,
    SoftPulse,
    StopMode,
    StopTime,
    Defaults,
    Dfu,
    Unknown,
};

enum class Arg : uint8_t {
    None,
    Number,   // decimal, no sign; value in Parsed::number
    Forward,  // "fwd"
    Reverse,  // "rev"
    Brake,    // "brake"
    Ramp,     // "ramp"
    PwmOff,   // "pwm0"
    Invalid,  // anything else, or more than one argument
};

struct Parsed {
    Command command = Command::None;
    Arg arg = Arg::None;
    uint32_t number = 0;
};

// `line` is a zero-terminated line without the line ending. Command and
// argument words are matched without regard to case.
Parsed parse(const char* line);

}  // namespace command_parser
