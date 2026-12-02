#include "hal_button.h"

#include "driver/gpio.h"
#include "hal_pins.h"

void hal_button_init(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << HAL_PIN_BUTTON,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    gpio_config(&cfg);
}

bool hal_button_is_pressed(void)
{
    return gpio_get_level(HAL_PIN_BUTTON) == 0;
}
