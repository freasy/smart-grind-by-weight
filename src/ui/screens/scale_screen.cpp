#include "scale_screen.h"

#if HW_DISPLAY_NATIVE_LAYOUT
#include <cmath>
#include <cstdio>
#include "landscape_page.h"
#include "scale_screen_styles.h"

namespace page = landscape_page;
namespace style = scale_style;
using landscape_page::create_container;
using landscape_page::create_label;
using landscape_page::create_page_button;
using landscape_page::set_label_text_if_changed;
using landscape_page::set_static_text_if_changed;

namespace {
// States that switch a constant style on (no style list change, no redraw when unchanged).
// The back button leads to the Settings menu, or at the boot entrance to the main screen.
constexpr const char* kBackToSettingsText = LV_SYMBOL_LEFT " Settings";

constexpr lv_state_t kStepDoneState = LV_STATE_CHECKED;
constexpr lv_state_t kStepCurrentState = LV_STATE_USER_1;

// Text colours of value labels as states; a label without one shows its own colour.
constexpr lv_state_t kToneNeutral = LV_STATE_DEFAULT;
constexpr lv_state_t kToneStrong = LV_STATE_USER_1;
constexpr lv_state_t kToneGood = LV_STATE_USER_2;
constexpr lv_state_t kToneWarning = LV_STATE_USER_3;
constexpr lv_state_t kToneError = LV_STATE_USER_4;
constexpr lv_state_t kToneStates = static_cast<lv_state_t>(kToneStrong | kToneGood | kToneWarning | kToneError);

// Fixed texts. The fonts have no "…", "—" or "·": plain dots, a colon and "•" instead.
constexpr const char* kYes = "Yes";
constexpr const char* kNo = "No";
constexpr const char* kChecking = "Checking...";
constexpr const char* kNoiseOk = "OK";
constexpr const char* kTooNoisy = "Too noisy";
constexpr const char* kNoStdDev = "Std dev --";
constexpr const char* kDoneMark = LV_SYMBOL_OK;

constexpr const char* kStepNumbers[] = {"1", "2", "3", "4"};
constexpr const char* kStepNames[] = {"Empty", "Known weight", "Settle", "Done"};

// What the running panel shows per CalibrationStep, in step order.
struct StepTexts {
    const char* instruction;
    const char* action;
};
constexpr StepTexts kStepTexts[] = {
    {"Remove all weight from the scale.", "Tare & next"},
    {"Place a known weight on the scale and set its value.", "Calibrate"},
    {"Hands off: let the scale settle.", "Next"},
    {"Calibration complete.", "Finish"},
};
static_assert(sizeof(kStepTexts) / sizeof(kStepTexts[0]) == static_cast<size_t>(CalibrationStep::COMPLETE) + 1,
              "one set of texts per calibration step");
static_assert(sizeof(kStepNames) / sizeof(kStepNames[0]) == sizeof(kStepTexts) / sizeof(kStepTexts[0]),
              "one name per calibration step");

constexpr size_t kValueTextSize = 32;  // "-0.0000 g • Noisy", "Reading -8388608", "Stable (15s)"

void set_grams(lv_obj_t* label, float grams) {
    char text[kValueTextSize];
    std::snprintf(text, sizeof(text), SYS_WEIGHT_DISPLAY_FORMAT, grams);
    set_label_text_if_changed(label, text);
}

// Gives `label` the style of each tone in `tones` (a state mask); set_tone() picks one.
void add_tone_styles(lv_obj_t* label, lv_state_t tones) {
    const struct {
        lv_state_t state;
        const lv_style_t* look;
    } kToneLooks[] = {
        {kToneStrong, &style::kTextStrong},
        {kToneGood, &style::kTextGood},
        {kToneWarning, &style::kTextWarning},
        {kToneError, &style::kTextError},
    };
    for (const auto& tone : kToneLooks) {
        if (tones & tone.state) {
            lv_obj_add_style(label, tone.look, tone.state);
        }
    }
}

// Switches the label to one tone state; a tone it already has changes nothing.
void set_tone(lv_obj_t* label, lv_state_t tone) {
    lv_obj_remove_state(label, static_cast<lv_state_t>(kToneStates & ~tone));
    if (tone != kToneNeutral) {
        lv_obj_add_state(label, tone);
    }
}

bool has_std_dev(float std_dev_g) {
    return !std::isnan(std_dev_g) && std_dev_g >= 0.0f;
}
}  // namespace

