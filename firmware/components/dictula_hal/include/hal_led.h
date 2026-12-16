#pragma once
#include <stdbool.h>

/* V1: rote und grüne LED; V2: RGB-LED (LEDC-PWM, Blau nur auf V2). */
typedef enum { HAL_LED_RED = 0, HAL_LED_GREEN = 1, HAL_LED_BLUE = 2 } hal_led_t;

void hal_led_init(void);
void hal_led_set(hal_led_t led, bool on);
