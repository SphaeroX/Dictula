/* W25Q128JV (16 MB NOR) auf SPI2. */
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#define HAL_NOR_JEDEC_WINBOND 0xEF
#define HAL_NOR_JEDEC_CAP_128MBIT 0x18

esp_err_t hal_nor_init(void);
esp_err_t hal_nor_read_jedec(uint8_t id[3]);
