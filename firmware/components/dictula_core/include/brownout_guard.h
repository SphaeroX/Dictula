/* Brownout-Wächter (Task_27, REVIEW.md C5): Nach einem Brownout-Reset startet das Gerät ohne
 * Funk, prüft kurz auf USB und geht sonst in den Deep Sleep mit Timer-Wake. Erst mit USB (oder
 * nach BOG_MAX_WAKES Prüfungen, falls am Netzteil ohne Host geladen wurde) läuft es normal.
 * Der Zustand liegt im RTC-Speicher und überlebt den Deep Sleep. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define BOG_MAGIC 0xB0C4A5D1u
#define BOG_CHECK_INTERVAL_S 300u /* Timer-Wake im Schutzschlaf */
#define BOG_USB_WINDOW_MS 1500u   /* so lange je Wake auf USB (SOF) warten */
#define BOG_MAX_WAKES 72u         /* 72 × 5 min = 6 h, danach normaler Startversuch */

typedef struct {
    uint32_t magic;
    uint32_t wakes; /* Timer-Wakes seit dem Brownout */
    uint32_t check; /* ~(magic ^ wakes) */
} bog_state_t;

typedef enum { BOG_RUN = 0, BOG_CHECK_USB } bog_boot_t;
typedef enum { BOG_RESUME = 0, BOG_SLEEP } bog_check_t;

/* Beim Start: Brownout-Reset scharf schalten, Deep-Wake mitzählen, sonst löschen. */
bog_boot_t bog_on_boot(bog_state_t *s, bool brownout_reset, bool deep_sleep_wake);
/* Nach dem USB-Fenster: mit USB weiterlaufen (Zustand gelöscht), sonst schlafen. */
bog_check_t bog_after_check(bog_state_t *s, bool usb);
bool bog_active(const bog_state_t *s);
