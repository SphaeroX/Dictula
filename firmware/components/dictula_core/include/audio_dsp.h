/* Audio-Vorverarbeitung, nur Ganzzahl (C3 hat keine FPU):
 * Stereo-I2S (24 Bit in 32-Bit-Slots) -> (L+R)/2 -> Hochpass 100 Hz (Butterworth 2. Ordnung)
 * -> feste Verstärkung -> weicher Limiter -> 16 Bit mono. */
#pragma once
#include <stddef.h>
#include <stdint.h>

#define AUDIO_SAMPLE_RATE_HZ 16000u
#define AUDIO_GAIN_UNITY_Q8 256          /* 24 Bit -> 16 Bit ohne Zusatzverstärkung */
#define AUDIO_GAIN_DEFAULT_Q8 (256 * 16) /* +24 dB, siehe docs/architecture.md (Audio-Pegel) */
#define AUDIO_GAIN_MAX_Q8 (256 * 64)     /* +36 dB */
#define AUDIO_LIMIT_THRESHOLD 24576      /* ab -2,5 dBFS weich begrenzen */

typedef struct {
    int64_t x1, x2, y1, y2;
    int32_t gain_q8;
} audio_dsp_t;

void audio_dsp_init(audio_dsp_t *d, int32_t gain_q8);
/* lr: `frames` interleavte Stereo-Frames, out: `frames` Mono-Samples. Blockweise aufrufbar. */
void audio_dsp_process(audio_dsp_t *d, const int32_t *lr, size_t frames, int16_t *out);
int16_t audio_soft_limit(int32_t x);
