/* Pinout der finalen Platine (docs/architecture.md). */
#pragma once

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
