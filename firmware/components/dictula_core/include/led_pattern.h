/* Zeitbasierte, nicht blockierende LED-Muster. Schleifenmuster laufen im Hintergrund,
 * Einmal-Muster legen sich darüber und geben danach den Hintergrund wieder frei.
 * Muster-Tabelle: docs/architecture.md, Abschnitt "Bedienung und LED-Muster". */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define LED_RED 0x01u
#define LED_GREEN 0x02u

typedef enum {
    LED_PAT_OFF = 0,
    LED_PAT_ARMED,        /* Schleife: Button gehalten, Haltezeit läuft */
    LED_PAT_RECORDING,    /* Schleife: Aufnahme läuft */
    LED_PAT_SAVED,        /* einmal: Aufnahme gespeichert */
    LED_PAT_DISCARDED,    /* einmal: Aufnahme zu kurz, verworfen */
    LED_PAT_STATUS_OK,    /* einmal: Kurzklick, alles in Ordnung */
    LED_PAT_STORAGE_FULL, /* einmal */
    LED_PAT_BATTERY_LOW,  /* einmal */
    LED_PAT_ADVERTISING,  /* Schleife: BLE sichtbar */
    LED_PAT_SYNC,         /* Schleife: Übertragung läuft */
    LED_PAT_ERROR,        /* einmal */
    LED_PAT_SEGMENT,      /* einmal: Segment gespeichert, Notiz bleibt offen (Task_26) */
    LED_PAT_COUNT
} led_pattern_id_t;

typedef struct {
    led_pattern_id_t bg;
    uint32_t bg_start;
    led_pattern_id_t fg; /* LED_PAT_OFF = kein Einmal-Muster aktiv */
    uint32_t fg_start;
} led_engine_t;

bool led_pattern_loops(led_pattern_id_t p);

void led_engine_init(led_engine_t *e);
/* Schleifenmuster (und LED_PAT_OFF) ersetzen den Hintergrund, Einmal-Muster laufen darüber. */
void led_engine_play(led_engine_t *e, led_pattern_id_t p, uint32_t now_ms);
/* Zustandsanzeige als Hintergrund (z. B. LED_PAT_ADVERTISING im Pairing-Fenster): startet nur,
 * wenn kein anderes Schleifenmuster läuft, und endet nur, wenn sie selbst läuft. */
void led_engine_indicate(led_engine_t *e, led_pattern_id_t p, bool on, uint32_t now_ms);
/* true, solange ein Einmal-Muster läuft. */
bool led_engine_busy(led_engine_t *e, uint32_t now_ms);
/* Bitmaske LED_RED | LED_GREEN für den Zeitpunkt now_ms. */
uint8_t led_engine_output(led_engine_t *e, uint32_t now_ms);
