/* BLE-Transport des Sync-Protokolls (docs/protocol.md, Transport BLE). Der Bluetooth-Stack läuft
 * nur, solange ein Advertising-Fenster offen oder ein Host verbunden ist. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "ble_policy.h"

void ble_init(void);
/* Aus der Hauptschleife: Stack/Advertising nach der Policy an- oder ausschalten. */
void ble_tick(uint32_t now_ms, bool usb);
void ble_event(blep_event_t ev, uint32_t now_ms);
/* Radio an (Advertising oder Verbindung): verhindert Light/Deep Sleep. */
bool ble_radio_on(void);
bool ble_pairing_open(uint32_t now_ms);
/* Protokoll UNPAIR: alle Bonds löschen, etwas verzögert aus der Hauptschleife (die Antwort geht
 * vorher noch raus). Die Gegenseite trennt danach selbst. */
void ble_forget_all(void);
/* Entwicklungsbefehle: BLEPAIR, BLEUNPAIR, BLESTAT. true = erkannt. */
bool ble_command(const char *line);
