#include "sleep_pins.h"

static const sleep_pin_t k_deep[] = {
    {SLEEP_PIN_NOR_CS, 1},  {SLEEP_PIN_NOR_CLK, 0}, {SLEEP_PIN_NOR_MOSI, 0},
    {SLEEP_PIN_I2S_SCK, 0}, {SLEEP_PIN_I2S_WS, 0},
};

static const sleep_pin_t k_deep_v2[] = {
    {SLEEP_V2_SD_PWR_EN, 1},
    {18, 0},
    {19, 0},
    {20, 0},
    {21, 0}, /* SD-NAND */
    {6, 0},  /* PDM-Takt */
    {5, 0},  /* Motor */
    {22, 1},
    {23, 1},
    {17, 1}, /* LED R, G, B */
};

const sleep_pin_t *sleep_pins_deep_v2(size_t *count)
{
    *count = sizeof k_deep_v2 / sizeof k_deep_v2[0];
    return k_deep_v2;
}

const sleep_pin_t *sleep_pins_deep(size_t *count)
{
    *count = sizeof k_deep / sizeof k_deep[0];
    return k_deep;
}
