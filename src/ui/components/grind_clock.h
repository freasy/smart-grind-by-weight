#pragma once
#include "../../config/constants.h"

#if DEBUG_ENABLE_LOADCELL_MOCK
#include <stdint.h>
#include "../../controllers/grind_controller.h"

// Grind time as people read it. It starts when the motor starts (taring takes
// about two seconds before that), pauses while the purge popup waits, and
// stops when the grind ends. Feed it the phase of every grind event; it
// resets when the grinder is idle again.
class GrindClock {
public:
    void update(GrindPhase phase, uint32_t now_ms);
    void reset();

    bool is_started() const { return start_ms_ != 0; }
    // `limit_ms` > 0 caps the result: a time grind stops the motor at its
    // target, and the scale settles for a moment before the grind completes.
    uint32_t elapsed_ms(uint32_t now_ms, uint32_t limit_ms = 0) const;

private:
    uint32_t start_ms_ = 0;        // motor start, shifted by paused time; 0 = not started
    uint32_t stop_ms_ = 0;         // end of the grind; 0 while it runs
    uint32_t pause_start_ms_ = 0;  // purge popup open since; 0 = not paused
};

#endif  // DEBUG_ENABLE_LOADCELL_MOCK
