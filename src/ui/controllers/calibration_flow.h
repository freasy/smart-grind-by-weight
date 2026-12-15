#pragma once
#include <cstdint>
#include <limits>

class UIManager;
class WeightSensor;

// The calibration steps, in order.
enum class CalibrationStep {
    EMPTY,        // scale empty: tare, remember the baseline ADC
    WEIGHT,       // known weight on the scale: set its value, calibrate
    NOISE_CHECK,  // hands off until the scale is quiet (or 15 s passed)
    COMPLETE,     // done: shows the measured weight
};

// What the noise check (CalibrationStep::NOISE_CHECK) reports.
enum class NoiseStatus {
    CHECKING,           // the first 3 s of the step
    STABLE_COUNTDOWN,   // quiet; passes after stable_seconds_left()
    OK,                 // quiet for 5 s: passed
    TOO_NOISY_WAITING,  // noisy; the countdown starts again once it is quiet
    TOO_NOISY_FORCED,   // still not passed after 15 s: passed anyway
};

// The load-cell calibration without widgets, shared by the calibration
// screens: the step, the baseline ADC and weight detection, the known weight,
// the noise check timing, the sustained-noise diagnostic reset and the calls
// UIOperations::execute_tare / execute_calibration / WeightSensor::set_calibrated.
// Owned by UIManager, which calls update() every UI cycle; the screen showing
// it reads the getters and redraws when revision() moved.
//
// Tare and calibration complete later (the blocking overlay's timer). Each
// completion belongs to the run it was started in: after cancel() or a new
// start() it is ignored. A completion that applies asks UIManager to redraw
// the screen at once (UIManager::on_calibration_flow_changed), so the step
// changes in the frame the overlay closes.
class CalibrationFlow {
public:
    explicit CalibrationFlow(UIManager* manager);

    // Starts a run at CalibrationStep::EMPTY (a running one starts over).
    void start(float known_weight_g);
    // Ends the run without further steps. A run that calibrated (NOISE_CHECK) but
    // did not finish gets the earlier factor and known weight back, also when the
    // calibration completes after the cancel; the calibrated flag is only set by
    // NOISE_CHECK's action.
    void cancel();
    // The current step's action, ignored while action_enabled() is false:
    // EMPTY tare & next, WEIGHT calibrate, NOISE_CHECK next (sets the
    // calibrated flag), COMPLETE finish (ends the run).
    void confirm();
    // Changes the known weight by signed_steps * USER_FINE_WEIGHT_ADJUSTMENT_G,
    // one step at a time, each clamped by ProfileController::clamp_weight.
    void adjust_weight(int signed_steps);
    // Sets the known weight (typed), clamped the same way.
    void set_known_weight(float weight_g);
    // Every UI cycle: live values, weight detection, noise check and the
    // sustained-noise diagnostic reset. Nothing while not running.
    void update();

    // From start() until Finish or Cancel (steps EMPTY to COMPLETE).
    bool running() const { return running_; }
    CalibrationStep step() const { return step_; }
    float known_weight() const { return known_weight_g_; }
    // Raw ADC reading (steps EMPTY and WEIGHT).
    int32_t live_reading() const { return live_reading_; }
    // Weight in grams with the new factor (step COMPLETE).
    float display_weight() const { return display_weight_g_; }
    // Whether confirm() does something now (the action button shows).
    bool action_enabled() const;
    NoiseStatus noise_status() const { return noise_status_; }
    // Seconds until the noise check passes (NoiseStatus::STABLE_COUNTDOWN).
    unsigned stable_seconds_left() const { return stable_seconds_left_; }
    // Standard deviation in grams (step NOISE_CHECK); NaN before the first sample.
    float noise_std_dev() const { return noise_std_dev_g_; }
    // Increments on every change a screen shows.
    uint32_t revision() const { return revision_; }

private:
    static constexpr float kNoStdDev = std::numeric_limits<float>::quiet_NaN();

    WeightSensor* weight_sensor() const;
    bool is_current_run(uint32_t run) const { return running_ && run == run_; }
    void mark_changed() { ++revision_; }

    void enter_step(CalibrationStep step);
    void begin_tare();
    void begin_calibration();
    // The calibration `run` started: put its snapshot back if the run is gone or
    // was left before Finish.
    void restore_calibration_snapshot();
    void complete();
    void end_run();

    void reset_sustained_noise_diagnostic();
    void update_weight_detection();
    void update_noise_check(WeightSensor& sensor);
    bool noise_check_passed() const;

    void set_live_reading(int32_t raw);
    void set_display_weight(float weight_g);
    void set_noise_std_dev(float std_dev_g);
    void set_noise_status(NoiseStatus status, unsigned seconds_left);

    UIManager* ui_manager_;
    uint32_t run_ = 0;       // the current run; start() begins a new one
    uint32_t revision_ = 0;
    bool running_ = false;
    CalibrationStep step_ = CalibrationStep::EMPTY;

    // The calibration before the WEIGHT step's Calibrate (what calibrate() overwrites).
    struct CalibrationSnapshot {
        bool valid = false;
        uint32_t run = 0;
        float factor = 0.0f;
        float known_weight_g = 0.0f;
    };
    CalibrationSnapshot snapshot_;

    float known_weight_g_ = 0.0f;
    int32_t baseline_adc_ = 0;   // raw ADC right after the tare (EMPTY)
    int32_t live_reading_ = 0;
    float display_weight_g_ = 0.0f;
    bool weight_detected_ = false;

    unsigned long noise_step_enter_ms_ = 0;
    unsigned long noise_ok_since_ms_ = 0;  // 0: not quiet (yet)
    NoiseStatus noise_status_ = NoiseStatus::CHECKING;
    unsigned stable_seconds_left_ = 0;
    float noise_std_dev_g_ = kNoStdDev;
};
