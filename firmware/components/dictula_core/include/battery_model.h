/* Software-Akkumodell (kein Messpfad auf der Platine): Zeit je Zustand × kalibrierter Strom.
 * Startwerte aus docs/architecture.md (Kennzahlen), gerechnet, nicht gemessen. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define BM_CAPACITY_UAH (200000u * 85u / 100u) /* 200 mAh, 85 % nutzbar */
#define BM_USB_FULL_MS (90u * 60u * 1000u)     /* 90 min USB am Stück = voll geladen */
#define BM_CHARGE_UA 100000u                   /* Ladestrom-Annahme (TP4054, R_PROG unbekannt) */
#define BM_LOW_PERCENT 10u
#define BM_BLOB_SIZE 16

typedef enum {
    BM_STATE_SLEEP = 0, /* Light Sleep, alles aus */
    BM_STATE_ACTIVE,    /* CPU wach, nichts weiter */
    BM_STATE_RECORDING, /* Mics + Opus + Flash */
    BM_STATE_RADIO,     /* BLE-Sync (Task_11) */
    BM_STATE_USB,       /* am USB: lädt */
    BM_STATE_DEEP,      /* Deep Sleep mit IMU-Wake (DEEP_IMU) */
    BM_STATE_COUNT
} bm_state_t;

/* Mittlere Ströme in µA je Zustand (Kalibrierung: hier anpassen, sobald gemessen). */
static const uint32_t BM_CURRENT_UA[BM_STATE_COUNT] = {
    [BM_STATE_SLEEP] = 215,   [BM_STATE_ACTIVE] = 20000, [BM_STATE_RECORDING] = 25000,
    [BM_STATE_RADIO] = 40000, [BM_STATE_USB] = 0,
};

typedef struct {
    uint64_t level_uah; /* Restladung */
    uint64_t cap_uah;
    uint64_t
        rem_uams; /* Verbrauchsrest unter 1 µAh in µA·ms (kleine Intervalle gehen nicht verloren) */
    uint64_t chg_rem;    /* Laderest in µA·ms */
    uint32_t usb_run_ms; /* ununterbrochene USB-Zeit */
    bool brownout;
} battery_model_t;

void bm_init(battery_model_t *bm, uint64_t cap_uah, uint64_t level_uah);
void bm_account(battery_model_t *bm, bm_state_t state, uint32_t ms);
uint8_t bm_percent(const battery_model_t *bm);
bool bm_low(const battery_model_t *bm);
/* Nutzer meldet „Akku ist voll“ (App, Task_16). */
void bm_set_full(battery_model_t *bm);
/* Reset durch Unterspannung: Akku ist fast leer. */
void bm_brownout(battery_model_t *bm);
void bm_save(const battery_model_t *bm, uint8_t out[BM_BLOB_SIZE]);
bool bm_load(battery_model_t *bm, const uint8_t *in, size_t len);
