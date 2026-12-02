/* LSM6DSL über I2C (0x6A). */
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#define LSM6DSL_REG_WHO_AM_I 0x0F
#define LSM6DSL_WHO_AM_I_VALUE 0x6A

esp_err_t hal_imu_init(void);
esp_err_t hal_imu_read(uint8_t reg, uint8_t *buf, size_t len);
esp_err_t hal_imu_write(uint8_t reg, uint8_t val);
