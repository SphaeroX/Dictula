/* Audio-Codec der Aufnahme: Opus (Codec-ID 0) oder IMA-ADPCM (Codec-ID 1), je 20-ms-Frames.
 * Einstellungen und Begründung: docs/research/Task_07-opus-adpcm.md */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CODEC_OPUS 0
#define CODEC_ADPCM 1
#define CODEC_FRAME_SAMPLES 320
#define CODEC_MAX_PACKET 400
/* Stack für Tasks, die codec_encode aufrufen (libopus mit alloca) */
#define CODEC_TASK_STACK (28 * 1024) /* gemessen ~21 KB belegt (BENCH stack_free) */

bool codec_init(uint8_t codec);
uint8_t codec_active(void);
/* Setzt den Encoder-Zustand für eine neue Aufnahme zurück. */
void codec_reset(void);
/* Kodiert einen 20-ms-Frame; Rückgabe Paketlänge (>0) oder <0 bei Fehler. */
int codec_encode(const int16_t *pcm, uint8_t *out, size_t max);
/* Opus-Lookahead in 48-kHz-Samples (Pre-Skip für Ogg), 0 bei ADPCM. */
uint16_t codec_preskip_48k(void);
/* Pre-Skip des Opus-Encoders (gilt für alle Opus-Aufnahmen, auch wenn gerade ADPCM aktiv ist). */
uint16_t codec_opus_preskip_48k(void);
/* Misst den Echtzeitfaktor über n Frames eines synthetischen Signals. */
void codec_bench(uint8_t codec, unsigned frames);
