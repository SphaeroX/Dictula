/* Zustandslogik des Firmware-Updates (docs/protocol.md, OTA_BEGIN/DATA/END/ABORT).
 * Nur Prüfungen und Fortschritt; Flash und Prüfsummenberechnung macht die HAL (main/ota.c).
 * Rückgaben sind PROTO_ST_*-Codes. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum { OTA_IDLE = 0, OTA_RECEIVING, OTA_DONE } ota_state_t;

typedef struct {
    ota_state_t state;
    uint32_t size;
    uint32_t written;
    uint8_t sha[32];
} ota_fsm_t;

void ota_fsm_init(ota_fsm_t *o);

/* Gleiches Image (Größe + SHA-256) während RECEIVING → fortsetzen ab *offset (need_erase=false);
 * sonst neu beginnen (offset 0, need_erase=true). size 0 oder > max_size → BAD_ARG. */
uint8_t ota_begin(ota_fsm_t *o, uint32_t size, const uint8_t sha[32], uint32_t max_size,
                  uint32_t *offset, bool *need_erase);

/* Prüft einen Datenblock; *next = erwarteter Offset (auch bei Fehler). */
uint8_t ota_data_check(const ota_fsm_t *o, uint32_t offset, uint32_t len, uint32_t *next);

/* Nach erfolgreichem Schreiben aufrufen. */
void ota_data_done(ota_fsm_t *o, uint32_t len);

/* Alle Bytes da und SHA-256 (von der HAL berechnet) stimmt → DONE; falsche Prüfsumme → IDLE. */
uint8_t ota_end_check(ota_fsm_t *o, const uint8_t sha_actual[32]);

void ota_abort(ota_fsm_t *o);
