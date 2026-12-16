#include "hal_led.h"

#include "driver/gpio.h"
#include "hal_pins.h"

#if HAL_HW_V2
#include "driver/ledc.h"

/* RGB-LED aktiv LOW: Ausgang invertiert, Tastgrad = Helligkeit. Die Vorwiderstände (470/330/
 * 200 Ω) gleichen die Farben schon aus; PWM erlaubt später Dimmen ohne Hardwareänderung. */
#define LED_TIMER LEDC_TIMER_0
#define LED_RES LEDC_TIMER_10_BIT
#define LED_DUTY_ON 1023u

static const int k_pins[] = {HAL_PIN_LED_RED, HAL_PIN_LED_GREEN, HAL_PIN_LED_BLUE};

void hal_led_init(void)
{
    ledc_timer_config_t t = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LED_RES,
        .timer_num = LED_TIMER,
        .freq_hz = 4000,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ledc_timer_config(&t);
    for (int i = 0; i < 3; i++) {
        ledc_channel_config_t c = {
            .gpio_num = k_pins[i],
            .speed_mode = LEDC_LOW_SPEED_MODE,
            .channel = (ledc_channel_t)i,
            .timer_sel = LED_TIMER,
            .duty = 0,
            .flags.output_invert = 1,
        };
        ledc_channel_config(&c);
    }
}

void hal_led_set(hal_led_t led, bool on)
{
    if ((unsigned)led > HAL_LED_BLUE) {
        return;
    }
    ledc_set_duty(LEDC_LOW_SPEED_MODE, (ledc_channel_t)led, on ? LED_DUTY_ON : 0);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, (ledc_channel_t)led);
}

#else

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
    if (led > HAL_LED_GREEN) {
        return; /* V1 hat keine blaue LED */
    }
    gpio_set_level(k_pins[led], on ? 0 : 1);
}
#endif
