#include "scale_math.h"

#include <cmath>
#include <initializer_list>

namespace scale_math {
namespace {

constexpr int32_t kMaxCounts = 8388607;   // 0x7FFFFF
constexpr int32_t kMinCounts = -8388608;  // 0x800000

// HX711 at gain 128: full scale is +-0.5 * AVDD / 128
constexpr double kFullScaleMvPerV = 0.5 / 128 * 1000;

}  // namespace

int32_t decode_24bit(uint32_t raw) {
    return static_cast<int32_t>((raw & 0xFFFFFF) ^ 0x800000) - 0x800000;
}

bool is_saturated(int32_t counts) {
    return counts >= kMaxCounts || counts <= kMinCounts;
}

double to_mv_per_v(double counts) {
    return counts * kFullScaleMvPerV / -static_cast<double>(kMinCounts);
}

double matching_rated_output(double mv_per_v) {
    constexpr double kTolerance = 0.10;
    for (const double rated : {1.0, 1.5, 2.0}) {
        if (std::fabs(std::fabs(mv_per_v) - rated) <= rated * kTolerance) {
            return rated;
        }
    }
    return 0;
}

void SampleStats::add(int32_t counts) {
    if (count_ == 0) {
        first_ = min_ = max_ = counts;
    }
    if (counts < min_) {
        min_ = counts;
    }
    if (counts > max_) {
        max_ = counts;
    }
    const int64_t offset = static_cast<int64_t>(counts) - first_;
    sum_ += offset;
    sum_of_squares_ += offset * offset;
    ++count_;
}

double SampleStats::mean() const {
    return count_ == 0 ? 0 : first_ + static_cast<double>(sum_) / count_;
}

double SampleStats::std_dev() const {
    if (count_ < 2) {
        return 0;
    }
    const double sum = static_cast<double>(sum_);
    const double variance = (static_cast<double>(sum_of_squares_) - sum * sum / count_) / (count_ - 1);
    return variance > 0 ? std::sqrt(variance) : 0;
}

void Calibration::set_zero(double counts) {
    zero_counts = counts;
    has_zero = true;
}

bool Calibration::set_known_weight(double counts, double known_grams) {
    const double change = counts - zero_counts;
    if (!has_zero || known_grams <= 0 || std::fabs(change) < kMinCalibrationCounts) {
        return false;
    }
    counts_per_gram = change / known_grams;
    has_factor = true;
    return true;
}

double Calibration::grams(double counts) const {
    return has_factor ? (counts - zero_counts) / counts_per_gram : 0;
}

double Calibration::total_load_g(double counts) const {
    return has_factor ? counts / counts_per_gram : 0;
}

bool Calibration::is_overloaded(double counts) const {
    return std::fabs(total_load_g(counts)) > kCapacityG;
}

}  // namespace scale_math
