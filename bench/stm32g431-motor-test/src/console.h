#pragma once

// Serial console on the USB CDC port: commands in, timestamped motor log out.
// The command list is in README.md and behind the `help` command.
namespace console {

// fault: why the motor must stay off (shown in `status`, every start is refused), or
// nullptr. watchdog_reset: the watchdog caused the last reset.
void begin(const char* fault, bool watchdog_reset);

// Call from loop(): reads input, runs commands, prints what the motor did.
void poll();

// `run` with the current settings (KEY button).
void start_run();

}  // namespace console
