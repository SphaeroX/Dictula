#include "audio_dsp.h"

/* Butterworth-Hochpass fc = 100 Hz bei fs = 16 kHz (RBJ-Cookbook, Q = 1/sqrt(2)), Q30. */
#define HP_B0 1044336221LL
#define HP_B1 (-2088672443LL)
#define HP_B2 1044336221LL
#define HP_A1 (-2087866987LL)
#define HP_A2 1015736075LL

void audio_dsp_init(audio_dsp_t *d, int32_t gain_q8)
{
    *d = (audio_dsp_t){0};
    if (gain_q8 < 1) {
        gain_q8 = 1;
    }
    if (gain_q8 > AUDIO_GAIN_MAX_Q8) {
        gain_q8 = AUDIO_GAIN_MAX_Q8;
    }
    d->gain_q8 = gain_q8;
}

int16_t audio_soft_limit(int32_t x)
{
    const int64_t t = AUDIO_LIMIT_THRESHOLD;
    const int64_t h = 32767 - AUDIO_LIMIT_THRESHOLD;
    int64_t a = x < 0 ? -(int64_t)x : (int64_t)x;
    if (a > t) {
        /* Steigung 1 an der Schwelle, nähert sich 32767 asymptotisch. */
        int64_t over = a - t;
        a = t + (h * over) / (over + h);
    }
    return (int16_t)(x < 0 ? -a : a);
}

void audio_dsp_process(audio_dsp_t *d, const int32_t *lr, size_t frames, int16_t *out)
{
    for (size_t i = 0; i < frames; i++) {
        int64_t x = ((int64_t)(lr[2 * i] >> 8) + (int64_t)(lr[2 * i + 1] >> 8)) >> 1;
        int64_t y =
            (HP_B0 * x + HP_B1 * d->x1 + HP_B2 * d->x2 - HP_A1 * d->y1 - HP_A2 * d->y2) >> 30;
        d->x2 = d->x1;
        d->x1 = x;
        d->y2 = d->y1;
        d->y1 = y;
        int64_t g = (y * d->gain_q8) >> 16;
        if (g > INT32_MAX) {
            g = INT32_MAX;
        } else if (g < INT32_MIN) {
            g = INT32_MIN;
        }
        out[i] = audio_soft_limit((int32_t)g);
    }
}