void ScaleScreen::create(lv_event_cb_t on_event, void* user_data) {
    destroy();  // a second create() replaces the page
    on_event_ = on_event;

    // The page's one event registration.
    lv_obj_t* root = page::create_root(on_root_event, this, user_data);
    widgets_.root = root;

    create_top_bar(root);
    lv_obj_t* body = create_container(root, style::kBody);
    create_scale_column(body);
    create_rest_panel(body);
    create_run_panel(body);
}

void ScaleScreen::destroy() {
    if (widgets_.root) {
        lv_obj_delete(widgets_.root);
    }
    widgets_ = Widgets{};
    running_shown_ = false;
    shown_step_ = -1;
    reading_shown_ = false;
}

void ScaleScreen::set_back_to_home(bool home) {
    if (is_created()) {
        set_static_text_if_changed(lv_obj_get_child(widgets_.back_button, 0),
                                   home ? LV_SYMBOL_LEFT " Home" : kBackToSettingsText);
    }
}

void ScaleScreen::create_top_bar(lv_obj_t* parent) {
    lv_obj_t* bar = create_container(parent, page::kTopBar);
    widgets_.back_button = create_page_button(bar, kBackToSettingsText, page::kBackButton);
    create_label(bar, "Scale", &page::kTitle);
}

void ScaleScreen::create_scale_column(lv_obj_t* parent) {
    lv_obj_t* column = create_container(parent, style::kScaleColumn);
    create_label(column, "LIVE WEIGHT", &page::kValueCaption);
    widgets_.weight = create_label(column, "", &style::kLiveWeight);
    lv_label_set_long_mode(widgets_.weight, LV_LABEL_LONG_MODE_CLIP);  // one line, always

    widgets_.tare_button = create_page_button(column, "TARE", style::kTareButton);
    lv_obj_add_style(widgets_.tare_button, &page::kUnavailable, LV_STATE_DISABLED);

    widgets_.calibrated_value = create_health_row(column, "Calibrated");
    add_tone_styles(widgets_.calibrated_value, static_cast<lv_state_t>(kToneGood | kToneWarning));
    widgets_.noise_value = create_health_row(column, "Noise");
    add_tone_styles(widgets_.noise_value, static_cast<lv_state_t>(kToneGood | kToneWarning));
    widgets_.raw_adc_value = create_health_row(column, "Raw ADC");
    widgets_.factor_value = create_health_row(column, "Factor");
}

lv_obj_t* ScaleScreen::create_health_row(lv_obj_t* parent, const char* name) {
    lv_obj_t* row = create_container(parent, style::kHealthRow);
    create_label(row, name);  // the page's text look
    return create_label(row, "", &style::kHealthValue);
}

void ScaleScreen::create_rest_panel(lv_obj_t* parent) {
    lv_obj_t* panel = create_container(parent, style::kPanel);
    create_label(panel, "Calibrate the scale", &style::kHeading);
    create_label(panel, "Remove everything, then place a known weight. Takes a minute.", &style::kExplanation);
    create_container(panel, style::kFill);  // pushes Start down to where the action row sits
    widgets_.start_button = create_page_button(panel, "Start", style::kStartButton);
    widgets_.rest_panel = panel;
}

void ScaleScreen::create_run_panel(lv_obj_t* parent) {
    lv_obj_t* panel = create_container(parent, style::kPanel);
    lv_obj_set_hidden(panel, true);  // the page opens at rest
    widgets_.run_panel = panel;

    create_step_bar(panel);
    widgets_.instruction = create_label(panel, "", &style::kInstruction);
    create_known_weight(panel);
    create_noise_card(panel);
    create_done_card(panel);
    create_container(panel, style::kFill);  // pushes the action row down
    create_action_row(panel);
}

void ScaleScreen::create_step_bar(lv_obj_t* parent) {
    static_assert(sizeof(kStepNames) / sizeof(kStepNames[0]) == kStepCount &&
                      sizeof(kStepNumbers) / sizeof(kStepNumbers[0]) == kStepCount,
                  "one dot and one name per calibration step");
    lv_obj_t* bar = create_container(parent, style::kStepBar);
    for (int i = 0; i < kStepCount; ++i) {
        if (i > 0) {
            create_container(bar, style::kStepLine);
        }
        lv_obj_t* dot = create_label(bar, kStepNumbers[i], &style::kStepDot);
        lv_obj_add_style(dot, &style::kStepDotDone, kStepDoneState);
        lv_obj_add_style(dot, &style::kStepDotCurrent, kStepCurrentState);
        lv_obj_t* name = create_label(bar, kStepNames[i], &style::kStepName);
        lv_obj_add_style(name, &style::kStepNameCurrent, kStepCurrentState);
        widgets_.step_dots[i] = dot;
        widgets_.step_names[i] = name;
    }
}

