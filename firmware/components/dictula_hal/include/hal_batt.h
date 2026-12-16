/* Akkumessung (nur Hardware V2, Task_35): Spannung am Teiler (ADC1_CH3, kalibriert) und
 * Ladestatus. Auf V1 ESP_ERR_NOT_SUPPORTED (dort Software-Akkumodell). */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

esp_err_t hal_batt_init(void);
/* Spannung am ADC-Pin in mV (Mittel aus mehreren Wandlungen). */
esp_err_t hal_batt_read_adc_mv(uint32_t *mv);
/* STAT2 LOW = lädt; STAT1 LOW = Fehler. */
bool hal_batt_chg_low(void);
bool hal_batt_fault(void);
