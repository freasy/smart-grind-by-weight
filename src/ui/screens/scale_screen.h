#pragma once
#include <lvgl.h>
#include <cstdint>
#include "../../config/constants.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include "../controllers/calibration_flow.h"

// What a touch on the Scale page hit (ScaleScreen::control_of).
enum class ScaleControl {
    NONE,    // no control, or a greyed one (TARE while calibrating, the action before it can run)
    BACK,    // "< Settings"
    TARE,
    START,   // right side at rest: starts a calibration
    CANCEL,  // steps 1-3: ends the calibration
    ACTION,  // the step's action: "Tare & next", "Calibrate", "Next", "Finish"
    MINUS,   // known weight (step 2)
    PLUS,
    KNOWN_WEIGHT,  // the number between them: opens the number pad
};

// Landscape Scale page of the big display (800x480): the scale on the left,
// its calibration on the right, at rest or running in place.
//
//   < Settings   Scale                                              (icons)
//   LIVE WEIGHT          | (v) Empty - (2) Known weight - (3) Settle - (4) Done
//   18.4g                | Place a known weight on the scale and set its value.
//   [       TARE       ] | [ - ]        KNOWN WEIGHT 100.0g        [ + ]
//   Calibrated       Yes |               Reading 7412330
//   Noise 0.0120 g • OK  |
//   Raw ADC      7340049 |
//   Factor       -412.73 | [ Cancel ]   [        Calibrate        ]
//
// At rest the right side shows "Calibrate the scale", two lines of
// explanation and a large Start button where the action row sits.
//
// Pure view: the page exists only while it is shown (create / destroy);
// ScaleUIController fills it and reacts to input. Both right panels and every
// step's controls are built once with the page; show_rest() / show_step() only
// hide and show them, so they allocate nothing and are safe inside the page's
// own events. It is built from the landscape page blocks (landscape_page.h:
// constant styles, fixed texts not copied, one event registration, nothing
// scrolls) and its own styles (scale_screen_styles.h). Every setter leaves an
// unchanged value alone (no copy, no redraw).
//
// Input: one LVGL event registration on the page root; every control passes
// its input up to it (event bubbling). `on_event` gets the input codes of
// landscape_page::forward_input (CLICKED, SHORT_CLICKED, LONG_PRESSED,
// RELEASED, PRESS_LOST; VALUE_CHANGED too, which no control here sends) with
// `user_data` as event user data; control_of(lv_event_get_target_obj(e))
// tells what was hit.
// - / + step on SHORT_CLICKED (a hold sends LONG_PRESSED, then RELEASED or
// PRESS_LOST), everything else on CLICKED. Never call destroy() inside that
// event: it deletes the object the event is running on. Defer it
// (lv_async_call), as the other landscape controllers do.
class ScaleScreen {
public:
    // One dot in the step bar per CalibrationStep, EMPTY to COMPLETE.
    static constexpr int kStepCount = static_cast<int>(CalibrationStep::COMPLETE) + 1;

    // Builds the page on the active screen, behind the boot-time screens (all
    // hidden while it shows), so the status icons and dialogs stay on top. It
    // starts at rest; the values stay empty until their setters run.
    void create(lv_event_cb_t on_event, void* user_data);
    // Deletes the page. Safe before create() and when called twice.
    void destroy();
    bool is_created() const { return widgets_.root != nullptr; }
    // Where the number pad opens.
    lv_obj_t* root() const { return widgets_.root; }

    // The control `target` belongs to; NONE for anything else and for greyed controls.
    ScaleControl control_of(lv_obj_t* target) const;

    // ---- Left: the scale ----
    // Display weight in grams.
    void set_weight(float g);
    // Health rows: Calibrated Yes (green) / No (orange); Noise "<std dev> g • OK"
    // (green) or "• Noisy" (orange), "--" for a NaN std dev; Raw ADC; Factor
    // with two decimals.
    void set_health(bool calibrated, float std_dev_g, bool noise_ok, int32_t raw_adc, float factor);
    // TARE greyed (no input) while a calibration runs.
    void set_tare_enabled(bool enabled);

