/* LSM6DSL über I2C (0x6A). */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#define LSM6DSL_REG_WHO_AM_I 0x0F
#define LSM6DSL_WHO_AM_I_VALUE 0x6A

esp_err_t hal_imu_init(void);
esp_err_t hal_imu_read(uint8_t reg, uint8_t *buf, size_t len);
esp_err_t hal_imu_write(uint8_t reg, uint8_t val);
/* Beschleunigung + Gyro aus (~3 µA). */
esp_err_t hal_imu_power_down(void);
/* Wake-up-Erkennung im Low-Power-Modus (12,5 Hz, ±2 g), Latch auf INT1 (AN5040 §5.3).
 * wk_ths: 1 LSB = 31,25 mg; wake_dur: Registerwert WAKE_UP_DUR. */
esp_err_t hal_imu_wake_config(uint8_t wk_ths, uint8_t wake_dur);
/* Liest WAKE_UP_SRC (quittiert den Latch); *wu = Wake-up-Ereignis seit dem letzten Lesen. */
esp_err_t hal_imu_wake_ack(bool *wu);
/* Pegel von INT1 (GPIO5). */
bool hal_imu_int1(void);
/* Selbsttest des Beschleunigungssensors an/aus (erzeugt einen Sprung, Test der Wake-Kette). */
esp_err_t hal_imu_selftest(bool on);
