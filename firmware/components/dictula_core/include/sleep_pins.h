/* Pinpegel im Deep Sleep (Task_27, REVIEW.md C2/C3): Flash abgewählt (CS HIGH), CLK/MOSI und
 * die I2S-Takte LOW (ICS-43434 im Standby: SCK und WS auf GND). Alle Pins werden mit
 * gpio_hold_en gehalten. Nummern wie in dictula_hal/hal_pins.h (in power.c per
 * _Static_assert abgeglichen). */
#pragma once
#include <stddef.h>
#include <stdint.h>

#define SLEEP_PIN_NOR_CS 21
#define SLEEP_PIN_NOR_CLK 0
#define SLEEP_PIN_NOR_MOSI 20
#define SLEEP_PIN_I2S_SCK 2
#define SLEEP_PIN_I2S_WS 3

typedef struct {
    uint8_t gpio;
    uint8_t level;
} sleep_pin_t;

const sleep_pin_t *sleep_pins_deep(size_t *count);

/* Hardware V2 (Task_35, docs/hardware/v2/README.md): SD-NAND stromlos (SD_PWR_EN HIGH) und
 * seine Leitungen LOW (keine Rückspeisung), PDM-Takt LOW, Motor aus, RGB-LED aus (aktiv LOW).
 * Taster (GPIO2, Weckquelle), USB, Messteiler und PDM-Daten bleiben unberührt. */
#define SLEEP_V2_SD_PWR_EN 14
const sleep_pin_t *sleep_pins_deep_v2(size_t *count);
