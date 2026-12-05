/* Sync-Protokoll (docs/protocol.md) auf dem Gerät: Backend für proto_dispatch, Zeitbasis,
 * Konfiguration. Transporte (USB jetzt, BLE in Task_11) reichen Bytes hinein. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifndef FW_BUILD
#define FW_BUILD 14 /* bei jedem Firmware-Task erhöhen, den die Gegenseite kennen muss */
#endif

typedef void (*sync_write_fn)(const uint8_t *data, size_t len);

void sync_init(void);
/* Byte aus dem USB-Strom; false = gehört nicht zu einem Protokollrahmen (Text). */
bool sync_usb_feed(uint8_t b, sync_write_fn write);
/* Byte aus dem BLE-Bytestrom (CMD-Characteristic). */
bool sync_ble_feed(uint8_t b, sync_write_fn write);
/* Verarbeitet einen kompletten Rahmen (z. B. von BLE) und schickt die Antwort über write. */
void sync_handle_frame(const uint8_t *frame, size_t len, sync_write_fn write);
/* Aktuelle Haltezeit (CONFIG key 1). */
uint32_t sync_hold_ms(void);
/* Zeitfenster für offene Notizen (CONFIG key 6), Minuten. */
uint32_t sync_note_timeout_min(void);
/* Aktuelle Konfiguration (CONFIG_GET/SET, NVS). */
#include "dconfig.h"
const dconfig_t *sync_config(void);
/* Zeitbasis für neue Aufnahmen. */
uint8_t sync_time_state(void);