// Step WEIGHT: the stepper [-] KNOWN WEIGHT + value [+], and "Reading ..." below it.
void ScaleScreen::create_known_weight(lv_obj_t* parent) {
    lv_obj_t* stepper = page::create_stepper(parent, "KNOWN WEIGHT", &widgets_.minus_button, &widgets_.known_weight,
                                             &widgets_.plus_button);
    lv_obj_add_style(stepper, &style::kStepperGap, 0);
    widgets_.known_weight_stepper = stepper;

    widgets_.reading = create_label(parent, "", &style::kReading);
}

void ScaleScreen::create_noise_card(lv_obj_t* parent) {
    lv_obj_t* card = create_container(parent, style::kCard);
    widgets_.noise_status = create_label(card, kChecking, &style::kNoiseStatus);
    add_tone_styles(widgets_.noise_status, kToneStates);
    widgets_.noise_detail = create_label(card, kNoStdDev, &style::kNoiseDetail);
    widgets_.noise_card = card;
}

void ScaleScreen::create_done_card(lv_obj_t* parent) {
    lv_obj_t* card = create_container(parent, style::kCard);
    create_label(card, "MEASURED WEIGHT", &page::kValueCaption);
    widgets_.done_weight = create_label(card, "", &page::kValue);
    widgets_.done_card = card;
}

void ScaleScreen::create_action_row(lv_obj_t* parent) {
    lv_obj_t* row = create_container(parent, style::kActionRow);
    widgets_.cancel_button = create_page_button(row, "Cancel", style::kCancelButton);
    widgets_.action_button = create_page_button(row, kStepTexts[0].action, style::kActionButton);
    lv_obj_add_style(widgets_.action_button, &page::kUnavailable, LV_STATE_DISABLED);
    widgets_.action_label = lv_obj_get_child(widgets_.action_button, 0);
}

// ---- Left: the scale ----------------------------------------------------------

void ScaleScreen::set_weight(float g) {
    if (is_created()) {
        set_grams(widgets_.weight, g);
    }
}

void ScaleScreen::set_health(bool calibrated, float std_dev_g, bool noise_ok, int32_t raw_adc, float factor) {
    if (!is_created()) {
        return;
    }
    set_static_text_if_changed(widgets_.calibrated_value, calibrated ? kYes : kNo);
    set_tone(widgets_.calibrated_value, calibrated ? kToneGood : kToneWarning);

    char text[kValueTextSize];
    const char* noise_word = noise_ok ? "OK" : "Noisy";
    if (has_std_dev(std_dev_g)) {
        std::snprintf(text, sizeof(text), "%.4f g " LV_SYMBOL_BULLET " %s", std_dev_g, noise_word);
    } else {
        std::snprintf(text, sizeof(text), "-- " LV_SYMBOL_BULLET " %s", noise_word);
    }
    set_label_text_if_changed(widgets_.noise_value, text);
    set_tone(widgets_.noise_value, noise_ok ? kToneGood : kToneWarning);

    std::snprintf(text, sizeof(text), SYS_RAW_VALUE_FORMAT, static_cast<long>(raw_adc));
    set_label_text_if_changed(widgets_.raw_adc_value, text);

    std::snprintf(text, sizeof(text), "%.2f", factor);
    set_label_text_if_changed(widgets_.factor_value, text);
}

void ScaleScreen::set_tare_enabled(bool enabled) {
    if (is_created()) {
        lv_obj_set_state(widgets_.tare_button, LV_STATE_DISABLED, !enabled);  // disabled: no input events
    }
}

// ---- Right: the calibration -----------------------------------------------------

void ScaleScreen::show_rest() {
    if (is_created()) {
        show_running(false);
    }
}

void ScaleScreen::show_step(CalibrationStep step, bool action_enabled) {
    const int index = static_cast<int>(step);
    if (!is_created() || index < 0 || index >= kStepCount) {
        return;
    }
    show_running(true);
    if (index != shown_step_) {
        apply_step(step);
        shown_step_ = index;
    }
    lv_obj_set_state(widgets_.action_button, LV_STATE_DISABLED, !action_enabled);
}

void ScaleScreen::show_running(bool running) {
    if (running == running_shown_) {
        return;
    }
    lv_obj_set_hidden(widgets_.rest_panel, running);
    lv_obj_set_hidden(widgets_.run_panel, !running);
    running_shown_ = running;
}

