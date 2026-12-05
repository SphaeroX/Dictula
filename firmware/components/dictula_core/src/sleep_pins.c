#include "sleep_pins.h"

static const sleep_pin_t k_deep[] = {
    {SLEEP_PIN_NOR_CS, 1},  {SLEEP_PIN_NOR_CLK, 0}, {SLEEP_PIN_NOR_MOSI, 0},
    {SLEEP_PIN_I2S_SCK, 0}, {SLEEP_PIN_I2S_WS, 0},
};

const sleep_pin_t *sleep_pins_deep(size_t *count)
{
    *count = sizeof k_deep / sizeof k_deep[0];
    return k_deep;
}
