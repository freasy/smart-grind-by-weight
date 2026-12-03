#include "console.h"

#include <Arduino.h>

#include "command_parser.h"
#include "motor_drive.h"
#include "motor_profile.h"
#include "rom_bootloader.h"

namespace console {
namespace {

using command_parser::Arg;
using command_parser::Command;
using command_parser::Parsed;
using motor_drive::Report;
using motor_drive::StartResult;
using motor_drive::StopReason;
using motor_profile::Range;
using motor_profile::Settings;
using motor_profile::StopMode;

constexpr size_t kLineSize = 48;

// A terminal program asserts DTR when it opens the port, but needs a moment to
// switch the port to raw mode. Text sent before that is echoed back by the host
// and would arrive here as input.
constexpr uint32_t kGreetingDelayMs = 300;

constexpr char kHelp[] =
    "commands (any input brakes a running motor first):\r\n"
    "  run            soft start, then hold until stop or the run limit\r\n"
    "  stop           brake (IN1 = IN2 = low)\r\n"
    "  pulse <ms>     run for 5-10000 ms, then stop as `stopmode` says\r\n"
    "  start <%>      duty at the start of the ramp, 0-100\r\n"
    "  end <%>        duty after the ramp, 1-100\r\n"
    "  ramp <ms>      ramp time, 0-5000 (0 = no ramp)\r\n"
    "  freq <Hz>      PWM frequency, 1000-25000\r\n"
    "  limit <s>      longest run, 1-120\r\n"
    "  dir fwd|rev    direction of the next start\r\n"
    "  softpulse 0|1  pulses use the ramp (1) or start at the end duty (0)\r\n"
    "  stopmode brake|ramp|pwm0   how a pulse or the run limit ends: brake at once,\r\n"
    "                 ramp the duty to 0 then brake, or PWM 0 then brake\r\n"
    "  stoptime <ms>  length of the ramp-down or PWM-0 phase, 0-2000\r\n"
    "  defaults       back to the grinder firmware's values\r\n"
    "  status         settings and state\r\n"
    "  dfu            reboot into the USB bootloader for flashing\r\n"
    "KEY button: start / stop (brake)\r\n";

Settings settings;
const char* fault = nullptr;  // why the motor must stay off, or nullptr
bool reset_by_watchdog = false;
bool terminal_was_open = false;
bool greeting_pending = false;
uint32_t terminal_opened_ms = 0;

char line[kLineSize];
size_t line_length = 0;
bool line_too_long = false;
char previous_char = 0;

unsigned long ul(uint32_t value) {
    return static_cast<unsigned long>(value);
}

void print_time(uint32_t ms) {
    Serial.printf("[%4lu.%03lu] ", ul(ms / 1000), ul(ms % 1000));
}

const char* direction_name(bool reverse) {
    return reverse ? "rev" : "fwd";
}

const char* stop_reason_name(StopReason reason) {
    switch (reason) {
        case StopReason::Console: return "console input";
        case StopReason::Key: return "KEY button";
        case StopReason::RunLimit: return "run limit";
        case StopReason::PulseDone: return "pulse done";
        default: return "?";
    }
}

// "brake at once", "duty ramps to 0 % in 200 ms, then brake" or "PWM 0 for 200 ms, then brake"
void print_stop_mode(StopMode mode, uint32_t stop_ms) {
    if (mode == StopMode::RampDown && stop_ms > 0) {
        Serial.printf("duty ramps to 0 %% in %lu ms, then brake", ul(stop_ms));
    } else if (mode == StopMode::PwmOff && stop_ms > 0) {
        Serial.printf("PWM 0 for %lu ms, then brake", ul(stop_ms));
    } else {
        Serial.print("brake at once");
    }
}

void print_settings() {
    Serial.printf("drive: %s, start %lu %%, end %lu %%, ramp %lu ms, PWM %lu Hz, run limit %lu s, pulses %s\r\n",
                  direction_name(settings.reverse), ul(settings.start_percent), ul(settings.end_percent),
                  ul(settings.ramp_ms), ul(settings.freq_hz), ul(settings.run_limit_s),
                  settings.soft_start_pulses ? "use the ramp" : "start at the end duty");
    Serial.print("stop:  ");
    print_stop_mode(settings.stop_mode, settings.stop_ms);
    Serial.println(" (end of a pulse, run limit; console and KEY always brake at once)");
}

void print_status() {
    Serial.println("G431 motor test jig (DFRobot DRI0042)");
    if (fault != nullptr) {
        Serial.printf("ERROR: %s, the motor cannot be started\r\n", fault);
    }
    if (reset_by_watchdog) {
        Serial.println("NOTE: the last reset came from the watchdog");
    }
    Serial.printf("state: %s\r\n", motor_drive::is_running() ? "RUNNING" : "stopped");
    print_settings();
    const motor_drive::Outputs outputs = motor_drive::read_outputs();
    Serial.printf("pins:  PWM B7 = %d (duty %lu %%), IN1 B9 = %d, IN2 B5 = %d, read back; COM to GND\r\n", outputs.pwm,
                  ul(outputs.duty_percent), outputs.in1, outputs.in2);
    Serial.println("`help` lists the commands");
}

void print_motor_events() {
    Report report;
    const uint32_t events = motor_drive::take_events(report);
    if (events & motor_drive::kEventRampDone) {
        print_time(report.ramp_done_ms);
        Serial.println("ramp done");
    }
    if (events & motor_drive::kEventSoftStopBegun) {
        print_time(report.soft_stop_ms);
        if (report.stop_mode == StopMode::RampDown) {
            Serial.printf("soft stop begins: duty %lu %% -> 0 %%\r\n", ul(report.duty_percent_at_stop));
        } else {
            Serial.println("soft stop begins: PWM 0, direction inputs kept");
        }
    }
    if (events & motor_drive::kEventStopped) {
        const uint64_t on_us = motor_profile::us_for_periods(report.on_periods, report.freq_hz);
        print_time(report.stop_ms);
        Serial.printf("stop (%s), motor was on for %lu.%lu ms", stop_reason_name(report.reason),
                      ul(static_cast<uint32_t>(on_us / 1000)), ul(static_cast<uint32_t>(on_us % 1000 / 100)));
        if (report.soft_stop) {
            const uint64_t soft_us = motor_profile::us_for_periods(report.soft_stop_periods, report.freq_hz);
            Serial.printf(" + %lu.%lu ms soft stop", ul(static_cast<uint32_t>(soft_us / 1000)),
                          ul(static_cast<uint32_t>(soft_us % 1000 / 100)));
        }
        Serial.printf("; at stop: IN1=%d IN2=%d, duty %lu %%\r\n", report.in1_at_stop, report.in2_at_stop,
                      ul(report.duty_percent_at_stop));
    }
}

void start_motor(uint32_t pulse_ms) {
    if (fault != nullptr) {
        Serial.printf("ERROR: %s, the motor cannot be started\r\n", fault);
        return;
    }
    const uint32_t now = millis();
    switch (motor_drive::start(settings, pulse_ms)) {
        case StartResult::Started: {
            const bool ramps = settings.ramp_ms > 0 && settings.start_percent < settings.end_percent &&
                               (pulse_ms == 0 || settings.soft_start_pulses);
            print_time(now);
            if (pulse_ms != 0) {
                Serial.printf("pulse %lu ms %s: ", ul(pulse_ms), direction_name(settings.reverse));
            } else {
                Serial.printf("run %s (limit %lu s): ", direction_name(settings.reverse), ul(settings.run_limit_s));
            }
            if (ramps) {
                Serial.printf("%lu %% -> %lu %% in %lu ms", ul(settings.start_percent), ul(settings.end_percent),
                              ul(settings.ramp_ms));
            } else {
                Serial.printf("%lu %% at once", ul(settings.end_percent));
            }
            Serial.printf(", PWM %lu Hz; stop: ", ul(settings.freq_hz));
            print_stop_mode(settings.stop_mode, settings.stop_ms);
            Serial.println();
            break;
        }
        case StartResult::NotReady:
            Serial.println("ERROR: motor drive not set up");
            break;
        case StartResult::AlreadyRunning:
            Serial.println("already running");
            break;
        case StartResult::BrakeBeforeReversing:
            Serial.println("too early: brake for 500 ms before starting in the other direction");
            break;
    }
}

bool has_no_argument(const Parsed& parsed) {
    if (parsed.arg == Arg::None) {
        return true;
    }
    Serial.println("this command takes no argument");
    return false;
}

// Stores the command's number if it is inside the range; explains otherwise.
bool read_number(const Parsed& parsed, const Range& range, const char* unit, uint32_t& value) {
    if (parsed.arg != Arg::Number || !motor_profile::in_range(range, parsed.number)) {
        Serial.printf("needs a number from %lu to %lu (%s)\r\n", ul(range.min), ul(range.max), unit);
        return false;
    }
    value = parsed.number;
    return true;
}

void set_start_duty(const Parsed& parsed) {
    uint32_t percent = 0;
    if (!read_number(parsed, motor_profile::kStartDutyPercent, "%", percent)) {
        return;
    }
    if (percent > settings.end_percent) {
        Serial.printf("start must not be above end (%lu %%)\r\n", ul(settings.end_percent));
        return;
    }
    settings.start_percent = percent;
    print_settings();
}

void set_end_duty(const Parsed& parsed) {
    uint32_t percent = 0;
    if (!read_number(parsed, motor_profile::kEndDutyPercent, "%", percent)) {
        return;
    }
    if (percent < settings.start_percent) {
        Serial.printf("end must not be below start (%lu %%)\r\n", ul(settings.start_percent));
        return;
    }
    settings.end_percent = percent;
    print_settings();
}

void set_direction(const Parsed& parsed) {
    if (parsed.arg != Arg::Forward && parsed.arg != Arg::Reverse) {
        Serial.println("use: dir fwd  or  dir rev");
        return;
    }
    settings.reverse = parsed.arg == Arg::Reverse;
    print_settings();
}

void set_soft_pulses(const Parsed& parsed) {
    if (parsed.arg != Arg::Number || parsed.number > 1) {
        Serial.println("use: softpulse 0  or  softpulse 1");
        return;
    }
    settings.soft_start_pulses = parsed.number == 1;
    print_settings();
}

void set_stop_mode(const Parsed& parsed) {
    switch (parsed.arg) {
        case Arg::Brake: settings.stop_mode = StopMode::Brake; break;
        case Arg::Ramp: settings.stop_mode = StopMode::RampDown; break;
        case Arg::PwmOff: settings.stop_mode = StopMode::PwmOff; break;
        default:
            Serial.println("use: stopmode brake, stopmode ramp  or  stopmode pwm0");
            return;
    }
    print_settings();
}

void reboot_into_dfu() {
    motor_drive::stop(StopReason::Console);
    Serial.println("rebooting into the USB bootloader (0483:df11); flash with: pio run -t upload");
    Serial.flush();
    delay(100);  // let the host fetch the line before USB goes away
    rom_bootloader::reboot_into_dfu();
}

void execute(const Parsed& parsed) {
    uint32_t number = 0;
    switch (parsed.command) {
        case Command::None:
            break;
        case Command::Help:
            Serial.print(kHelp);
            break;
        case Command::Status:
            print_status();
            break;
        case Command::Run:
            if (has_no_argument(parsed)) {
                start_motor(0);
            }
            break;
        case Command::Stop:
            // Reading the command has already stopped a running motor
            Serial.println("motor is stopped");
            break;
        case Command::Pulse:
            if (read_number(parsed, motor_profile::kPulseMs, "ms", number)) {
                start_motor(number);
            }
            break;
        case Command::StartDuty:
            set_start_duty(parsed);
            break;
        case Command::EndDuty:
            set_end_duty(parsed);
            break;
        case Command::Ramp:
            if (read_number(parsed, motor_profile::kRampMs, "ms", settings.ramp_ms)) {
                print_settings();
            }
            break;
        case Command::Freq:
            if (read_number(parsed, motor_profile::kPwmFreqHz, "Hz", settings.freq_hz)) {
                print_settings();
            }
            break;
        case Command::Limit:
            if (read_number(parsed, motor_profile::kRunLimitS, "s", settings.run_limit_s)) {
                print_settings();
            }
            break;
        case Command::Dir:
            set_direction(parsed);
            break;
        case Command::SoftPulse:
            set_soft_pulses(parsed);
            break;
        case Command::StopMode:
            set_stop_mode(parsed);
            break;
        case Command::StopTime:
            if (read_number(parsed, motor_profile::kStopMs, "ms", settings.stop_ms)) {
                print_settings();
            }
            break;
        case Command::Defaults:
            if (has_no_argument(parsed)) {
                settings = Settings{};
                print_settings();
            }
            break;
        case Command::Dfu:
            if (has_no_argument(parsed)) {
                reboot_into_dfu();
            }
            break;
        case Command::Unknown:
            Serial.println("unknown command; `help` lists the commands");
            break;
    }
}

void finish_line() {
    Serial.println();
    if (line_too_long) {
        Serial.println("line too long, ignored");
    } else {
        line[line_length] = '\0';
        execute(command_parser::parse(line));
    }
    line_length = 0;
    line_too_long = false;
}

void read_input() {
    while (Serial.available() > 0) {
        const char c = static_cast<char>(Serial.read());

        // Any input stops a running motor before it is looked at
        if (motor_drive::is_running()) {
            motor_drive::stop(StopReason::Console);
            Serial.println();
            print_motor_events();
        }

        const bool second_half_of_crlf = c == '\n' && previous_char == '\r';
        previous_char = c;
        if (c == '\r' || c == '\n') {
            if (!second_half_of_crlf) {
                finish_line();
            }
        } else if (c == '\b' || c == 0x7F) {
            if (line_length > 0) {
                --line_length;
                Serial.print("\b \b");
            }
        } else if (c >= ' ' && c < 0x7F) {
            if (line_length < kLineSize - 1) {
                line[line_length++] = c;
                Serial.write(c);  // echo
            } else {
                line_too_long = true;
            }
        }
    }
}

}  // namespace

void begin(const char* motor_fault, bool watchdog_reset) {
    fault = motor_fault;
    reset_by_watchdog = watchdog_reset;
    Serial.begin(115200);  // USB CDC: the baud rate has no effect
}

void poll() {
    // Output only reaches a terminal that asserts DTR; greet it once it has opened the port
    const bool terminal_open = Serial.dtr();
    if (terminal_open && !terminal_was_open) {
        terminal_opened_ms = millis();
        greeting_pending = true;
        line_length = 0;  // whatever an earlier terminal left unfinished
        line_too_long = false;
    }
    terminal_was_open = terminal_open;
    if (!terminal_open) {
        greeting_pending = false;
    }

    read_input();
    print_motor_events();

    if (greeting_pending && millis() - terminal_opened_ms >= kGreetingDelayMs) {
        greeting_pending = false;
        if (line_length == 0) {  // not in the middle of a typed command
            Serial.println();
            print_status();
        }
    }
}

void start_run() {
    start_motor(0);
}

}  // namespace console
