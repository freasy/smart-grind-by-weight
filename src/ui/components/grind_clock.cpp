#include "grind_clock.h"

#if DEBUG_ENABLE_LOADCELL_MOCK

namespace {
bool motor_starts_in(GrindPhase phase) {
    return phase == GrindPhase::PRIME || phase == GrindPhase::PREDICTIVE || phase == GrindPhase::TIME_GRINDING;
}

bool is_grind_start(GrindPhase phase) {
    return phase == GrindPhase::INITIALIZING || phase == GrindPhase::SETUP || phase == GrindPhase::TARING;
}
}  // namespace

void GrindClock::reset() {
    start_ms_ = 0;
    stop_ms_ = 0;
    pause_start_ms_ = 0;
}

void GrindClock::update(GrindPhase phase, uint32_t now_ms) {
    if (phase == GrindPhase::IDLE || (stop_ms_ != 0 && is_grind_start(phase))) {
        reset();  // a polled IDLE between two grinds can be missed
        return;
    }
    if (start_ms_ == 0) {
        if (motor_starts_in(phase)) {
            start_ms_ = now_ms;
        }
        return;
    }
    if (stop_ms_ != 0) {
        return;  // finished; additional time-mode pulses do not restart it
    }

    switch (phase) {
        case GrindPhase::PURGE_CONFIRM:
            if (pause_start_ms_ == 0) {
                pause_start_ms_ = now_ms;
            }
            break;
        case GrindPhase::COMPLETED:
        case GrindPhase::TIMEOUT:
        case GrindPhase::TIME_ADDITIONAL_PULSE:
            stop_ms_ = pause_start_ms_ != 0 ? pause_start_ms_ : now_ms;
            break;
        default:
            if (pause_start_ms_ != 0) {
                start_ms_ += now_ms - pause_start_ms_;
                pause_start_ms_ = 0;
            }
            break;
    }
}

uint32_t GrindClock::elapsed_ms(uint32_t now_ms, uint32_t limit_ms) const {
    if (start_ms_ == 0) {
        return 0;
    }
    const uint32_t end_ms = stop_ms_ != 0 ? stop_ms_ : (pause_start_ms_ != 0 ? pause_start_ms_ : now_ms);
    const uint32_t elapsed = end_ms - start_ms_;
    return (limit_ms > 0 && elapsed > limit_ms) ? limit_ms : elapsed;
}

#endif  // DEBUG_ENABLE_LOADCELL_MOCK
