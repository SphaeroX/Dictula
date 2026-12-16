/* V1: zwei ICS-43434 an einem I2S-Bus (U4 links, U5 rechts), 24 Bit in 32-Bit-Slots.
 * V2: zwei IM73D122 roh über PDM, dezimiert auf dasselbe Format (Task_35). */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

esp_err_t hal_mic_start(uint32_t sample_rate_hz);
/* Liest bis zu `frames` Stereo-Frames (L,R interleaved, je int32, Wert in den oberen 24 Bit). */
esp_err_t hal_mic_read(int32_t *lr, size_t frames, size_t *frames_read, uint32_t timeout_ms);
esp_err_t hal_mic_stop(void);
/* SCK (GPIO2) und WS (GPIO3) als Ausgang LOW, auch im Light Sleep (ICS-43434-Standby,
 * REVIEW.md C2). Nach hal_mic_stop automatisch; beim Start einmal aufrufen. */
void hal_mic_park(void);
/* Anzahl DMA-Überläufe (verlorene Blöcke) seit dem Boot. */
uint32_t hal_mic_overflows(void);
/* true, solange der Kanal läuft (Mikrofone an): sperrt den Vibrationsmotor (Task_35). */
bool hal_mic_active(void);
