/* Schlafmodus-Entscheidung: LIGHT_BUTTON bleibt im Light Sleep; DEEP_IMU geht nach dem
 * Wachfenster in Deep Sleep (Wake über IMU INT1, Sicherheits-Timer 24 h). */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define PFSM_TIMER_WAKE_WINDOW_MS 3000u /* nach Timer-Wake kurz wach, dann wieder schlafen */
#define PFSM_SAFETY_WAKE_US (24ull * 3600u * 1000000u) /* Deep Sleep endet spätestens nach 24 h */

typedef enum { PFSM_WAKE_COLD = 0, PFSM_WAKE_IMU, PFSM_WAKE_TIMER } pfsm_wake_t;
typedef enum { PFSM_STAY = 0, PFSM_DEEP_SLEEP } pfsm_action_t;

typedef struct {
    bool recording;
    bool usb_connected;
    bool button_active;
    bool motion;     /* INT1-Ereignis seit der letzten Entscheidung */
    bool imu_ok;     /* IMU antwortet */
    bool int1_stuck; /* INT1 nach Quittieren weiter aktiv */
} pfsm_inputs_t;

typedef struct {
    uint8_t mode;
    uint32_t window_ms;     /* aktuelles Fenster (nach Timer-Wake kürzer) */
    uint32_t cfg_window_ms; /* konfiguriertes Fenster */
    uint32_t last_activity_ms;
    bool fallback;
} pfsm_t;

void pfsm_init(pfsm_t *f, uint8_t mode, uint16_t window_s, uint32_t now_ms, pfsm_wake_t wake);
void pfsm_set_config(pfsm_t *f, uint8_t mode, uint16_t window_s, uint32_t now_ms);
pfsm_action_t pfsm_decide(pfsm_t *f, uint32_t now_ms, const pfsm_inputs_t *in);
bool pfsm_fallback(const pfsm_t *f);
