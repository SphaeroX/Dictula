/* Bedien-State-Machine für den einen Button (Zeit wird injiziert, kein Plattformcode).
 *
 * IDLE --Druck entprellt--> ARMED (EV_ARM, Pre-Roll startet ab Druckzeitpunkt)
 * ARMED --gehalten >= hold_ms--> RECORDING (EV_RECORD_START)
 * ARMED --losgelassen < 300 ms--> IDLE (EV_SHORT_CLICK)
 * ARMED --losgelassen sonst--> IDLE (EV_CANCEL)
 * RECORDING --losgelassen--> FINALIZE (Nachlauf 250 ms)
 * FINALIZE --Nachlauf vorbei--> IDLE (EV_RECORD_STOP oder EV_DISCARD, wenn Druckdauer < 1 s)
 * Tabelle und Begründung: docs/architecture.md, Abschnitt "Bedienung und LED-Muster".
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define BUTTON_DEBOUNCE_MS 25u
#define BUTTON_SHORT_CLICK_MAX_MS 300u /* Druckdauer < 300 ms = Kurzklick */
#define BUTTON_HOLD_DEFAULT_MS 1000u
#define BUTTON_HOLD_MIN_MS 500u
#define BUTTON_HOLD_MAX_MS 2000u
#define BUTTON_MIN_RECORD_MS 1000u /* Druckdauer inkl. Pre-Roll; kürzer = verwerfen */
#define BUTTON_TAIL_MS 250u        /* Nachlauf nach dem Loslassen */

typedef enum {
    BUTTON_STATE_IDLE = 0,
    BUTTON_STATE_ARMED,
    BUTTON_STATE_RECORDING,
    BUTTON_STATE_FINALIZE,
} button_state_t;

typedef enum {
    BUTTON_EV_ARM = 0,      /* t = Druckzeitpunkt */
    BUTTON_EV_SHORT_CLICK,  /* duration = Druckdauer */
    BUTTON_EV_CANCEL,       /* zu lang für Klick, zu kurz für Aufnahme */
    BUTTON_EV_RECORD_START, /* t = Druck + hold_ms */
    BUTTON_EV_RECORD_STOP,  /* t = Ende Nachlauf, duration = Druckdauer */
    BUTTON_EV_DISCARD,      /* Aufnahme zu kurz, duration = Druckdauer */
} button_event_t;

typedef void (*button_event_cb)(void *ctx, button_event_t ev, uint32_t t_ms, uint32_t duration_ms);

typedef struct {
    button_state_t state;
    uint32_t hold_ms;
    bool deb;              /* entprellter Pegel */
    bool raw;              /* letzter Rohpegel */
    uint32_t raw_change_t; /* Zeitpunkt der letzten Rohflanke */
    uint32_t press_t;
    uint32_t release_t;
    bool wait_release; /* Druck während FINALIZE: erst loslassen */
    button_event_cb cb;
    void *ctx;
} button_fsm_t;

void button_fsm_init(button_fsm_t *f, uint32_t hold_ms, button_event_cb cb, void *ctx);
void button_fsm_set_hold_ms(button_fsm_t *f, uint32_t hold_ms);
uint32_t button_fsm_hold_ms(const button_fsm_t *f);
/* Regelmäßig aufrufen (≤ 10 ms Abstand), pressed = Rohpegel. */
void button_fsm_tick(button_fsm_t *f, uint32_t now_ms, bool pressed);
button_state_t button_fsm_state(const button_fsm_t *f);
/* Druck, der vor der Haltezeit endet (Kurzklick oder Abbruch): schließt die offene Notiz. */
bool button_is_tap(button_event_t ev);
