/* SD-NAND (CSNP32GCR01-BOW, 4 GB) im SPI-Modus mit Lastschalter, nur Hardware V2 (Task_36).
 * Regeln: docs/hardware/v2/README.md (Firmware-Regeln), Format: docs/flash-format.md, Version 3.
 * Auf V1 liefern alle Funktionen ESP_ERR_NOT_SUPPORTED. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

/* Einschalten (nach dem Ausschalten frühestens nach 300 ms), SPI-Bus und Karte initialisieren.
 * Idempotent. */
esp_err_t hal_sd_power_on(void);
/* Treiber lösen, Leitungen LOW ohne Pull-ups, Versorgung aus. Idempotent. */
void hal_sd_power_off(void);
bool hal_sd_is_on(void);
/* Kapazität in 512-B-Blöcken (0 vor dem ersten erfolgreichen Einschalten). */
uint32_t hal_sd_blocks(void);
esp_err_t hal_sd_read(uint32_t lba, void *buf, uint32_t nblocks);
esp_err_t hal_sd_write(uint32_t lba, const void *buf, uint32_t nblocks);