void ScaleScreen::apply_step(CalibrationStep step) {
    const int index = static_cast<int>(step);
    for (int i = 0; i < kStepCount; ++i) {
        const bool done = i < index;
        lv_obj_set_state(widgets_.step_dots[i], kStepDoneState, done);
        lv_obj_set_state(widgets_.step_dots[i], kStepCurrentState, i == index);
        set_static_text_if_changed(widgets_.step_dots[i], done ? kDoneMark : kStepNumbers[i]);
        lv_obj_set_state(widgets_.step_names[i], kStepCurrentState, i == index);
    }

    set_static_text_if_changed(widgets_.instruction, kStepTexts[index].instruction);
    set_static_text_if_changed(widgets_.action_label, kStepTexts[index].action);

    const bool weight_step = step == CalibrationStep::WEIGHT;
    lv_obj_set_hidden(widgets_.known_weight_stepper, !weight_step);
    lv_obj_set_hidden(widgets_.reading, !weight_step);
    lv_obj_set_hidden(widgets_.noise_card, step != CalibrationStep::NOISE_CHECK);
    lv_obj_set_hidden(widgets_.done_card, step != CalibrationStep::COMPLETE);
    lv_obj_set_hidden(widgets_.cancel_button, step == CalibrationStep::COMPLETE);  // Finish only
}

void ScaleScreen::set_known_weight(float g) {
    if (is_created()) {
        set_grams(widgets_.known_weight, g);
    }
}

void ScaleScreen::set_reading(int32_t raw) {
    if (!is_created()) {
        return;
    }
    if (reading_shown_ && raw == shown_reading_) {
        return;
    }
    reading_shown_ = true;
    shown_reading_ = raw;
    char text[kValueTextSize];
    std::snprintf(text, sizeof(text), "Reading " SYS_RAW_VALUE_FORMAT, static_cast<long>(raw));
    set_label_text_if_changed(widgets_.reading, text);
}

void ScaleScreen::set_noise(NoiseStatus status, unsigned seconds_left, float std_dev_g) {
    if (!is_created()) {
        return;
    }
    lv_obj_t* status_label = widgets_.noise_status;
    switch (status) {
        case NoiseStatus::CHECKING:
            set_static_text_if_changed(status_label, kChecking);
            set_tone(status_label, kToneNeutral);
            break;
        case NoiseStatus::STABLE_COUNTDOWN: {
            char text[kValueTextSize];
            std::snprintf(text, sizeof(text), "Stable (%us)", seconds_left);
            set_label_text_if_changed(status_label, text);
            set_tone(status_label, kToneStrong);
            break;
        }
        case NoiseStatus::OK:
            set_static_text_if_changed(status_label, kNoiseOk);
            set_tone(status_label, kToneGood);
            break;
        case NoiseStatus::TOO_NOISY_WAITING:
            set_static_text_if_changed(status_label, kTooNoisy);
            set_tone(status_label, kToneError);
            break;
        case NoiseStatus::TOO_NOISY_FORCED:
            set_static_text_if_changed(status_label, kTooNoisy);
            set_tone(status_label, kToneWarning);
            break;
    }

    if (has_std_dev(std_dev_g)) {
        char text[kValueTextSize];
        std::snprintf(text, sizeof(text), "Std dev %.4f g", std_dev_g);
        set_label_text_if_changed(widgets_.noise_detail, text);
    } else {
        set_static_text_if_changed(widgets_.noise_detail, kNoStdDev);
    }
}

void ScaleScreen::set_done_weight(float g) {
    if (is_created()) {
        set_grams(widgets_.done_weight, g);
    }
}

// ---- Input ----------------------------------------------------------------------

ScaleControl ScaleScreen::control_of(lv_obj_t* target) const {
    if (!is_created() || !target || lv_obj_has_state(target, LV_STATE_DISABLED)) {
        return ScaleControl::NONE;  // greyed controls send no input, but be sure
    }
    const struct {
        const lv_obj_t* object;
        ScaleControl control;
    } controls[] = {
        {widgets_.back_button, ScaleControl::BACK},     {widgets_.tare_button, ScaleControl::TARE},
        {widgets_.start_button, ScaleControl::START},   {widgets_.cancel_button, ScaleControl::CANCEL},
        {widgets_.action_button, ScaleControl::ACTION}, {widgets_.minus_button, ScaleControl::MINUS},
        {widgets_.plus_button, ScaleControl::PLUS},
    };
    for (const auto& entry : controls) {
        if (entry.object == target) {
            return entry.control;
        }
    }
    return ScaleControl::NONE;
}

void ScaleScreen::on_root_event(lv_event_t* e) {
    const ScaleScreen* screen = page::page_of<ScaleScreen>(e);
    page::forward_input(e, screen ? screen->on_event_ : nullptr);  // the event's user data is the controller's
}

#endif  // HW_DISPLAY_NATIVE_LAYOUT
