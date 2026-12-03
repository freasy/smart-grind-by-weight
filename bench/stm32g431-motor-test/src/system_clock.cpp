#include <Arduino.h>

#include "rom_bootloader.h"

// Replaces the Arduino core's weak SystemClock_Config(). The core calls it from
// hw_config_init(), right after HAL_Init() and before USB is started, which makes
// it the place to hand over to the ROM bootloader with the MCU still in its reset
// state.
//
// Clock tree (as the core's generic G431 variant): HSI16 -> PLL -> 170 MHz system
// and timer clock, HSI48 for USB. Added here: the clock recovery system trims
// HSI48 to the USB host's start-of-frame signal, which USB needs for its clock
// accuracy. The board's 8 MHz crystal is not used.
extern "C" void SystemClock_Config(void) {
    rom_bootloader::enter_if_requested();

    RCC_OscInitTypeDef oscillators = {};
    RCC_ClkInitTypeDef clocks = {};
    RCC_PeriphCLKInitTypeDef peripheral_clocks = {};
    RCC_CRSInitTypeDef clock_recovery = {};

    HAL_PWREx_ControlVoltageScaling(PWR_REGULATOR_VOLTAGE_SCALE1_BOOST);  // needed above 150 MHz

    oscillators.OscillatorType = RCC_OSCILLATORTYPE_HSI | RCC_OSCILLATORTYPE_HSI48;
    oscillators.HSIState = RCC_HSI_ON;
    oscillators.HSICalibrationValue = RCC_HSICALIBRATION_DEFAULT;
    oscillators.HSI48State = RCC_HSI48_ON;
    oscillators.PLL.PLLState = RCC_PLL_ON;
    oscillators.PLL.PLLSource = RCC_PLLSOURCE_HSI;
    oscillators.PLL.PLLM = RCC_PLLM_DIV4;  // 16 MHz / 4 = 4 MHz
    oscillators.PLL.PLLN = 85;             // x 85 = 340 MHz
    oscillators.PLL.PLLP = RCC_PLLP_DIV2;
    oscillators.PLL.PLLQ = RCC_PLLQ_DIV2;
    oscillators.PLL.PLLR = RCC_PLLR_DIV2;  // / 2 = 170 MHz
    if (HAL_RCC_OscConfig(&oscillators) != HAL_OK) {
        Error_Handler();
    }

    clocks.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    clocks.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    clocks.AHBCLKDivider = RCC_SYSCLK_DIV1;
    clocks.APB1CLKDivider = RCC_HCLK_DIV1;
    clocks.APB2CLKDivider = RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&clocks, FLASH_LATENCY_8) != HAL_OK) {
        Error_Handler();
    }

    peripheral_clocks.PeriphClockSelection = RCC_PERIPHCLK_USB;
    peripheral_clocks.UsbClockSelection = RCC_USBCLKSOURCE_HSI48;
    if (HAL_RCCEx_PeriphCLKConfig(&peripheral_clocks) != HAL_OK) {
        Error_Handler();
    }

    __HAL_RCC_CRS_CLK_ENABLE();
    clock_recovery.Prescaler = RCC_CRS_SYNC_DIV1;
    clock_recovery.Source = RCC_CRS_SYNC_SOURCE_USB;
    clock_recovery.Polarity = RCC_CRS_SYNC_POLARITY_RISING;
    clock_recovery.ReloadValue = __HAL_RCC_CRS_RELOADVALUE_CALCULATE(48000000, 1000);  // USB SOF: 1 kHz
    clock_recovery.ErrorLimitValue = RCC_CRS_ERRORLIMIT_DEFAULT;
    clock_recovery.HSI48CalibrationValue = RCC_CRS_HSI48CALIBRATION_DEFAULT;
    HAL_RCCEx_CRSConfig(&clock_recovery);
}
