/* Vibrationsmotor (nur Hardware V2, Task_35): LEDC-PWM 25 kHz an GPIO5. Auf V1 ohne Wirkung. */
#pragma once
#include <stdbool.h>
#include <stdint.h>

void hal_haptic_init(void);
/* duty_permille aus haptic_duty_permille(V_SYS); 0 = aus. */
void hal_haptic_set(uint16_t duty_permille);
bool hal_haptic_present(void);
