/* Firmware-Update über das Sync-Protokoll (docs/protocol.md, OTA) mit App-Rollback.
 * Zustandslogik im Kern (dictula_core/ota_fsm), Flash über esp_ota_*. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

uint8_t ota_hal_begin(uint32_t size, const uint8_t *sha256, uint32_t *offset);
uint8_t ota_hal_data(uint32_t offset, const uint8_t *data, uint16_t len, uint32_t *next);
uint8_t ota_hal_end(void);
uint8_t ota_hal_abort(void);

/* Nach dem Start: läuft ein frisch eingespieltes Image noch auf Probe, wird es bei bestandenem
 * Selbsttest gültig markiert, sonst zurück auf die alte Firmware (Neustart). */
bool ota_confirm(bool selftest_ok); /* true = neues Image gerade bestätigt */

/* Entwicklungsbefehl OTAINFO: laufende Partition und Zustand ins Log. */
void ota_log_info(void);
