/* Pinout je Hardware-Generation (V1: docs/architecture.md, V2: docs/hardware/v2/README.md).
 * Die Generation folgt dem Ziel (Kconfig DICTULA_BOARD, Task_35). */
#pragma once
#include "sdkconfig.h"

#if CONFIG_DICTULA_BOARD_V2
#define HAL_HW_V2 1

#define HAL_PIN_BUTTON 2     /* aktiv LOW, interner Pull-up, LP-GPIO: weckt aus Deep Sleep */
#define HAL_PIN_VSYS_SENSE 3 /* ADC1_CH3, Teiler 1 M / 1 M an SYS */
#define HAL_ADC_CHANNEL_VSYS 3
#define HAL_PIN_CHG_STAT 4 /* BQ25185 STAT2, LOW = lädt */
#define HAL_PIN_MOTOR 5    /* Gate AO3400A, HIGH = an */
#define HAL_PIN_PDM_CLK 6
#define HAL_PIN_PDM_DAT 7
#define HAL_PIN_CHG_FAULT 8  /* BQ25185 STAT1, LOW = Fehler */
#define HAL_PIN_SD_PWR_EN 14 /* LOW = SD-NAND an */
#define HAL_PIN_SD_CS 18
#define HAL_PIN_SD_CLK 19
#define HAL_PIN_SD_MOSI 20
#define HAL_PIN_SD_MISO 21
#define HAL_PIN_LED_RED 22 /* aktiv LOW, LEDC */
#define HAL_PIN_LED_GREEN 23
#define HAL_PIN_LED_BLUE 17

#else
#define HAL_HW_V2 0

#define HAL_PIN_LED_RED 10  /* aktiv LOW */
#define HAL_PIN_LED_GREEN 8 /* aktiv LOW */
#define HAL_PIN_BUTTON 9    /* aktiv LOW, interner Pull-up, BOOT-Strap */

#define HAL_PIN_I2S_SCK 2
#define HAL_PIN_I2S_WS 3
#define HAL_PIN_I2S_SD 4

#define HAL_PIN_IMU_SDA 6
#define HAL_PIN_IMU_SCL 7
#define HAL_PIN_IMU_INT1 5
#define HAL_IMU_I2C_ADDR 0x6A

#define HAL_PIN_NOR_CS 21
#define HAL_PIN_NOR_CLK 0
#define HAL_PIN_NOR_MOSI 20
#define HAL_PIN_NOR_MISO 1
#endif
