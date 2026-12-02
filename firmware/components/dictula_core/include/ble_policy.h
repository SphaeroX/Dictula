/* Wann BLE advertised, wann Koppeln erlaubt ist (docs/protocol.md, Transport BLE). */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define BLEP_ADV_WINDOW_MS 60000u   /* nach Aufnahmeende / Kurzklick */
#define BLEP_PAIR_WINDOW_MS 120000u /* nach Dreifachklick / BLEPAIR */
#define BLEP_TRIPLE_WINDOW_MS 1500u /* drei Kurzklicks innerhalb dieser Zeit */

typedef enum {
    BLEP_EV_CLICK = 0,    /* Kurzklick */
    BLEP_EV_RECORD_DONE,  /* Aufnahme gespeichert */
    BLEP_EV_PAIR_REQUEST, /* Entwicklungsbefehl */
} blep_event_t;

typedef struct {
    uint32_t adv_until;
    uint32_t pair_until;
    bool adv_valid, pair_valid;
    uint32_t clicks[3];
    uint8_t nclicks;
} ble_policy_t;

void blep_init(ble_policy_t *p);
void blep_event(ble_policy_t *p, blep_event_t ev, uint32_t now_ms);
bool blep_pairing_open(const ble_policy_t *p, uint32_t now_ms);
bool blep_advertise(const ble_policy_t *p, uint32_t now_ms, bool usb, bool connected);
/* Radio an (Advertising oder Verbindung): solange kein Light Sleep. */
bool blep_radio_needed(const ble_policy_t *p, uint32_t now_ms, bool usb, bool connected);
bool blep_peer_allowed(const ble_policy_t *p, uint32_t now_ms, bool bonded);
