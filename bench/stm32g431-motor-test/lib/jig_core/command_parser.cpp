#include "command_parser.h"

#include <cstddef>

namespace command_parser {
namespace {

struct Token {
    const char* text = nullptr;
    size_t length = 0;
};

bool is_space(char c) {
    return c == ' ' || c == '\t';
}

char to_lower(char c) {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

// Reads the next word at `cursor` and moves the cursor behind it.
Token next_token(const char*& cursor) {
    while (is_space(*cursor)) {
        ++cursor;
    }
    Token token;
    token.text = cursor;
    while (*cursor != '\0' && !is_space(*cursor)) {
        ++cursor;
    }
    token.length = static_cast<size_t>(cursor - token.text);
    return token;
}

bool equals(const Token& token, const char* word) {
    size_t i = 0;
    for (; i < token.length; ++i) {
        if (word[i] == '\0' || to_lower(token.text[i]) != word[i]) {
            return false;
        }
    }
    return word[i] == '\0';
}

// Decimal digits only; nine digits at most, so the value always fits.
bool to_number(const Token& token, uint32_t& value) {
    constexpr size_t kMaxDigits = 9;
    if (token.length == 0 || token.length > kMaxDigits) {
        return false;
    }
    uint32_t result = 0;
    for (size_t i = 0; i < token.length; ++i) {
        const char c = token.text[i];
        if (c < '0' || c > '9') {
            return false;
        }
        result = result * 10 + static_cast<uint32_t>(c - '0');
    }
    value = result;
    return true;
}

struct Name {
    const char* word;
    Command command;
};

constexpr Name kNames[] = {
    {"help", Command::Help},       {"?", Command::Help},           {"status", Command::Status},
    {"run", Command::Run},         {"stop", Command::Stop},        {"pulse", Command::Pulse},
    {"start", Command::StartDuty}, {"end", Command::EndDuty},      {"ramp", Command::Ramp},
    {"freq", Command::Freq},       {"limit", Command::Limit},      {"dir", Command::Dir},
    {"softpulse", Command::SoftPulse}, {"defaults", Command::Defaults}, {"dfu", Command::Dfu},
    {"stopmode", Command::StopMode}, {"stoptime", Command::StopTime},
};

struct ArgWord {
    const char* word;
    Arg arg;
};

constexpr ArgWord kArgWords[] = {
    {"fwd", Arg::Forward}, {"rev", Arg::Reverse}, {"brake", Arg::Brake}, {"ramp", Arg::Ramp}, {"pwm0", Arg::PwmOff},
};

Arg to_arg_word(const Token& token) {
    for (const ArgWord& entry : kArgWords) {
        if (equals(token, entry.word)) {
            return entry.arg;
        }
    }
    return Arg::Invalid;
}

Command to_command(const Token& token) {
    for (const Name& name : kNames) {
        if (equals(token, name.word)) {
            return name.command;
        }
    }
    return Command::Unknown;
}

}  // namespace

Parsed parse(const char* line) {
    Parsed parsed;
    const char* cursor = line;

    const Token name = next_token(cursor);
    if (name.length == 0) {
        return parsed;  // empty line
    }
    parsed.command = to_command(name);

    const Token argument = next_token(cursor);
    if (argument.length == 0) {
        return parsed;
    }
    if (next_token(cursor).length != 0) {
        parsed.arg = Arg::Invalid;  // more than one argument
    } else if (to_number(argument, parsed.number)) {
        parsed.arg = Arg::Number;
    } else {
        parsed.arg = to_arg_word(argument);
    }
    return parsed;
}

}  // namespace command_parser
