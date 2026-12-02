/* IMA-ADPCM (Intel/DVI-Referenzalgorithmus), Fallback-Codec mit Codec-ID 1.
 * Frame = 20 ms: Header (Prädiktor s16 LE, Index u8, 0) + 320 Codes, unteres Nibble zuerst.
 * Research: docs/research/Task_07-opus-adpcm.md */
#pragma once
#include <stddef.h>
#include <stdint.h>

#define ADPCM_FRAME_SAMPLES 320
#define ADPCM_FRAME_BYTES (4 + ADPCM_FRAME_SAMPLES / 2)

typedef struct {
    int16_t pred;
    uint8_t index; /* 0..88 */
} adpcm_state_t;

uint8_t adpcm_encode_sample(adpcm_state_t *st, int16_t x);
int16_t adpcm_decode_sample(adpcm_state_t *st, uint8_t code);
/* Kodiert ADPCM_FRAME_SAMPLES Samples, Rückgabe ADPCM_FRAME_BYTES. */
size_t adpcm_encode_frame(adpcm_state_t *st, const int16_t *in, uint8_t *out);
/* Dekodiert einen Frame (unabhängig vom Vorgänger). 0 = ok. */
int adpcm_decode_frame(const uint8_t *in, size_t len, int16_t *out);
