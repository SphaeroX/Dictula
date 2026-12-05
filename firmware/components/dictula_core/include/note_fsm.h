/* Notiz aus mehreren Aufnahme-Segmenten (Task_26, docs/architecture.md "Bedienung").
 * Jedes gespeicherte Segment hängt an die offene Notiz an; Kurzklick, Zeitfenster und
 * Systemereignisse schließen sie. Reine Logik, Zeit wird injiziert. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define NOTE_TIMEOUT_DEFAULT_MIN 10u

typedef struct {
    bool open;
    uint32_t note_id;  /* rec_id des ersten Segments */
    uint32_t last_rec; /* letztes gespeichertes Segment, bekommt die Abschlussmarke */
    uint32_t last_ms;  /* letzte Aktivität (Segment gespeichert, Taster) */
    uint32_t timeout_ms;
    bool close_pending; /* Abschluss angefordert, Segment wird noch gespeichert */
} note_fsm_t;

void note_init(note_fsm_t *n, uint32_t timeout_ms);
void note_set_timeout_ms(note_fsm_t *n, uint32_t timeout_ms);
bool note_is_open(const note_fsm_t *n);
/* note_id für das nächste Segment (dlog_meta_t.note_id); 0 = neue Notiz. */
uint32_t note_current(const note_fsm_t *n);
void note_saved(note_fsm_t *n, uint32_t rec_id, uint32_t now_ms);
void note_activity(note_fsm_t *n, uint32_t now_ms);
/* Schließt die Notiz. true = *last_rec bekommt die Abschlussmarke (dlog_mark_note_end). */
bool note_close(note_fsm_t *n, uint32_t *last_rec);
/* Abschluss per Taster. segment_pending = ein Segment wird gerade noch gespeichert: dann gehört
 * es noch zur Notiz, geschlossen wird in note_segment_done(). Rückgabe wie note_close. */
bool note_request_close(note_fsm_t *n, bool segment_pending, uint32_t *last_rec);
/* Nach Speichern/Verwerfen eines Segments: führt einen vorgemerkten Abschluss aus. */
bool note_segment_done(note_fsm_t *n, uint32_t *last_rec);
/* timeout_ms 0 = automatischer Abschluss aus: läuft nie ab. */
bool note_expired(const note_fsm_t *n, uint32_t now_ms);
/* true = Segment gehört zur offenen Notiz und wird in LIST noch nicht gemeldet. */
bool note_hides(const note_fsm_t *n, uint32_t rec_note_id);
