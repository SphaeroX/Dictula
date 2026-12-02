/* Wann darf das Gerät in den Light Sleep, und welcher Akku-Zustand gilt gerade. */
#pragma once
#include <stdbool.h>

#include "battery_model.h"

typedef struct {
    bool recording;        /* Mics/Encoder/Writer aktiv (inkl. Pre-Roll) */
    bool syncing;          /* Übertragung über BLE läuft */
    bool usb_connected;    /* USB-Host verbunden: nie schlafen (USB-Serial-JTAG fiele aus) */
    bool button_active;    /* Button-FSM nicht im Ruhezustand */
    bool led_busy;         /* LED-Muster läuft */
    bool force_sleep_test; /* Entwicklungstest: Schlaf trotz USB erzwingen */
} power_inputs_t;

bool power_can_sleep(const power_inputs_t *in);
bm_state_t power_state(const power_inputs_t *in, bool sleeping);
