/* Gerätezeit in ms seit dem Kaltstart. Läuft über die RTC weiter, auch durch Deep Sleep, damit
 * (boot_id, rtc_ms) und die Zeitanker über Deep-Sleep-Zyklen gültig bleiben (Task_10). */
#pragma once
#include <stdint.h>

#include "esp_rtc_time.h"

static inline uint32_t devtime_ms(void)
{
    return (uint32_t)(esp_rtc_get_time_us() / 1000u);
}
