/* Aufnahme-Pipeline: Capture (I2S + DSP) -> Encoder (Opus/ADPCM) -> Writer (dlog).
 * Pre-Roll: Mics starten bei ARM; Pakete ab Druck werden gepuffert und erst bei RECORD_START
 * in den Ring geschrieben. Ein Kurzklick/Abbruch schreibt nichts in den Flash. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    REC_EV_SAVED,     /* Aufnahme geschlossen */
    REC_EV_DISCARDED, /* zu kurz, verworfen */
    REC_EV_FULL,      /* Speicher voll: keine bzw. abgeschnittene Aufnahme */
    REC_EV_ERROR,
} rec_event_t;

typedef void (*rec_event_cb)(rec_event_t ev, uint32_t rec_id);

void recorder_init(rec_event_cb cb);
bool recorder_busy(void);
/* Aufnahme beendet, Segment wird noch geschrieben (endet mit REC_EV_SAVED/DISCARDED/...). */
bool recorder_finalizing(void);
void recorder_arm(uint32_t press_ms);
void recorder_start(void);
void recorder_stop(void);    /* nach Nachlauf: Aufnahme behalten */
void recorder_cancel(void);  /* vor RECORD_START: alles verwerfen */
void recorder_discard(void); /* nach RECORD_START, zu kurz: verwerfen */
/* Entwicklungsbefehl "REC <s>": simuliert Halten für s Sekunden. true = erkannt. */
bool recorder_command(const char *line);
