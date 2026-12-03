#include "watchdog.h"

#include <Arduino.h>

#include "stm32yyxx_ll_iwdg.h"
#include "stm32yyxx_ll_rcc.h"

// The Arduino core's IWatchdog library is not used: it writes the prescaler
// without waiting for the register to be free. After flashing, the ROM bootloader
// starts the firmware with a prescaler write still pending, the library's write
// was ignored, and the timeout was 32 s instead of 2 s (measured by hanging the
// main loop on purpose).
namespace watchdog {
namespace {

constexpr uint32_t kPrescaler = LL_IWDG_PRESCALER_16;
constexpr uint32_t kPrescalerDivider = 16;
constexpr uint32_t kMaxReload = 0xFFF;
constexpr uint32_t kRegisterTimeoutMs = 100;  // an update takes a few LSI periods

bool wait_for(bool (*condition)()) {
    const uint32_t start = millis();
    while (!condition()) {
        if (millis() - start > kRegisterTimeoutMs) {
            return false;
        }
    }
    return true;
}

bool lsi_ready() {
    return LL_RCC_LSI_IsReady() != 0;
}

// No prescaler or reload update is in progress: the registers accept a write.
bool registers_free() {
    return LL_IWDG_IsReady(IWDG) != 0;
}

}  // namespace

bool begin(uint32_t timeout_ms) {
    const uint32_t ticks = timeout_ms * (LSI_VALUE / kPrescalerDivider) / 1000;
    if (ticks == 0 || ticks > kMaxReload + 1) {
        return false;
    }
    const uint32_t reload_value = ticks - 1;

    LL_RCC_LSI_Enable();
    if (!wait_for(lsi_ready)) {
        return false;
    }
    LL_IWDG_Enable(IWDG);

    // Writes are ignored while an earlier one is still being taken over
    if (!wait_for(registers_free)) {
        return false;
    }
    LL_IWDG_EnableWriteAccess(IWDG);
    LL_IWDG_SetPrescaler(IWDG, kPrescaler);
    LL_IWDG_SetReloadCounter(IWDG, reload_value);
    if (!wait_for(registers_free)) {
        return false;
    }
    LL_IWDG_ReloadCounter(IWDG);

    return LL_IWDG_GetPrescaler(IWDG) == kPrescaler && LL_IWDG_GetReloadCounter(IWDG) == reload_value;
}

void reload() {
    LL_IWDG_ReloadCounter(IWDG);
}

bool caused_last_reset() {
    const bool by_watchdog = LL_RCC_IsActiveFlag_IWDGRST() != 0;
    LL_RCC_ClearResetFlags();
    return by_watchdog;
}

}  // namespace watchdog
