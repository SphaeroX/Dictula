#pragma once
#include <stdbool.h>

typedef enum { HAL_LED_RED = 0, HAL_LED_GREEN = 1 } hal_led_t;

void hal_led_init(void);
void hal_led_set(hal_led_t led, bool on);
