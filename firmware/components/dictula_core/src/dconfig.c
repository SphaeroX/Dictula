#include "dconfig.h"

#define ST_OK 0
#define ST_BAD_ARG 2

void dcfg_defaults(dconfig_t *c)
{
    c->hold_ms = 1000;
    c->sleep_mode = DCFG_SLEEP_LIGHT_BUTTON;
    c->imu_threshold = 1;
    c->imu_source = 0;
    c->awake_window_s = 60;
    c->note_timeout_min = 10;
    c->opus_kbps = 16;
}

void dcfg_defaults_hw(dconfig_t *c, uint8_t hw)
{
    dcfg_defaults(c);
    if (hw == 1) { /* PROTO_HW_V2 */
        c->opus_kbps = 24;
        c->sleep_mode = DCFG_SLEEP_DEEP_IMU; /* V2: Deep Sleep, Wecken über den Taster */
    }
}

static int32_t clamp(int32_t v, int32_t lo, int32_t hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

uint8_t dcfg_set(dconfig_t *c, uint16_t key, int32_t *value)
{
    int32_t v = *value;
    switch (key) {
    case DCFG_KEY_HOLD_MS:
        c->hold_ms = (uint32_t)clamp(v, 500, 2000);
        break;
    case DCFG_KEY_SLEEP_MODE:
        if (v != DCFG_SLEEP_LIGHT_BUTTON && v != DCFG_SLEEP_DEEP_IMU) {
            return ST_BAD_ARG;
        }
        c->sleep_mode = (uint8_t)v;
        break;
    case DCFG_KEY_IMU_THRESHOLD:
        if (v < 0 || v > 2) {
            return ST_BAD_ARG;
        }
        c->imu_threshold = (uint8_t)v;
        break;
    case DCFG_KEY_IMU_SOURCE:
        if (v != 0) {
            return ST_BAD_ARG; /* Tap reserviert (Research Task_10) */
        }
        c->imu_source = 0;
        break;
    case DCFG_KEY_AWAKE_WINDOW_S:
        c->awake_window_s = (uint16_t)clamp(v, 15, 600);
        break;
    case DCFG_KEY_NOTE_TIMEOUT_MIN:
        c->note_timeout_min = (uint8_t)(v <= 0 ? 0 : clamp(v, 1, 60)); /* 0 = aus */
        break;
    case DCFG_KEY_OPUS_KBPS:
        if (v != 16 && v != 24 && v != 32) {
            return ST_BAD_ARG;
        }
        c->opus_kbps = (uint8_t)v;
        break;
    default:
        return ST_BAD_ARG;
    }
    return dcfg_get(c, key, value);
}

uint8_t dcfg_get(const dconfig_t *c, uint16_t key, int32_t *value)
{
    switch (key) {
    case DCFG_KEY_HOLD_MS:
        *value = (int32_t)c->hold_ms;
        return ST_OK;
    case DCFG_KEY_SLEEP_MODE:
        *value = c->sleep_mode;
        return ST_OK;
    case DCFG_KEY_IMU_THRESHOLD:
        *value = c->imu_threshold;
        return ST_OK;
    case DCFG_KEY_IMU_SOURCE:
        *value = c->imu_source;
        return ST_OK;
    case DCFG_KEY_AWAKE_WINDOW_S:
        *value = c->awake_window_s;
        return ST_OK;
    case DCFG_KEY_NOTE_TIMEOUT_MIN:
        *value = c->note_timeout_min;
        return ST_OK;
    case DCFG_KEY_OPUS_KBPS:
        *value = c->opus_kbps;
        return ST_OK;
    default:
        return ST_BAD_ARG;
    }
}

uint8_t dcfg_imu_wk_ths(uint8_t level)
{
    static const uint8_t k[3] = {2, 5, 10}; /* × 31,25 mg bei ±2 g */
    return k[level > 2 ? 1 : level];
}

uint8_t dcfg_imu_wake_dur(uint8_t level)
{
    static const uint8_t k[3] = {0x00, 0x20, 0x40}; /* WAKE_DUR = 0/1/2 Samples (Bits 6:5) */
    return k[level > 2 ? 1 : level];
}
