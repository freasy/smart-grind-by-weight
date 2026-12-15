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

// Optional sign, digits, at most one point or comma; nine digits at most.
bool to_number(const Token& token, double& value) {
    constexpr int kMaxDigits = 9;
    size_t i = 0;
    const bool negative = token.text[0] == '-';
    if (negative || token.text[0] == '+') {
        ++i;
    }
    uint32_t digits_value = 0;
    uint32_t divisor = 1;
    int digits = 0;
    bool in_fraction = false;
    for (; i < token.length; ++i) {
        const char c = token.text[i];
        if ((c == '.' || c == ',') && !in_fraction) {
            in_fraction = true;
        } else if (c >= '0' && c <= '9' && digits < kMaxDigits) {
            digits_value = digits_value * 10 + static_cast<uint32_t>(c - '0');
            ++digits;
            if (in_fraction) {
                divisor *= 10;
            }
        } else {
            return false;
        }
    }
    if (digits == 0) {
        return false;
    }
    value = static_cast<double>(digits_value) / divisor;
    if (negative) {
        value = -value;
    }
    return true;
}

struct Name {
    const char* word;
    Command command;
};

constexpr Name kNames[] = {
    {"help", Command::Help},   {"?", Command::Help},        {"status", Command::Status},
    {"tare", Command::Tare},   {"cal", Command::Calibrate}, {"check", Command::Check},
    {"live", Command::Live},   {"noise", Command::Noise},   {"factor", Command::Factor},
    {"dfu", Command::Dfu},
};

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
    const bool is_number = to_number(argument, parsed.number) && next_token(cursor).length == 0;
    parsed.arg = is_number ? Arg::Number : Arg::Invalid;
    return parsed;
}

}  // namespace command_parser
