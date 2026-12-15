#include "console.h"

#include <Arduino.h>

#include <cmath>

#include "command_parser.h"
#include "hx711.h"
#include "rom_bootloader.h"
#include "scale_math.h"

namespace console {
namespace {

using command_parser::Arg;
using command_parser::Command;
using command_parser::Parsed;
using hx711::Signal;
using scale_math::Calibration;
using scale_math::SampleStats;

constexpr size_t kLineSize = 48;

// A terminal program asserts DTR when it opens the port, but needs a moment to
// switch the port to raw mode. Text sent before that is echoed back by the host
// and would arrive here as input.
constexpr uint32_t kGreetingDelayMs = 300;

constexpr uint32_t kLiveIntervalMs = 300;
constexpr uint32_t kRestMs = 500;  // before a measurement: the weight or the KEY was just touched
constexpr uint32_t kMeasureMs = 2000;
constexpr uint32_t kNoiseMs = 10000;
constexpr uint32_t kMinReadings = 10;

// Readings further apart than this: something moved. About 0.25 to 0.5 g with a 1 kg cell.
constexpr int32_t kMaxSpreadCounts = 1000;

constexpr double kMinCalibrationG = 10;
constexpr double kMinFactor = 100;  // counts per gram, either sign
constexpr double kMaxFactor = 100000;

constexpr double kGrinderSettlingLimitG = 0.010;  // GRIND_SCALE_SETTLING_TOLERANCE_G
constexpr double kMaxGrinderSps = 40;             // the grinder firmware refuses faster HX711 boards
constexpr double kAccuracyG = scale_math::kCapacityG * 0.0002;  // datasheet: 0.02 % of the capacity

constexpr char kHelp[] =
    "commands (any input ends `live` or a measurement):\r\n"
    "  status             wiring check, zero and factor\r\n"
    "  tare               set the zero (also: KEY button)\r\n"
    "  cal <g>            calibrate with a known weight, 10-1000 g\r\n"
    "  live               running weight display\r\n"
    "  check <g>          compare a known weight, 0-1000 g (0 = return to zero)\r\n"
    "  noise              spread over 10 s against the grinder's limit\r\n"
    "  factor <counts/g>  use a known calibration factor\r\n"
    "  dfu                reboot into the USB bootloader for flashing\r\n";

enum class Activity : uint8_t { Idle, Live, Tare, Calibrate, Check, Noise };

Calibration calibration;
Activity activity = Activity::Idle;
bool live_after_tare = false;  // KEY was pressed during `live`
SampleStats stats;             // readings of the measurement or of the next `live` update
bool saturated = false;        // one of them was at the end of the ADC's range
double known_weight_g = 0;     // of `cal` and `check`
uint32_t started_ms = 0;       // of the measurement or the `live` update
int32_t last_counts = 0;

bool watchdog_running = false;
bool reset_by_watchdog = false;
bool terminal_was_open = false;
bool greeting_pending = false;
uint32_t terminal_opened_ms = 0;

char line[kLineSize];
size_t line_length = 0;
bool line_too_long = false;
char previous_char = 0;

void start(Activity next) {
    activity = next;
    stats.reset();
    saturated = false;
    started_ms = millis();
}

bool is_measuring() {
    return activity != Activity::Idle && activity != Activity::Live;
}

uint32_t measure_ms() {
    return activity == Activity::Noise ? kNoiseMs : kMeasureMs;
}

// Explains why there are no readings. False if the HX711 answers.
bool print_signal_error() {
    switch (hx711::signal()) {
        case Signal::NoData:
            Serial.println("ERROR: no data, DT stays high. Check VCC to 3V3, GND, DT to B11, SCK to B10");
            return true;
        case Signal::StuckLow:
            Serial.println("ERROR: DT stays low. SCK does not reach the HX711 (B10), or DT (B11) is shorted to GND");
            return true;
        case Signal::Ok:
            break;
    }
    return false;
}

void print_saturated() {
    Serial.println("ERROR: input out of range. A load cell wire is open or swapped:");
    Serial.println("       red E+, black E-, white A-, green A+");
}

void print_overload(double counts) {
    if (calibration.is_overloaded(counts)) {
        Serial.printf("WARNING: about %.0f g on the cell with everything mounted on it, rated %.0f g\r\n",
                      std::fabs(calibration.total_load_g(counts)), scale_math::kCapacityG);
    }
}

void print_factor() {
    const double output = scale_math::to_mv_per_v(calibration.counts_per_gram * scale_math::kCapacityG);
    Serial.printf("factor: %.2f counts/g = %.3f mV/V at %.0f g\r\n", calibration.counts_per_gram, output,
                  scale_math::kCapacityG);
    const double rated = scale_math::matching_rated_output(output);
    if (rated > 0) {
        Serial.printf("        fits the datasheet's %.1f mV/V version\r\n", rated);
    } else {
        Serial.println("        fits none of the datasheet's versions (1.0, 1.5, 2.0 mV/V, each +-10 %):");
        Serial.println("        check the weight, the cell's capacity, and that nothing touches the cell");
    }
    if (output < 0) {
        Serial.println("        negative: A+ and A- are swapped or the cell is upside down; weighing still works");
    }
}

void print_status() {
    Serial.printf("G431 load cell test (HX711, %.0f g cell)\r\n", scale_math::kCapacityG);
    if (!watchdog_running) {
        Serial.println("NOTE: the watchdog did not start");
    }
    if (reset_by_watchdog) {
        Serial.println("NOTE: the last reset came from the watchdog");
    }
    if (!print_signal_error()) {
        const double sps = hx711::samples_per_second();
        Serial.printf("HX711:  answers, %.1f readings/s\r\n", sps);
        if (sps > kMaxGrinderSps) {
            Serial.println("        too fast for the grinder firmware: tie the board's RATE pin to GND");
        }
        Serial.printf("now:    %ld counts = %.4f mV/V (bare, unloaded cell: within +-0.0200)\r\n",
                      static_cast<long>(last_counts), scale_math::to_mv_per_v(last_counts));
        if (scale_math::is_saturated(last_counts)) {
            print_saturated();
        } else {
            print_overload(last_counts);
        }
    }
    if (calibration.has_zero) {
        Serial.printf("zero:   %.0f counts\r\n", calibration.zero_counts);
    } else {
        Serial.println("zero:   not set, use `tare`");
    }
    if (calibration.has_factor) {
        print_factor();
    } else {
        Serial.println("factor: not set, use `tare`, then `cal <g>`");
    }
    Serial.println("`help` lists the commands");
}

// Overwrites its own line, like a scale's display. No cursor codes: some serial
// monitors filter them.
void print_live() {
    const double counts = stats.mean();
    Serial.print("\r");
    if (calibration.is_complete()) {
        Serial.printf("%10.2f g  ", calibration.grams(counts));
    }
    Serial.printf("%10.0f counts  %8.4f mV/V  ", counts, scale_math::to_mv_per_v(counts));
    const char* note = "            ";  // as wide as the others, to overwrite them
    if (saturated) {
        note = "OUT OF RANGE";
    } else if (calibration.is_overloaded(counts)) {
        note = "OVERLOAD    ";
    }
    Serial.print(note);
}

void finish_tare() {
    calibration.set_zero(stats.mean());
    Serial.printf("zero:   %.0f counts = %.4f mV/V\r\n", calibration.zero_counts,
                  scale_math::to_mv_per_v(calibration.zero_counts));
}

void finish_calibration() {
    if (!calibration.set_known_weight(stats.mean(), known_weight_g)) {
        Serial.printf("ERROR: the reading changed by only %.0f counts since `tare`. Is the weight on the scale?\r\n",
                      stats.mean() - calibration.zero_counts);
        return;
    }
    print_factor();
}

void finish_check() {
    const double measured = calibration.grams(stats.mean());
    const double error = measured - known_weight_g;
    Serial.printf("expected %.3f g, measured %.3f g, error %+.3f g", known_weight_g, measured, error);
    if (known_weight_g > 0) {
        Serial.printf(" (%+.3f %%)", error / known_weight_g * 100);
    }
    Serial.printf("\r\n%s the datasheet's 0.02 %% of the capacity (%.1f g)\r\n",
                  std::fabs(error) <= kAccuracyG ? "OK: within" : "NOT OK: more than", kAccuracyG);
}

void finish_noise() {
    Serial.printf("%lu readings: standard deviation %.1f counts, highest - lowest %ld counts\r\n",
                  static_cast<unsigned long>(stats.count()), stats.std_dev(), static_cast<long>(stats.spread()));
    if (!calibration.has_factor) {
        Serial.println("calibrate first (`tare`, `cal <g>`) to get grams and a verdict");
        return;
    }
    const double counts_per_gram = std::fabs(calibration.counts_per_gram);
    const double std_dev_g = stats.std_dev() / counts_per_gram;
    Serial.printf("= %.4f g, highest - lowest %.3f g\r\n", std_dev_g, stats.spread() / counts_per_gram);
    if (std_dev_g <= kGrinderSettlingLimitG) {
        Serial.printf("OK: within the grinder's settling limit of %.3f g\r\n", kGrinderSettlingLimitG);
    } else {
        Serial.printf("NOT OK: above the grinder's settling limit of %.3f g, it would settle late or time out\r\n",
                      kGrinderSettlingLimitG);
    }
}

void finish_measurement() {
    const Activity finished = activity;
    activity = Activity::Idle;
    if (stats.count() < kMinReadings) {
        Serial.printf("ERROR: only %lu readings, nothing changed\r\n", static_cast<unsigned long>(stats.count()));
        return;
    }
    if (saturated) {
        print_saturated();
        return;
    }
    if (finished != Activity::Noise && stats.spread() > kMaxSpreadCounts) {
        Serial.printf("ERROR: not at rest, the readings differ by %ld counts (limit %ld). Nothing changed, try again\r\n",
                      static_cast<long>(stats.spread()), static_cast<long>(kMaxSpreadCounts));
        return;
    }
    switch (finished) {
        case Activity::Tare: finish_tare(); break;
        case Activity::Calibrate: finish_calibration(); break;
        case Activity::Check: finish_check(); break;
        case Activity::Noise: finish_noise(); break;
        default: break;
    }
    print_overload(stats.mean());
}

void run_activity() {
    if (activity == Activity::Idle) {
        return;
    }
    if (hx711::signal() != Signal::Ok) {
        activity = Activity::Idle;
        live_after_tare = false;
        Serial.println();
        print_signal_error();
        return;
    }
    const uint32_t elapsed = millis() - started_ms;
    if (activity == Activity::Live) {
        if (elapsed >= kLiveIntervalMs && stats.count() > 0) {
            print_live();
            start(Activity::Live);
        }
    } else if (elapsed >= kRestMs + measure_ms()) {
        finish_measurement();
        if (live_after_tare) {
            live_after_tare = false;
            start(Activity::Live);
        }
    }
}

void cancel_activity() {
    if (is_measuring()) {
        Serial.print("cancelled");
    }
    Serial.println();
    activity = Activity::Idle;
    live_after_tare = false;
}

void start_measurement(Activity next) {
    if (print_signal_error()) {
        return;
    }
    start(next);
    Serial.printf("measuring for %lu s, do not touch the scale\r\n", static_cast<unsigned long>(measure_ms() / 1000));
}

bool has_no_argument(const Parsed& parsed) {
    if (parsed.arg == Arg::None) {
        return true;
    }
    Serial.println("this command takes no argument");
    return false;
}

// Stores the command's weight if it is inside the range; explains otherwise.
bool read_weight(const Parsed& parsed, double min_g) {
    if (parsed.arg != Arg::Number || parsed.number < min_g || parsed.number > scale_math::kCapacityG) {
        Serial.printf("needs a weight from %.0f to %.0f (g), for example 199.98\r\n", min_g, scale_math::kCapacityG);
        return false;
    }
    known_weight_g = parsed.number;
    return true;
}

void start_calibration(const Parsed& parsed) {
    if (!read_weight(parsed, kMinCalibrationG)) {
        return;
    }
    if (!calibration.has_zero) {
        Serial.println("take the weight off and `tare` first");
        return;
    }
    start_measurement(Activity::Calibrate);
}

void start_check(const Parsed& parsed) {
    if (!read_weight(parsed, 0)) {
        return;
    }
    if (!calibration.is_complete()) {
        Serial.println("`tare` and `cal <g>` first");
        return;
    }
    start_measurement(Activity::Check);
}

void set_factor(const Parsed& parsed) {
    const double size = std::fabs(parsed.number);
    if (parsed.arg != Arg::Number || size < kMinFactor || size > kMaxFactor) {
        Serial.printf("needs a number from %.0f to %.0f (counts per gram), or the same negative\r\n", kMinFactor,
                      kMaxFactor);
        return;
    }
    calibration.counts_per_gram = parsed.number;
    calibration.has_factor = true;
    print_factor();
}

void reboot_into_dfu() {
    Serial.println("rebooting into the USB bootloader (0483:df11); flash with: pio run -t upload");
    Serial.flush();
    delay(100);  // let the host fetch the line before USB goes away
    rom_bootloader::reboot_into_dfu();
}

void execute(const Parsed& parsed) {
    switch (parsed.command) {
        case Command::None:
            break;
        case Command::Help:
            Serial.print(kHelp);
            break;
        case Command::Status:
            print_status();
            break;
        case Command::Tare:
            if (has_no_argument(parsed)) {
                start_measurement(Activity::Tare);
            }
            break;
        case Command::Calibrate:
            start_calibration(parsed);
            break;
        case Command::Check:
            start_check(parsed);
            break;
        case Command::Live:
            if (has_no_argument(parsed) && !print_signal_error()) {
                start(Activity::Live);
            }
            break;
        case Command::Noise:
            if (has_no_argument(parsed)) {
                start_measurement(Activity::Noise);
            }
            break;
        case Command::Factor:
            set_factor(parsed);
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
        const bool second_half_of_crlf = c == '\n' && previous_char == '\r';
        previous_char = c;
        if (second_half_of_crlf) {
            continue;  // must not end what the command just started
        }
        if (activity != Activity::Idle) {
            cancel_activity();
        }
        if (c == '\r' || c == '\n') {
            finish_line();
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

void begin(bool watchdog_ok, bool watchdog_reset) {
    watchdog_running = watchdog_ok;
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
        activity = Activity::Idle;
        live_after_tare = false;
    }
    terminal_was_open = terminal_open;
    if (!terminal_open) {
        greeting_pending = false;
    }

    read_input();
    run_activity();

    if (greeting_pending && millis() - terminal_opened_ms >= kGreetingDelayMs) {
        greeting_pending = false;
        if (line_length == 0 && activity == Activity::Idle) {  // not in the middle of a command
            Serial.println();
            print_status();
        }
    }
}

void on_reading(int32_t counts) {
    last_counts = counts;
    if (activity == Activity::Idle || (is_measuring() && millis() - started_ms < kRestMs)) {
        return;
    }
    stats.add(counts);
    saturated = saturated || scale_math::is_saturated(counts);
}

void on_key() {
    if (is_measuring()) {
        return;
    }
    const bool was_live = activity == Activity::Live;
    Serial.println();
    start_measurement(Activity::Tare);
    live_after_tare = was_live && activity == Activity::Tare;
}

}  // namespace console
