#pragma once

// Entry into the STM32's ROM bootloader (USB DFU, 0483:df11) without the BOOT0
// button: the request survives a reset in a backup register, and the next boot
// jumps to the bootloader before clocks and USB are set up.
namespace rom_bootloader {

// Resets the MCU into the ROM bootloader. Stop the motor first.
[[noreturn]] void reboot_into_dfu();

// Called early in the boot (SystemClock_Config). Returns unless a request is pending.
void enter_if_requested();

}  // namespace rom_bootloader
