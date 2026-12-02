#pragma once
#include <stdbool.h>

void hal_button_init(void);
/* Roher Pegel; entprellt wird im Kern (button_fsm). */
bool hal_button_is_pressed(void);
