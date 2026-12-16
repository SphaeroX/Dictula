/* Energiesparen (Task_09): automatischer Light Sleep mit Button-Wake (GPIO9, Level LOW),
 * PM-Locks, Akkumodell. Regeln im Kern: dictula_core/power_policy, battery_model. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "power_policy.h"

void power_init(void);
/* Aus der Hauptschleife: aktueller Zustand; hält bzw. gibt den Sleep-Lock frei, bucht Akkuzeit.
 * Rückgabe: true, wenn das Gerät jetzt schlafen darf (Hauptschleife soll dann blockieren). */
bool power_update(power_inputs_t *in);
/* Blockiert bis zum nächsten Button-Ereignis oder Timeout (ms); Light Sleep geschieht dabei. */
void power_wait_button(uint32_t timeout_ms);
/* Nach dem Loslassen: Button-Interrupt wieder scharf schalten. */
void power_rearm_button(void);
bool power_usb_connected(void);
/* Zeitpunkt (esp_timer, µs) des letzten Button-Interrupts (Wake). */
int64_t power_button_isr_us(void);
uint8_t power_battery_percent(void);
/* „Akku ist voll“ (Protokoll BATTERY_FULL): Schätzung auf 100 %, in NVS. */
uint8_t power_battery_set_full(void);
bool power_battery_low(void);
/* Hardware V2 (Task_35): lädt am USB (STAT2 entprellt); V1 immer false. */
bool power_charging(void);
/* Hardware V2: gemessene Spannung an SYS in mV (0 = unbekannt bzw. V1). */
uint32_t power_vsys_mv(void);
/* Aufnahme/Sync: CPU auf Maximaltakt und kein Light Sleep (I2S braucht die PLL). */
void power_busy_acquire(void);
void power_busy_release(void);
/* Entwicklungsbefehle: SLEEPTEST <s>, BATT. true = erkannt. */
bool power_command(const char *line);
/* Ganz am Anfang von app_main: Pin-Holds aus dem Deep Sleep lösen. */
void power_early_init(void);
/* Nach power_init, vor ble_init: nach einem Brownout-Reset ohne Funk auf USB warten, sonst Deep
 * Sleep mit Timer-Prüfung (kehrt dann nicht zurück). Task_27, dictula_core/brownout_guard. */
void power_brownout_guard(void);
/* Hauptschleife bereit (für die Wake-to-Ready-Messung). */
void power_mark_ready(void);
/* Ergebnis des IMU-Selbsttests beim Boot (WHO_AM_I). */
void power_set_imu_ok(bool ok);
/* DEEP_IMU gewählt, aber IMU stumm oder INT1 hängt -> Light Sleep. */
bool power_imu_fallback(void);
/* Wie lange die Hauptschleife höchstens blockieren darf (Wachfenster). */
uint32_t power_wait_timeout_ms(void);
