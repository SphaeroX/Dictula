/* W25Q128JV (16 MB NOR) auf SPI2. Timings: docs/research/Task_06-nor-log-ring.md. */
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#define HAL_NOR_JEDEC_WINBOND 0xEF
#define HAL_NOR_JEDEC_CAP_128MBIT 0x18
#define HAL_NOR_SIZE (16u * 1024u * 1024u)
#define HAL_NOR_SECTOR 4096u
#define HAL_NOR_PAGE 256u

esp_err_t hal_nor_init(void);
esp_err_t hal_nor_read_jedec(uint8_t id[3]);
esp_err_t hal_nor_read(uint32_t addr, void *buf, size_t n);
/* Darf keine Page-Grenze überschreiten. */
esp_err_t hal_nor_program(uint32_t addr, const void *buf, size_t n);
esp_err_t hal_nor_erase_sector(uint32_t addr);
/* Deep Power-Down (B9h, ~1 µA) bzw. Aufwecken (ABh, 3 µs). */
esp_err_t hal_nor_power_down(void);
esp_err_t hal_nor_power_up(void);
