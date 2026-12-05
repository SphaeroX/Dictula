/* Kurzer Piepton an der Grenze zweier Segmente einer Notiz (Task_26): 880 Hz, 150 ms,
 * 10 ms ein- und ausgeblendet. Der Rekorder legt ihn vor das Audio jedes Folgesegments. */
#pragma once
#include <stdint.h>

#define BEEP_FREQ_HZ 880u
#define BEEP_MS 150u
#define BEEP_FADE_MS 10u
#define BEEP_AMPLITUDE 6000 /* etwa -15 dBFS: hörbar, ohne Sprache zu übertönen */

uint32_t beep_samples(uint32_t rate_hz);
/* Füllt n Samples ab Position offset (Samples seit Tonbeginn); nach dem Ende Stille. */
void beep_fill(int16_t *out, uint32_t n, uint32_t offset, uint32_t rate_hz);
