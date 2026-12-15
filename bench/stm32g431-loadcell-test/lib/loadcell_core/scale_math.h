#pragma once
#include <cstdint>

// Arithmetic of the load cell test. No hardware access, so the host tests cover
// it (pio test -e native).
namespace scale_math {

constexpr double kCapacityG = 1000.0;  // Mavin NA6, 1 kg

// Smaller changes are no calibration weight (HW_LOADCELL_CAL_MIN_ADC_VALUE in the grinder firmware)
constexpr double kMinCalibrationCounts = 1000.0;

// The HX711's 24-bit two's complement reading as a signed number.
int32_t decode_24bit(uint32_t raw);

// The reading is at the end of the ADC's range: the input voltage is outside it.
bool is_saturated(int32_t counts);

// Bridge output per volt of excitation. Independent of the supply voltage,
// because the HX711 feeds the cell and its own reference from the same AVDD.
double to_mv_per_v(double counts);

// The rated output from the cell's datasheet (1.0, 1.5 or 2.0 mV/V, each +-10 %)
// that fits this output at full load, or 0 if none does. The sign is ignored.
double matching_rated_output(double mv_per_v);

class SampleStats {
public:
    void reset() { *this = SampleStats{}; }
    void add(int32_t counts);

    uint32_t count() const { return count_; }
    double mean() const;
    double std_dev() const;  // sample standard deviation, as the grinder's settling check
    int32_t spread() const { return max_ - min_; }  // highest minus lowest reading

private:
    uint32_t count_ = 0;
    int32_t first_ = 0;  // sums are relative to it, which keeps the squares small
    int32_t min_ = 0;
    int32_t max_ = 0;
    int64_t sum_ = 0;
    int64_t sum_of_squares_ = 0;
};

struct Calibration {
    bool has_zero = false;
    bool has_factor = false;
    double zero_counts = 0;
    double counts_per_gram = 0;  // same definition as the grinder's calibration factor

    bool is_complete() const { return has_zero && has_factor; }
    void set_zero(double counts);

    // Takes the factor from a reading with a known weight. False, and nothing
    // changed, without a zero or if the reading barely differs from it.
    bool set_known_weight(double counts, double grams);

    double grams(double counts) const;

    // Everything on the cell, the platform included: the zero does not count.
    // The cell's own zero balance makes this uncertain by up to 2 % of the capacity.
    double total_load_g(double counts) const;
    bool is_overloaded(double counts) const;
};

}  // namespace scale_math
