#pragma once
#include <cstdint>

// Turns one console line into a command and its number. No hardware access,
// so the host tests cover it (pio test -e native).
namespace command_parser {

enum class Command : uint8_t {
    None,  // empty line
    Help,
    Status,
    Tare,
    Calibrate,
    Check,
    Live,
    Noise,
    Factor,
    Dfu,
    Unknown,
};

enum class Arg : uint8_t {
    None,
    Number,   // value in Parsed::number
    Invalid,  // not a number, or more than one argument
};

struct Parsed {
    Command command = Command::None;
    Arg arg = Arg::None;
    double number = 0;
};

// `line` is a zero-terminated line without the line ending. Commands are matched
// without regard to case. Numbers are decimal, with an optional sign and a point
// or a comma before the fraction.
Parsed parse(const char* line);

}  // namespace command_parser
