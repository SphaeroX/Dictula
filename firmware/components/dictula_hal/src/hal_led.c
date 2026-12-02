#include "hal_led.h"

#include "driver/gpio.h"
#include "hal_pins.h"

static const gpio_num_t k_pins[] = {HAL_PIN_LED_RED, HAL_PIN_LED_GREEN};

void hal_led_init(void)
{
    gpio_config_t cfg = {
        .pin_bit_mask = (1ULL << HAL_PIN_LED_RED) | (1ULL << HAL_PIN_LED_GREEN),
        .mode = GPIO_MODE_OUTPUT,
    };
    /* Aktiv LOW: erst HIGH setzen, damit beim Umschalten auf Ausgang nichts aufblitzt. */
    gpio_set_level(HAL_PIN_LED_RED, 1);
    gpio_set_level(HAL_PIN_LED_GREEN, 1);
    gpio_config(&cfg);
}

void hal_led_set(hal_led_t led, bool on)
{
    gpio_set_level(k_pins[led], on ? 0 : 1);
}
