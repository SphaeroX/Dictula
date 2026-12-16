/* Akkumessung der Hardware V2 (Task_35): Spannung an SYS über den Teiler 1 M / 1 M an
 * GPIO3 (ADC) und Ladestatus STAT2 des BQ25185. V1 hat keinen Messpfad und nutzt
 * battery_model. Kennlinie und Grenzen: docs/architecture.md (Akku V2). */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define BMETER_UNKNOWN 255u
#define BMETER_CUTOFF_MV 3450u /* darunter Deep Sleep (Dropout RT9080) */
#define BMETER_LOW_PERCENT 10u
#define BMETER_CHG_STABLE_MS 2000u /* STAT2 entprellen: ohne Akku wechselt es ständig */

typedef struct {
    uint32_t avg_x16; /* gleitender Mittelwert in mV × 16 (1/16 je Messung), 0 = keine */
    bool usb;
    bool chg_level; /* letzter Rohpegel „lädt“ */
    uint32_t chg_since;
    bool charging;
    bool full; /* USB und Laden beendet */
} batt_meter_t;

/* Spannung an SYS aus der ADC-Spannung am Teiler (mV). */
uint32_t bmeter_vsys_mv(uint32_t adc_mv);
/* Ladezustand aus der Ruhespannung einer LiPo-Zelle (Kennlinie, linear dazwischen). */
uint8_t bmeter_percent_from_mv(uint32_t mv);

void bmeter_init(batt_meter_t *m);
/* Eine Messung: vsys_mv, USB da?, STAT2 LOW (= lädt)?, Zeit. Mit USB misst SYS die
 * Ladespannung statt des Akkus: dann zählt nur der Ladestatus, der Wert bleibt stehen. */
void bmeter_sample(batt_meter_t *m, uint32_t vsys_mv, bool usb, bool chg_low, uint32_t now_ms);
uint8_t bmeter_percent(const batt_meter_t *m); /* BMETER_UNKNOWN vor der ersten Messung */
bool bmeter_charging(const batt_meter_t *m);
bool bmeter_low(const batt_meter_t *m);
/* true: Akku am Ende, Gerät soll in Deep Sleep (nur ohne USB). */
bool bmeter_cutoff(const batt_meter_t *m);
