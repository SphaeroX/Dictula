/* Gerätekonfiguration (CONFIG_GET/SET, docs/protocol.md): Schlüssel, Bereiche, Defaults. */
#pragma once
#include <stdint.h>

enum {
    DCFG_KEY_HOLD_MS = 1,
    DCFG_KEY_SLEEP_MODE = 2,
    DCFG_KEY_IMU_THRESHOLD = 3,
    DCFG_KEY_IMU_SOURCE = 4,
    DCFG_KEY_AWAKE_WINDOW_S = 5,
    DCFG_KEY_NOTE_TIMEOUT_MIN = 6, /* Task_26: offene Notiz nach n min schließen */
};

enum { DCFG_SLEEP_LIGHT_BUTTON = 0, DCFG_SLEEP_DEEP_IMU = 1 };

typedef struct {
    uint32_t hold_ms;
    uint8_t sleep_mode;
    uint8_t imu_threshold; /* 0..2 */
    uint8_t imu_source;    /* 0 = Bewegung */
    uint16_t awake_window_s;
    uint8_t note_timeout_min; /* 1..60, 0 = nur manuell abschließen */
} dconfig_t;

void dcfg_defaults(dconfig_t *c);
/* Rückgabe Protokollstatus (0 = OK, 2 = BAD_ARG); *value = gespeicherter Wert. */
uint8_t dcfg_set(dconfig_t *c, uint16_t key, int32_t *value);
uint8_t dcfg_get(const dconfig_t *c, uint16_t key, int32_t *value);
/* LSM6DSL-Registerwerte je Empfindlichkeitsstufe (docs/research/Task_10-deep-sleep-imu.md). */
uint8_t dcfg_imu_wk_ths(uint8_t level);
uint8_t dcfg_imu_wake_dur(uint8_t level);