    // ---- Right: the calibration ----
    void show_rest();
    // The running calibration at `step`: step bar (done steps ticked green, the
    // current one red), instruction, the step's controls, Cancel (not in
    // COMPLETE) and the action, greyed without `action_enabled`. The step's
    // values keep what their setters last wrote (also from an earlier run):
    // set them when a step shows.
    void show_step(CalibrationStep step, bool action_enabled);
    // Step WEIGHT: the known weight between - and +, and the raw ADC below.
    void set_known_weight(float g);
    void set_reading(int32_t raw);
    // Step NOISE_CHECK, as the portrait screen shows it: "Checking...",
    // "Stable (<seconds_left>s)", "OK" (green), "Too noisy" (red while waiting,
    // orange once passed anyway), and "Std dev <g>" ("--" for NaN).
    void set_noise(NoiseStatus status, unsigned seconds_left, float std_dev_g);
    // Step COMPLETE: the weight measured with the new factor.
    void set_done_weight(float g);
    // The back button reads "< Home" (the boot entrance leaves for the main screen)
    // or "< Settings". Fixed texts, not copied.
    void set_back_to_home(bool home);

private:
    // Every object of the page; destroy() resets them all at once.
    struct Widgets {
        lv_obj_t* root = nullptr;
        lv_obj_t* back_button = nullptr;
        // Left
        lv_obj_t* weight = nullptr;
        lv_obj_t* tare_button = nullptr;
        lv_obj_t* calibrated_value = nullptr;
        lv_obj_t* noise_value = nullptr;
        lv_obj_t* raw_adc_value = nullptr;
        lv_obj_t* factor_value = nullptr;
        // Right, at rest
        lv_obj_t* rest_panel = nullptr;
        lv_obj_t* start_button = nullptr;
        // Right, running
        lv_obj_t* run_panel = nullptr;
        lv_obj_t* step_dots[kStepCount] = {};
        lv_obj_t* step_names[kStepCount] = {};
        lv_obj_t* instruction = nullptr;
        lv_obj_t* known_weight_stepper = nullptr;
        lv_obj_t* minus_button = nullptr;
        lv_obj_t* known_weight = nullptr;
        lv_obj_t* plus_button = nullptr;
        lv_obj_t* reading = nullptr;
        lv_obj_t* noise_card = nullptr;
        lv_obj_t* noise_status = nullptr;
        lv_obj_t* noise_detail = nullptr;
        lv_obj_t* done_card = nullptr;
        lv_obj_t* done_weight = nullptr;
        lv_obj_t* cancel_button = nullptr;
        lv_obj_t* action_button = nullptr;
        lv_obj_t* action_label = nullptr;
    };

    void create_top_bar(lv_obj_t* parent);
    void create_scale_column(lv_obj_t* parent);
    // One health row: `name` left; returns the value label on the right.
    lv_obj_t* create_health_row(lv_obj_t* parent, const char* name);
    void create_rest_panel(lv_obj_t* parent);
    void create_run_panel(lv_obj_t* parent);
    void create_step_bar(lv_obj_t* parent);
    void create_known_weight(lv_obj_t* parent);
    void create_noise_card(lv_obj_t* parent);
    void create_done_card(lv_obj_t* parent);
    void create_action_row(lv_obj_t* parent);

    // Shows the rest panel or the running one (the other one hides).
    void show_running(bool running);
    // The step bar, instruction, controls and buttons of `step`.
    void apply_step(CalibrationStep step);

    // The page's one event callback (on the root): passes the input codes on to
    // on_event_ (landscape_page::forward_input).
    static void on_root_event(lv_event_t* e);

    lv_event_cb_t on_event_ = nullptr;
    Widgets widgets_{};
    bool running_shown_ = false;
    bool reading_shown_ = false;  // set_reading() has shown shown_reading_
    int32_t shown_reading_ = 0;
    int shown_step_ = -1;  // the step apply_step() last laid out; -1: none yet
};

#endif  // HW_DISPLAY_NATIVE_LAYOUT
