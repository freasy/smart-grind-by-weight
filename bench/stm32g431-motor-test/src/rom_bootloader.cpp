#include "rom_bootloader.h"

#include <Arduino.h>

#include "backup.h"

namespace rom_bootloader {
namespace {

constexpr uint32_t kRequestRegister = LL_RTC_BKP_DR2;  // DR1 and DR4 belong to the Arduino core
constexpr uint32_t kRequestMagic = 0x44465521;         // "DFU!"
constexpr uint32_t kSystemMemory = 0x1FFF0000;         // STM32G431 ROM bootloader (AN2606)

[[noreturn]] void jump_to_system_memory() {
    // HAL_Init() has started SysTick; everything else is still in its reset state.
    // Interrupts stay enabled: the bootloader's USB needs them.
    SysTick->CTRL = 0;
    SysTick->LOAD = 0;
    SysTick->VAL = 0;
    SCB->ICSR = SCB_ICSR_PENDSTCLR_Msk;

    const auto* const vectors = reinterpret_cast<const uint32_t*>(kSystemMemory);
    const uint32_t stack_top = vectors[0];
    const auto entry = reinterpret_cast<void (*)()>(vectors[1]);
    __set_MSP(stack_top);
    entry();
    for (;;) {
    }
}

}  // namespace

void reboot_into_dfu() {
    enableBackupDomain();
    setBackupRegister(kRequestRegister, kRequestMagic);
    NVIC_SystemReset();
    for (;;) {
    }
}

void enter_if_requested() {
    enableBackupDomain();
    if (getBackupRegister(kRequestRegister) != kRequestMagic) {
        return;
    }
    setBackupRegister(kRequestRegister, 0);  // one shot: the next reset starts the firmware again
    jump_to_system_memory();
}

}  // namespace rom_bootloader
