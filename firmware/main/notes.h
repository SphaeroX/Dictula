/* Offene Notiz aus mehreren Segmenten (Task_26): threadsicherer Rahmen um note_fsm.
 * Rekorder (Writer-Task), Hauptschleife und Sync (USB/BLE) greifen darauf zu. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

void notes_init(uint32_t timeout_min);
void notes_set_timeout_min(uint32_t timeout_min);
/* note_id für das nächste Segment (0 = neue Notiz). */
uint32_t notes_current(void);
void notes_saved(uint32_t rec_id, uint32_t now_ms);
void notes_activity(uint32_t now_ms);
/* Notiz schließen und Abschlussmarke in den Flash schreiben. true = es war eine offen. */
bool notes_close(const char *reason);
/* Taster-Abschluss; segment_pending = Segment wird noch gespeichert, dann erst danach. */
bool notes_request_close(bool segment_pending);
/* Nach Speichern/Verwerfen eines Segments: vorgemerkten Abschluss ausführen. true = geschlossen. */
bool notes_segment_done(void);
/* Zeitfenster abgelaufen? Dann schließen. true = geschlossen. */
bool notes_close_if_expired(uint32_t now_ms);
bool notes_open(void);
/* Segment gehört zur offenen Notiz -> in LIST noch nicht melden. */
bool notes_hides(uint32_t rec_note_id);
