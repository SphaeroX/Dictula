#include "beep.h"

#include <math.h>

uint32_t beep_samples(uint32_t rate_hz)
{
    return rate_hz * BEEP_MS / 1000u;
}

void beep_fill(int16_t *out, uint32_t n, uint32_t offset, uint32_t rate_hz)
{
    uint32_t total = beep_samples(rate_hz);
    uint32_t fade = rate_hz * BEEP_FADE_MS / 1000u;
    const float w = 2.0f * 3.14159265f * (float)BEEP_FREQ_HZ / (float)rate_hz;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t t = offset + i;
        if (t >= total) {
            out[i] = 0;
            continue;
        }
        uint32_t edge = t < total - 1u - t ? t : total - 1u - t; /* Abstand zum Rand */
        float env = edge < fade ? (float)edge / (float)fade : 1.0f;
        out[i] = (int16_t)((float)BEEP_AMPLITUDE * env * sinf(w * (float)t));
    }
}
