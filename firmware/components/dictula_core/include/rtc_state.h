/* Zustand, der Deep-Sleep-Zyklen im RTC-Speicher überlebt (mit CRC; ungültig = Kaltstart). */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define RTC_STATE_MAGIC 0xD1C7A5E1u

typedef struct {
    uint32_t magic;
    uint32_t boot_id;           /* bleibt über Deep Sleep gleich (Zeitbasis) */
    uint32_t battery_level_uah; /* Akkumodell zum Einschlafzeitpunkt */
    uint32_t deep_cycles;
    uint32_t sleep_at_ms; /* Gerätezeit beim Einschlafen (Akkukonto) */
    uint32_t crc;
} rtc_state_t;

void rtc_state_seal(rtc_state_t *s, uint32_t boot_id, uint32_t battery_level_uah);
bool rtc_state_valid(const rtc_state_t *s);
